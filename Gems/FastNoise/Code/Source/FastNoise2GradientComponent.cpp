/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "FastNoise2GradientComponent.h"
#include <AzCore/Math/MathUtils.h>
#include <AzCore/RTTI/BehaviorContext.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzFramework/Translation/TranslationDef.h>
#include <LmbrCentral/Dependency/DependencyNotificationBus.h>

#include <FastNoise/FastNoise.h>

namespace FastNoiseGem
{
    struct FastNoise2Generator
    {
        FastNoise::SmartNode<> m_source;
        FastNoise::SmartNode<> m_root;
    };

    namespace
    {
        static_assert(static_cast<int>(FastNoise2DistanceFunction::Euclidean) == static_cast<int>(FastNoise::DistanceFunction::Euclidean));
        static_assert(static_cast<int>(FastNoise2DistanceFunction::EuclideanSquared) == static_cast<int>(FastNoise::DistanceFunction::EuclideanSquared));
        static_assert(static_cast<int>(FastNoise2DistanceFunction::Manhattan) == static_cast<int>(FastNoise::DistanceFunction::Manhattan));
        static_assert(static_cast<int>(FastNoise2DistanceFunction::Hybrid) == static_cast<int>(FastNoise::DistanceFunction::Hybrid));
        static_assert(static_cast<int>(FastNoise2DistanceFunction::MaxAxis) == static_cast<int>(FastNoise::DistanceFunction::MaxAxis));
        static_assert(static_cast<int>(FastNoise2DistanceFunction::Minkowski) == static_cast<int>(FastNoise::DistanceFunction::Minkowski));

        static_assert(static_cast<int>(FastNoise2CellularDistanceReturnType::Index0) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0));
        static_assert(static_cast<int>(FastNoise2CellularDistanceReturnType::Index0Add1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Add1));
        static_assert(static_cast<int>(FastNoise2CellularDistanceReturnType::Index0Sub1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Sub1));
        static_assert(static_cast<int>(FastNoise2CellularDistanceReturnType::Index0Mul1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Mul1));
        static_assert(static_cast<int>(FastNoise2CellularDistanceReturnType::Index0Div1) == static_cast<int>(FastNoise::CellularDistance::ReturnType::Index0Div1));

        constexpr float MinFrequency = 0.0001f;
        constexpr int MaxCellularIndex = 3; // FastNoise::CellularValue::kMaxDistanceCount - 1

        // FastNoise2 coherent noise returns values in [-1, 1], remap to the [0, 1] range of gradients.
        float RemapNoiseValue(float value)
        {
            return AZ::GetClamp((value + 1.0f) * 0.5f, 0.0f, 1.0f);
        }

        bool IsSharedTypeReflectionNeeded(const AZ::SerializeContext& serializeContext, const AZ::TypeId& typeId)
        {
            const bool isReflected = serializeContext.FindClassData(typeId) != nullptr;
            return isReflected == serializeContext.IsRemovingReflection();
        }

        bool IsSharedBusReflectionNeeded(const AZ::BehaviorContext& behaviorContext, const char* busName)
        {
            const bool isReflected = behaviorContext.m_ebuses.contains(busName);
            return isReflected == behaviorContext.IsRemovingReflection();
        }

        template<typename TNode>
        FastNoise::SmartNode<TNode> CreateScaledNode(const FastNoise2GradientConfig& config)
        {
            auto node = FastNoise::New<TNode>();
            node->SetScale(1.0f / AZ::GetMax(config.m_frequency, MinFrequency));
            return node;
        }

        template<typename TNode>
        FastNoise::SmartNode<TNode> CreateCellularNode(const FastNoise2CellularGradientConfig& config)
        {
            auto node = CreateScaledNode<TNode>(config);
            node->SetDistanceFunction(static_cast<FastNoise::DistanceFunction>(config.m_distanceFunction));
            node->SetMinkowskiP(config.m_minkowskiP);
            node->SetGridJitter(config.m_gridJitter);
            node->SetSizeJitter(config.m_sizeJitter);
            return node;
        }

        template<typename TFractal>
        FastNoise::SmartNode<> CreateFractalNode(const FastNoise2GradientConfig& config, const FastNoise::SmartNode<>& source)
        {
            auto fractal = FastNoise::New<TFractal>();
            fractal->SetSource(source);
            fractal->SetOctaveCount(AZ::GetMax(config.m_octaves, 1));
            fractal->SetLacunarity(config.m_lacunarity);
            fractal->SetGain(config.m_gain);
            fractal->SetWeightedStrength(config.m_weightedStrength);
            return fractal;
        }

        template<typename TConfig>
        void ReflectDerivedConfig(AZ::ReflectContext* context, const char* displayName)
        {
            if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
            {
                serializeContext->Class<TConfig, FastNoise2GradientConfig>()
                    ->Version(0)
                    ;

                if (auto editContext = serializeContext->GetEditContext())
                {
                    editContext->Class<TConfig>(displayName, "")
                        ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                        ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                        ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                        ;
                }
            }
        }

        template<typename TConfig>
        bool ReadInComponentConfig(TConfig& configuration, const AZ::ComponentConfig* baseConfig)
        {
            if (auto config = azrtti_cast<const TConfig*>(baseConfig))
            {
                configuration = *config;
                return true;
            }
            return false;
        }

        template<typename TConfig>
        bool WriteOutComponentConfig(const TConfig& configuration, AZ::ComponentConfig* outBaseConfig)
        {
            if (auto config = azrtti_cast<TConfig*>(outBaseConfig))
            {
                *config = configuration;
                return true;
            }
            return false;
        }

        template<typename TComponent, typename TBase, typename TConfig>
        void ReflectComponent(AZ::ReflectContext* context, const char* typeIdName, TConfig TComponent::*configurationMember)
        {
            constexpr bool isCellular = AZStd::is_base_of_v<FastNoise2CellularGradientComponentBase, TComponent>;

            if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
            {
                serializeContext->Class<TComponent, TBase>()
                    ->Version(0)
                    ->Field("Configuration", configurationMember)
                    ;
            }

            if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context))
            {
                behaviorContext->Constant(typeIdName, BehaviorConstant(azrtti_typeid<TComponent>()));

                auto classBuilder = behaviorContext->template Class<TComponent>();
                classBuilder->RequestBus("FastNoise2GradientRequestBus");
                if constexpr (isCellular)
                {
                    classBuilder->RequestBus("FastNoise2CellularGradientRequestBus");
                }
            }
        }
    } // namespace

    //////////////////////////////////////////////////////////////////////////
    // FastNoise2GradientConfig

    void FastNoise2GradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoise2GradientConfig, AZ::ComponentConfig>()
                ->Version(0)
                ->Field("Seed", &FastNoise2GradientConfig::m_seed)
                ->Field("Frequency", &FastNoise2GradientConfig::m_frequency)
                ->Field("FractalType", &FastNoise2GradientConfig::m_fractalType)
                ->Field("Octaves", &FastNoise2GradientConfig::m_octaves)
                ->Field("Lacunarity", &FastNoise2GradientConfig::m_lacunarity)
                ->Field("Gain", &FastNoise2GradientConfig::m_gain)
                ->Field("WeightedStrength", &FastNoise2GradientConfig::m_weightedStrength)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoise2GradientConfig>("FastNoise2 Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2GradientConfig::m_seed, QT_TRANSLATE_NOOP("FastNoiseGem", "Random Seed"), QT_TRANSLATE_NOOP("FastNoiseGem", "Using different seeds will cause the noise output to change"))
                    ->Attribute(AZ::Edit::Attributes::Min, std::numeric_limits<int>::min())
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<int>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMin, 1)
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 100)
                    ->Attribute(AZ::Edit::Attributes::Step, 10)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2GradientConfig::m_frequency, QT_TRANSLATE_NOOP("FastNoiseGem", "Frequency"), QT_TRANSLATE_NOOP("FastNoiseGem", "Higher frequencies are more coarse"))
                    ->Attribute(AZ::Edit::Attributes::DisplayDecimals, 4)
                    ->Attribute(AZ::Edit::Attributes::Min, MinFrequency)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 8.0f)
                    ->Attribute(AZ::Edit::Attributes::SliderCurveMidpoint, 0.25) // Give improved precision at smaller frequencies
                    ->Attribute(AZ::Edit::Attributes::Step, 0.25f)
                    ->ClassElement(AZ::Edit::ClassElements::Group, QT_TRANSLATE_NOOP("FastNoiseGem", "Fractal"))
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoise2GradientConfig::m_fractalType, QT_TRANSLATE_NOOP("FastNoiseGem", "Fractal Type"), QT_TRANSLATE_NOOP("FastNoiseGem", "Combines multiple octaves of the noise"))
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::EntireTree)
                    ->EnumAttribute(FastNoise2FractalType::None, QT_TRANSLATE_NOOP("FastNoiseGem", "None"))
                    ->EnumAttribute(FastNoise2FractalType::FBm, QT_TRANSLATE_NOOP("FastNoiseGem", "FBm"))
                    ->EnumAttribute(FastNoise2FractalType::Ridged, QT_TRANSLATE_NOOP("FastNoiseGem", "Ridged"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2GradientConfig::m_octaves, QT_TRANSLATE_NOOP("FastNoiseGem", "Octaves"), QT_TRANSLATE_NOOP("FastNoiseGem", "Each octave adds finer detail at higher frequencies"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoise2GradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 1)
                    ->Attribute(AZ::Edit::Attributes::Max, 16)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2GradientConfig::m_lacunarity, QT_TRANSLATE_NOOP("FastNoiseGem", "Lacunarity"), QT_TRANSLATE_NOOP("FastNoiseGem", "Frequency multiplier between each octave"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoise2GradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 5.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2GradientConfig::m_gain, QT_TRANSLATE_NOOP("FastNoiseGem", "Gain"), QT_TRANSLATE_NOOP("FastNoiseGem", "Relative strength of noise from each octave"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoise2GradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 5.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2GradientConfig::m_weightedStrength, QT_TRANSLATE_NOOP("FastNoiseGem", "Weighted Strength"), QT_TRANSLATE_NOOP("FastNoiseGem", "Keep 0 for standard fractal behaviour, higher values reduce the contribution of octaves where earlier octaves are low"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoise2GradientConfig::GetFractalParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, 1.0f)
                    ;
            }
        }
    }

    bool FastNoise2GradientConfig::operator==(const FastNoise2GradientConfig& rhs) const
    {
        return (m_seed == rhs.m_seed)
            && (m_frequency == rhs.m_frequency)
            && (m_fractalType == rhs.m_fractalType)
            && (m_octaves == rhs.m_octaves)
            && (m_lacunarity == rhs.m_lacunarity)
            && (m_gain == rhs.m_gain)
            && (m_weightedStrength == rhs.m_weightedStrength);
    }

    AZ::u32 FastNoise2GradientConfig::GetFractalParameterVisibility() const
    {
        return m_fractalType != FastNoise2FractalType::None ? AZ::Edit::PropertyVisibility::Show : AZ::Edit::PropertyVisibility::Hide;
    }

    void FastNoise2PerlinGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        ReflectDerivedConfig<FastNoise2PerlinGradientConfig>(context, "FastNoise2 Perlin Gradient");
    }

    void FastNoise2SimplexGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        ReflectDerivedConfig<FastNoise2SimplexGradientConfig>(context, "FastNoise2 Simplex Gradient");
    }

    void FastNoise2SuperSimplexGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        ReflectDerivedConfig<FastNoise2SuperSimplexGradientConfig>(context, "FastNoise2 SuperSimplex Gradient");
    }

    void FastNoise2ValueGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        ReflectDerivedConfig<FastNoise2ValueGradientConfig>(context, "FastNoise2 Value Gradient");
    }

    //////////////////////////////////////////////////////////////////////////
    // FastNoise2CellularGradientConfig

    void FastNoise2CellularGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoise2CellularGradientConfig, FastNoise2GradientConfig>()
                ->Version(0)
                ->Field("DistanceFunction", &FastNoise2CellularGradientConfig::m_distanceFunction)
                ->Field("MinkowskiP", &FastNoise2CellularGradientConfig::m_minkowskiP)
                ->Field("GridJitter", &FastNoise2CellularGradientConfig::m_gridJitter)
                ->Field("SizeJitter", &FastNoise2CellularGradientConfig::m_sizeJitter)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoise2CellularGradientConfig>("FastNoise2 Cellular Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->ClassElement(AZ::Edit::ClassElements::Group, QT_TRANSLATE_NOOP("FastNoiseGem", "Cellular"))
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoise2CellularGradientConfig::m_distanceFunction, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance Function"), QT_TRANSLATE_NOOP("FastNoiseGem", "How the distance to the closest cells is calculated"))
                    ->Attribute(AZ::Edit::Attributes::ChangeNotify, AZ::Edit::PropertyRefreshLevels::EntireTree)
                    ->EnumAttribute(FastNoise2DistanceFunction::Euclidean, QT_TRANSLATE_NOOP("FastNoiseGem", "Euclidean"))
                    ->EnumAttribute(FastNoise2DistanceFunction::EuclideanSquared, QT_TRANSLATE_NOOP("FastNoiseGem", "Euclidean Squared"))
                    ->EnumAttribute(FastNoise2DistanceFunction::Manhattan, QT_TRANSLATE_NOOP("FastNoiseGem", "Manhattan"))
                    ->EnumAttribute(FastNoise2DistanceFunction::Hybrid, QT_TRANSLATE_NOOP("FastNoiseGem", "Hybrid"))
                    ->EnumAttribute(FastNoise2DistanceFunction::MaxAxis, QT_TRANSLATE_NOOP("FastNoiseGem", "Max Axis"))
                    ->EnumAttribute(FastNoise2DistanceFunction::Minkowski, QT_TRANSLATE_NOOP("FastNoiseGem", "Minkowski"))
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2CellularGradientConfig::m_minkowskiP, QT_TRANSLATE_NOOP("FastNoiseGem", "Minkowski P"), QT_TRANSLATE_NOOP("FastNoiseGem", "1 = Manhattan, 2 = Euclidean"))
                    ->Attribute(AZ::Edit::Attributes::Visibility, &FastNoise2CellularGradientConfig::GetMinkowskiParameterVisibility)
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 4.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2CellularGradientConfig::m_gridJitter, QT_TRANSLATE_NOOP("FastNoiseGem", "Grid Jitter"), QT_TRANSLATE_NOOP("FastNoiseGem", "How much to displace cells from their uniform grid position"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 2.0f)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2CellularGradientConfig::m_sizeJitter, QT_TRANSLATE_NOOP("FastNoiseGem", "Size Jitter"), QT_TRANSLATE_NOOP("FastNoiseGem", "Applies a random multiplier to each cell's distance calculation"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0.0f)
                    ->Attribute(AZ::Edit::Attributes::Max, std::numeric_limits<float>::max())
                    ->Attribute(AZ::Edit::Attributes::SoftMax, 1.0f)
                    ;
            }
        }
    }

    bool FastNoise2CellularGradientConfig::operator==(const FastNoise2CellularGradientConfig& rhs) const
    {
        return FastNoise2GradientConfig::operator==(rhs)
            && (m_distanceFunction == rhs.m_distanceFunction)
            && (m_minkowskiP == rhs.m_minkowskiP)
            && (m_gridJitter == rhs.m_gridJitter)
            && (m_sizeJitter == rhs.m_sizeJitter);
    }

    AZ::u32 FastNoise2CellularGradientConfig::GetMinkowskiParameterVisibility() const
    {
        return m_distanceFunction == FastNoise2DistanceFunction::Minkowski ? AZ::Edit::PropertyVisibility::Show : AZ::Edit::PropertyVisibility::Hide;
    }

    void FastNoise2CellularValueGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoise2CellularValueGradientConfig, FastNoise2CellularGradientConfig>()
                ->Version(0)
                ->Field("ValueIndex", &FastNoise2CellularValueGradientConfig::m_valueIndex)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoise2CellularValueGradientConfig>("FastNoise2 Cellular Value Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2CellularValueGradientConfig::m_valueIndex, QT_TRANSLATE_NOOP("FastNoiseGem", "Value Index"), QT_TRANSLATE_NOOP("FastNoiseGem", "Use the value of the Nth closest cell"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0)
                    ->Attribute(AZ::Edit::Attributes::Max, MaxCellularIndex)
                    ;
            }
        }
    }

    bool FastNoise2CellularValueGradientConfig::operator==(const FastNoise2CellularValueGradientConfig& rhs) const
    {
        return FastNoise2CellularGradientConfig::operator==(rhs) && (m_valueIndex == rhs.m_valueIndex);
    }

    void FastNoise2CellularDistanceGradientConfig::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<FastNoise2CellularDistanceGradientConfig, FastNoise2CellularGradientConfig>()
                ->Version(0)
                ->Field("DistanceIndex0", &FastNoise2CellularDistanceGradientConfig::m_distanceIndex0)
                ->Field("DistanceIndex1", &FastNoise2CellularDistanceGradientConfig::m_distanceIndex1)
                ->Field("ReturnType", &FastNoise2CellularDistanceGradientConfig::m_returnType)
                ;

            if (auto editContext = serializeContext->GetEditContext())
            {
                editContext->Class<FastNoise2CellularDistanceGradientConfig>("FastNoise2 Cellular Distance Gradient", "")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::Visibility, AZ::Edit::PropertyVisibility::ShowChildrenOnly)
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2CellularDistanceGradientConfig::m_distanceIndex0, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance Index 0"), QT_TRANSLATE_NOOP("FastNoiseGem", "Distance to the Nth closest cell"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0)
                    ->Attribute(AZ::Edit::Attributes::Max, MaxCellularIndex)
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &FastNoise2CellularDistanceGradientConfig::m_distanceIndex1, QT_TRANSLATE_NOOP("FastNoiseGem", "Distance Index 1"), QT_TRANSLATE_NOOP("FastNoiseGem", "Distance to the Nth closest cell"))
                    ->Attribute(AZ::Edit::Attributes::Min, 0)
                    ->Attribute(AZ::Edit::Attributes::Max, MaxCellularIndex)
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &FastNoise2CellularDistanceGradientConfig::m_returnType, QT_TRANSLATE_NOOP("FastNoiseGem", "Return Type"), QT_TRANSLATE_NOOP("FastNoiseGem", "How to combine Distance Index 0 and Distance Index 1"))
                    ->EnumAttribute(FastNoise2CellularDistanceReturnType::Index0, QT_TRANSLATE_NOOP("FastNoiseGem", "Index 0"))
                    ->EnumAttribute(FastNoise2CellularDistanceReturnType::Index0Add1, QT_TRANSLATE_NOOP("FastNoiseGem", "Index 0 + Index 1"))
                    ->EnumAttribute(FastNoise2CellularDistanceReturnType::Index0Sub1, QT_TRANSLATE_NOOP("FastNoiseGem", "Index 0 - Index 1"))
                    ->EnumAttribute(FastNoise2CellularDistanceReturnType::Index0Mul1, QT_TRANSLATE_NOOP("FastNoiseGem", "Index 0 * Index 1"))
                    ->EnumAttribute(FastNoise2CellularDistanceReturnType::Index0Div1, QT_TRANSLATE_NOOP("FastNoiseGem", "Index 0 / Index 1"))
                    ;
            }
        }
    }

    bool FastNoise2CellularDistanceGradientConfig::operator==(const FastNoise2CellularDistanceGradientConfig& rhs) const
    {
        return FastNoise2CellularGradientConfig::operator==(rhs)
            && (m_distanceIndex0 == rhs.m_distanceIndex0)
            && (m_distanceIndex1 == rhs.m_distanceIndex1)
            && (m_returnType == rhs.m_returnType);
    }

    //////////////////////////////////////////////////////////////////////////
    // FastNoise2GradientComponentBase

    FastNoise2GradientComponentBase::FastNoise2GradientComponentBase()
        : m_generator(AZStd::make_unique<FastNoise2Generator>())
    {
    }

    FastNoise2GradientComponentBase::~FastNoise2GradientComponentBase() = default;

    void FastNoise2GradientComponentBase::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void FastNoise2GradientComponentBase::GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientService"));
    }

    void FastNoise2GradientComponentBase::GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& services)
    {
        services.push_back(AZ_CRC_CE("GradientTransformService"));
    }

    void FastNoise2GradientComponentBase::Reflect(AZ::ReflectContext* context)
    {
        // Every FastNoise2 component reflects its base classes, so the shared types are only reflected once.
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context);
            serializeContext && IsSharedTypeReflectionNeeded(*serializeContext, azrtti_typeid<FastNoise2GradientComponentBase>()))
        {
            FastNoise2GradientConfig::Reflect(context);

            serializeContext->Class<FastNoise2GradientComponentBase, AZ::Component>()
                ->Version(0)
                ;
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context);
            behaviorContext && IsSharedBusReflectionNeeded(*behaviorContext, "FastNoise2GradientRequestBus"))
        {
            behaviorContext->EBus<FastNoise2GradientRequestBus>("FastNoise2GradientRequestBus")
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Event("GetRandomSeed", &FastNoise2GradientRequestBus::Events::GetRandomSeed)
                ->Event("SetRandomSeed", &FastNoise2GradientRequestBus::Events::SetRandomSeed)
                ->VirtualProperty("RandomSeed", "GetRandomSeed", "SetRandomSeed")
                ->Event("GetFrequency", &FastNoise2GradientRequestBus::Events::GetFrequency)
                ->Event("SetFrequency", &FastNoise2GradientRequestBus::Events::SetFrequency)
                ->VirtualProperty("Frequency", "GetFrequency", "SetFrequency")
                ->Event("GetFractalType", &FastNoise2GradientRequestBus::Events::GetFractalType)
                ->Event("SetFractalType", &FastNoise2GradientRequestBus::Events::SetFractalType)
                ->VirtualProperty("FractalType", "GetFractalType", "SetFractalType")
                ->Event("GetOctaves", &FastNoise2GradientRequestBus::Events::GetOctaves)
                ->Event("SetOctaves", &FastNoise2GradientRequestBus::Events::SetOctaves)
                ->VirtualProperty("Octaves", "GetOctaves", "SetOctaves")
                ->Event("GetLacunarity", &FastNoise2GradientRequestBus::Events::GetLacunarity)
                ->Event("SetLacunarity", &FastNoise2GradientRequestBus::Events::SetLacunarity)
                ->VirtualProperty("Lacunarity", "GetLacunarity", "SetLacunarity")
                ->Event("GetGain", &FastNoise2GradientRequestBus::Events::GetGain)
                ->Event("SetGain", &FastNoise2GradientRequestBus::Events::SetGain)
                ->VirtualProperty("Gain", "GetGain", "SetGain")
                ->Event("GetWeightedStrength", &FastNoise2GradientRequestBus::Events::GetWeightedStrength)
                ->Event("SetWeightedStrength", &FastNoise2GradientRequestBus::Events::SetWeightedStrength)
                ->VirtualProperty("WeightedStrength", "GetWeightedStrength", "SetWeightedStrength")
                ;
        }
    }

    void FastNoise2GradientComponentBase::Activate()
    {
        // This will immediately call OnGradientTransformChanged and initialize m_gradientTransform.
        GradientSignal::GradientTransformNotificationBus::Handler::BusConnect(GetEntityId());

        {
            AZStd::unique_lock lock(m_queryMutex);
            RebuildGenerator();
        }

        FastNoise2GradientRequestBus::Handler::BusConnect(GetEntityId());

        // Connect to GradientRequestBus last so that everything is initialized before listening for gradient queries.
        GradientSignal::GradientRequestBus::Handler::BusConnect(GetEntityId());
    }

    void FastNoise2GradientComponentBase::Deactivate()
    {
        // Disconnect from GradientRequestBus first to ensure no queries are in process when deactivating.
        GradientSignal::GradientRequestBus::Handler::BusDisconnect();

        FastNoise2GradientRequestBus::Handler::BusDisconnect();
        GradientSignal::GradientTransformNotificationBus::Handler::BusDisconnect();

        AZStd::unique_lock lock(m_queryMutex);
        m_generator->m_root = {};
        m_generator->m_source = {};
    }

    void FastNoise2GradientComponentBase::RebuildGenerator()
    {
        const FastNoise2GradientConfig& config = GetBaseConfiguration();

        CreateSourceNode(*m_generator);

        switch (config.m_fractalType)
        {
        case FastNoise2FractalType::FBm:
            m_generator->m_root = CreateFractalNode<FastNoise::FractalFBm>(config, m_generator->m_source);
            break;
        case FastNoise2FractalType::Ridged:
            m_generator->m_root = CreateFractalNode<FastNoise::FractalRidged>(config, m_generator->m_source);
            break;
        default:
            m_generator->m_root = m_generator->m_source;
            break;
        }
    }

    template<typename TModifier>
    void FastNoise2GradientComponentBase::ModifyConfiguration(TModifier&& modifier)
    {
        // Only hold the lock while we're changing the data. Don't hold onto it during the OnCompositionChanged call, because that can
        // execute an arbitrary amount of logic, including calls back to this component.
        {
            AZStd::unique_lock lock(m_queryMutex);
            modifier();
            RebuildGenerator();
        }

        LmbrCentral::DependencyNotificationBus::Event(GetEntityId(), &LmbrCentral::DependencyNotificationBus::Events::OnCompositionChanged);
    }

    void FastNoise2GradientComponentBase::OnGradientTransformChanged(const GradientSignal::GradientTransform& newTransform)
    {
        AZStd::unique_lock lock(m_queryMutex);
        m_gradientTransform = newTransform;
    }

    float FastNoise2GradientComponentBase::GetValue(const GradientSignal::GradientSampleParams& sampleParams) const
    {
        AZ::Vector3 uvw;
        bool wasPointRejected = false;

        AZStd::shared_lock lock(m_queryMutex);

        m_gradientTransform.TransformPositionToUVW(sampleParams.m_position, uvw, wasPointRejected);

        if (wasPointRejected || !m_generator->m_root)
        {
            return 0.0f;
        }

        return RemapNoiseValue(m_generator->m_root->GenSingle3D(uvw.GetX(), uvw.GetY(), uvw.GetZ(), GetBaseConfiguration().m_seed));
    }

    void FastNoise2GradientComponentBase::GetValues(AZStd::span<const AZ::Vector3> positions, AZStd::span<float> outValues) const
    {
        if (positions.size() != outValues.size())
        {
            AZ_Assert(false, "input and output lists are different sizes (%zu vs %zu).", positions.size(), outValues.size());
            return;
        }

        AZStd::shared_lock lock(m_queryMutex);

        if (!m_generator->m_root)
        {
            AZStd::fill(outValues.begin(), outValues.end(), 0.0f);
            return;
        }

        // Positions are generated in fixed size batches so that FastNoise2 can process them with SIMD.
        constexpr size_t BatchSize = 256;
        float xPositions[BatchSize];
        float yPositions[BatchSize];
        float zPositions[BatchSize];
        float noiseValues[BatchSize];
        size_t outIndices[BatchSize];

        const int seed = GetBaseConfiguration().m_seed;
        AZ::Vector3 uvw;

        for (size_t batchStart = 0; batchStart < positions.size(); batchStart += BatchSize)
        {
            const size_t batchEnd = AZStd::min(batchStart + BatchSize, positions.size());
            size_t batchCount = 0;

            for (size_t index = batchStart; index < batchEnd; index++)
            {
                bool wasPointRejected = false;
                m_gradientTransform.TransformPositionToUVW(positions[index], uvw, wasPointRejected);

                if (wasPointRejected)
                {
                    outValues[index] = 0.0f;
                    continue;
                }

                xPositions[batchCount] = uvw.GetX();
                yPositions[batchCount] = uvw.GetY();
                zPositions[batchCount] = uvw.GetZ();
                outIndices[batchCount] = index;
                batchCount++;
            }

            if (batchCount == 0)
            {
                continue;
            }

            m_generator->m_root->GenPositionArray3D(
                noiseValues, static_cast<int>(batchCount), xPositions, yPositions, zPositions, 0.0f, 0.0f, 0.0f, seed);

            for (size_t batchIndex = 0; batchIndex < batchCount; batchIndex++)
            {
                outValues[outIndices[batchIndex]] = RemapNoiseValue(noiseValues[batchIndex]);
            }
        }
    }

    int FastNoise2GradientComponentBase::GetRandomSeed() const
    {
        return GetBaseConfiguration().m_seed;
    }

    void FastNoise2GradientComponentBase::SetRandomSeed(int seed)
    {
        ModifyConfiguration([this, seed]() { GetBaseConfiguration().m_seed = seed; });
    }

    float FastNoise2GradientComponentBase::GetFrequency() const
    {
        return GetBaseConfiguration().m_frequency;
    }

    void FastNoise2GradientComponentBase::SetFrequency(float frequency)
    {
        ModifyConfiguration([this, frequency]() { GetBaseConfiguration().m_frequency = AZ::GetMax(frequency, MinFrequency); });
    }

    FastNoise2FractalType FastNoise2GradientComponentBase::GetFractalType() const
    {
        return GetBaseConfiguration().m_fractalType;
    }

    void FastNoise2GradientComponentBase::SetFractalType(FastNoise2FractalType type)
    {
        ModifyConfiguration([this, type]() { GetBaseConfiguration().m_fractalType = type; });
    }

    int FastNoise2GradientComponentBase::GetOctaves() const
    {
        return GetBaseConfiguration().m_octaves;
    }

    void FastNoise2GradientComponentBase::SetOctaves(int octaves)
    {
        ModifyConfiguration([this, octaves]() { GetBaseConfiguration().m_octaves = AZ::GetMax(octaves, 1); });
    }

    float FastNoise2GradientComponentBase::GetLacunarity() const
    {
        return GetBaseConfiguration().m_lacunarity;
    }

    void FastNoise2GradientComponentBase::SetLacunarity(float lacunarity)
    {
        ModifyConfiguration([this, lacunarity]() { GetBaseConfiguration().m_lacunarity = lacunarity; });
    }

    float FastNoise2GradientComponentBase::GetGain() const
    {
        return GetBaseConfiguration().m_gain;
    }

    void FastNoise2GradientComponentBase::SetGain(float gain)
    {
        ModifyConfiguration([this, gain]() { GetBaseConfiguration().m_gain = gain; });
    }

    float FastNoise2GradientComponentBase::GetWeightedStrength() const
    {
        return GetBaseConfiguration().m_weightedStrength;
    }

    void FastNoise2GradientComponentBase::SetWeightedStrength(float weightedStrength)
    {
        ModifyConfiguration([this, weightedStrength]() { GetBaseConfiguration().m_weightedStrength = weightedStrength; });
    }

    //////////////////////////////////////////////////////////////////////////
    // FastNoise2CellularGradientComponentBase

    void FastNoise2CellularGradientComponentBase::Reflect(AZ::ReflectContext* context)
    {
        FastNoise2GradientComponentBase::Reflect(context);
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context);
            serializeContext && IsSharedTypeReflectionNeeded(*serializeContext, azrtti_typeid<FastNoise2CellularGradientComponentBase>()))
        {
            FastNoise2CellularGradientConfig::Reflect(context);

            serializeContext->Class<FastNoise2CellularGradientComponentBase, FastNoise2GradientComponentBase>()
                ->Version(0)
                ;
        }

        if (auto behaviorContext = azrtti_cast<AZ::BehaviorContext*>(context);
            behaviorContext && IsSharedBusReflectionNeeded(*behaviorContext, "FastNoise2CellularGradientRequestBus"))
        {
            behaviorContext->EBus<FastNoise2CellularGradientRequestBus>("FastNoise2CellularGradientRequestBus")
                ->Attribute(AZ::Script::Attributes::Category, "Vegetation")
                ->Event("GetDistanceFunction", &FastNoise2CellularGradientRequestBus::Events::GetDistanceFunction)
                ->Event("SetDistanceFunction", &FastNoise2CellularGradientRequestBus::Events::SetDistanceFunction)
                ->VirtualProperty("DistanceFunction", "GetDistanceFunction", "SetDistanceFunction")
                ->Event("GetMinkowskiP", &FastNoise2CellularGradientRequestBus::Events::GetMinkowskiP)
                ->Event("SetMinkowskiP", &FastNoise2CellularGradientRequestBus::Events::SetMinkowskiP)
                ->VirtualProperty("MinkowskiP", "GetMinkowskiP", "SetMinkowskiP")
                ->Event("GetGridJitter", &FastNoise2CellularGradientRequestBus::Events::GetGridJitter)
                ->Event("SetGridJitter", &FastNoise2CellularGradientRequestBus::Events::SetGridJitter)
                ->VirtualProperty("GridJitter", "GetGridJitter", "SetGridJitter")
                ->Event("GetSizeJitter", &FastNoise2CellularGradientRequestBus::Events::GetSizeJitter)
                ->Event("SetSizeJitter", &FastNoise2CellularGradientRequestBus::Events::SetSizeJitter)
                ->VirtualProperty("SizeJitter", "GetSizeJitter", "SetSizeJitter")
                ;
        }
    }

    void FastNoise2CellularGradientComponentBase::Activate()
    {
        FastNoise2GradientComponentBase::Activate();
        FastNoise2CellularGradientRequestBus::Handler::BusConnect(GetEntityId());
    }

    void FastNoise2CellularGradientComponentBase::Deactivate()
    {
        FastNoise2CellularGradientRequestBus::Handler::BusDisconnect();
        FastNoise2GradientComponentBase::Deactivate();
    }

    FastNoise2DistanceFunction FastNoise2CellularGradientComponentBase::GetDistanceFunction() const
    {
        return GetCellularConfiguration().m_distanceFunction;
    }

    void FastNoise2CellularGradientComponentBase::SetDistanceFunction(FastNoise2DistanceFunction distanceFunction)
    {
        ModifyConfiguration([this, distanceFunction]() { GetCellularConfiguration().m_distanceFunction = distanceFunction; });
    }

    float FastNoise2CellularGradientComponentBase::GetMinkowskiP() const
    {
        return GetCellularConfiguration().m_minkowskiP;
    }

    void FastNoise2CellularGradientComponentBase::SetMinkowskiP(float minkowskiP)
    {
        ModifyConfiguration([this, minkowskiP]() { GetCellularConfiguration().m_minkowskiP = minkowskiP; });
    }

    float FastNoise2CellularGradientComponentBase::GetGridJitter() const
    {
        return GetCellularConfiguration().m_gridJitter;
    }

    void FastNoise2CellularGradientComponentBase::SetGridJitter(float gridJitter)
    {
        ModifyConfiguration([this, gridJitter]() { GetCellularConfiguration().m_gridJitter = gridJitter; });
    }

    float FastNoise2CellularGradientComponentBase::GetSizeJitter() const
    {
        return GetCellularConfiguration().m_sizeJitter;
    }

    void FastNoise2CellularGradientComponentBase::SetSizeJitter(float sizeJitter)
    {
        ModifyConfiguration([this, sizeJitter]() { GetCellularConfiguration().m_sizeJitter = sizeJitter; });
    }

    //////////////////////////////////////////////////////////////////////////
    // Noise type components

    FastNoise2PerlinGradientComponent::FastNoise2PerlinGradientComponent(const FastNoise2PerlinGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoise2PerlinGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoise2GradientComponentBase::Reflect(context);
        FastNoise2PerlinGradientConfig::Reflect(context);
        ReflectComponent<FastNoise2PerlinGradientComponent, FastNoise2GradientComponentBase>(context, "FastNoise2PerlinGradientComponentTypeId", &FastNoise2PerlinGradientComponent::m_configuration);
    }

    bool FastNoise2PerlinGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return ReadInComponentConfig(m_configuration, baseConfig);
    }

    bool FastNoise2PerlinGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return WriteOutComponentConfig(m_configuration, outBaseConfig);
    }

    void FastNoise2PerlinGradientComponent::CreateSourceNode(FastNoise2Generator& generator) const
    {
        generator.m_source = CreateScaledNode<FastNoise::Perlin>(m_configuration);
    }

    FastNoise2SimplexGradientComponent::FastNoise2SimplexGradientComponent(const FastNoise2SimplexGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoise2SimplexGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoise2GradientComponentBase::Reflect(context);
        FastNoise2SimplexGradientConfig::Reflect(context);
        ReflectComponent<FastNoise2SimplexGradientComponent, FastNoise2GradientComponentBase>(context, "FastNoise2SimplexGradientComponentTypeId", &FastNoise2SimplexGradientComponent::m_configuration);
    }

    bool FastNoise2SimplexGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return ReadInComponentConfig(m_configuration, baseConfig);
    }

    bool FastNoise2SimplexGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return WriteOutComponentConfig(m_configuration, outBaseConfig);
    }

    void FastNoise2SimplexGradientComponent::CreateSourceNode(FastNoise2Generator& generator) const
    {
        generator.m_source = CreateScaledNode<FastNoise::Simplex>(m_configuration);
    }

    FastNoise2SuperSimplexGradientComponent::FastNoise2SuperSimplexGradientComponent(const FastNoise2SuperSimplexGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoise2SuperSimplexGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoise2GradientComponentBase::Reflect(context);
        FastNoise2SuperSimplexGradientConfig::Reflect(context);
        ReflectComponent<FastNoise2SuperSimplexGradientComponent, FastNoise2GradientComponentBase>(context, "FastNoise2SuperSimplexGradientComponentTypeId", &FastNoise2SuperSimplexGradientComponent::m_configuration);
    }

    bool FastNoise2SuperSimplexGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return ReadInComponentConfig(m_configuration, baseConfig);
    }

    bool FastNoise2SuperSimplexGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return WriteOutComponentConfig(m_configuration, outBaseConfig);
    }

    void FastNoise2SuperSimplexGradientComponent::CreateSourceNode(FastNoise2Generator& generator) const
    {
        generator.m_source = CreateScaledNode<FastNoise::SuperSimplex>(m_configuration);
    }

    FastNoise2ValueGradientComponent::FastNoise2ValueGradientComponent(const FastNoise2ValueGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoise2ValueGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoise2GradientComponentBase::Reflect(context);
        FastNoise2ValueGradientConfig::Reflect(context);
        ReflectComponent<FastNoise2ValueGradientComponent, FastNoise2GradientComponentBase>(context, "FastNoise2ValueGradientComponentTypeId", &FastNoise2ValueGradientComponent::m_configuration);
    }

    bool FastNoise2ValueGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return ReadInComponentConfig(m_configuration, baseConfig);
    }

    bool FastNoise2ValueGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return WriteOutComponentConfig(m_configuration, outBaseConfig);
    }

    void FastNoise2ValueGradientComponent::CreateSourceNode(FastNoise2Generator& generator) const
    {
        generator.m_source = CreateScaledNode<FastNoise::Value>(m_configuration);
    }

    FastNoise2CellularValueGradientComponent::FastNoise2CellularValueGradientComponent(const FastNoise2CellularValueGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoise2CellularValueGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoise2CellularGradientComponentBase::Reflect(context);
        FastNoise2CellularValueGradientConfig::Reflect(context);
        ReflectComponent<FastNoise2CellularValueGradientComponent, FastNoise2CellularGradientComponentBase>(context, "FastNoise2CellularValueGradientComponentTypeId", &FastNoise2CellularValueGradientComponent::m_configuration);
    }

    bool FastNoise2CellularValueGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return ReadInComponentConfig(m_configuration, baseConfig);
    }

    bool FastNoise2CellularValueGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return WriteOutComponentConfig(m_configuration, outBaseConfig);
    }

    void FastNoise2CellularValueGradientComponent::CreateSourceNode(FastNoise2Generator& generator) const
    {
        auto node = CreateCellularNode<FastNoise::CellularValue>(m_configuration);
        node->SetValueIndex(AZ::GetClamp(m_configuration.m_valueIndex, 0, MaxCellularIndex));
        generator.m_source = node;
    }

    FastNoise2CellularDistanceGradientComponent::FastNoise2CellularDistanceGradientComponent(const FastNoise2CellularDistanceGradientConfig& configuration)
        : m_configuration(configuration)
    {
    }

    void FastNoise2CellularDistanceGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        FastNoise2CellularGradientComponentBase::Reflect(context);
        FastNoise2CellularDistanceGradientConfig::Reflect(context);
        ReflectComponent<FastNoise2CellularDistanceGradientComponent, FastNoise2CellularGradientComponentBase>(context, "FastNoise2CellularDistanceGradientComponentTypeId", &FastNoise2CellularDistanceGradientComponent::m_configuration);
    }

    bool FastNoise2CellularDistanceGradientComponent::ReadInConfig(const AZ::ComponentConfig* baseConfig)
    {
        return ReadInComponentConfig(m_configuration, baseConfig);
    }

    bool FastNoise2CellularDistanceGradientComponent::WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const
    {
        return WriteOutComponentConfig(m_configuration, outBaseConfig);
    }

    void FastNoise2CellularDistanceGradientComponent::CreateSourceNode(FastNoise2Generator& generator) const
    {
        auto node = CreateCellularNode<FastNoise::CellularDistance>(m_configuration);
        node->SetDistanceIndex0(AZ::GetClamp(m_configuration.m_distanceIndex0, 0, MaxCellularIndex));
        node->SetDistanceIndex1(AZ::GetClamp(m_configuration.m_distanceIndex1, 0, MaxCellularIndex));
        node->SetReturnType(static_cast<FastNoise::CellularDistance::ReturnType>(m_configuration.m_returnType));
        generator.m_source = node;
    }
} // namespace FastNoiseGem
