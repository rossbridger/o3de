/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/Component.h>
#include <AzCore/RTTI/TypeInfo.h>
#include <AzCore/std/parallel/shared_mutex.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <GradientSignal/Ebuses/GradientRequestBus.h>
#include <GradientSignal/Ebuses/GradientTransformRequestBus.h>
#include <FastNoise/Ebuses/FastNoise2GradientRequestBus.h>

// FastNoise2 declares a 'FastNoise' namespace, which collides with the 'FastNoise' class of the legacy FastNoise library
// used by FastNoiseGradientComponent. The FastNoise2 types are therefore kept out of this header.

namespace LmbrCentral
{
    template<typename, typename>
    class EditorWrappedComponentBase;
}

namespace FastNoiseGem
{
    struct FastNoise2Generator;

    //////////////////////////////////////////////////////////////////////////
    // Configurations

    class FastNoise2GradientConfig
        : public AZ::ComponentConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2GradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2GradientConfig, "{2B0D6D0E-7F4B-4A58-9E3E-53F0C3A4D7B1}", AZ::ComponentConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoise2GradientConfig& rhs) const;

        AZ::u32 GetFractalParameterVisibility() const;

        int m_seed = 1;
        float m_frequency = 1.0f;

        FastNoise2FractalType m_fractalType = FastNoise2FractalType::None;
        int m_octaves = 3;
        float m_lacunarity = 2.0f;
        float m_gain = 0.5f;
        float m_weightedStrength = 0.0f;
    };

    class FastNoise2PerlinGradientConfig
        : public FastNoise2GradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2PerlinGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2PerlinGradientConfig, "{5E7C1E52-3B0A-4C1F-8F0D-2A6E9B7C4D13}", FastNoise2GradientConfig);
        static void Reflect(AZ::ReflectContext* context);
    };

    class FastNoise2SimplexGradientConfig
        : public FastNoise2GradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2SimplexGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2SimplexGradientConfig, "{0D4F8A3C-6E21-4B7D-9C5A-1F3E8B2D6A47}", FastNoise2GradientConfig);
        static void Reflect(AZ::ReflectContext* context);
    };

    class FastNoise2SuperSimplexGradientConfig
        : public FastNoise2GradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2SuperSimplexGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2SuperSimplexGradientConfig, "{9A2B6C4E-1D3F-4E85-B7A9-6C0D2E4F8B31}", FastNoise2GradientConfig);
        static void Reflect(AZ::ReflectContext* context);
    };

    class FastNoise2ValueGradientConfig
        : public FastNoise2GradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2ValueGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2ValueGradientConfig, "{E3C5A7B9-2F4D-4A16-8B0C-7D9E1F3A5C62}", FastNoise2GradientConfig);
        static void Reflect(AZ::ReflectContext* context);
    };

    class FastNoise2CellularGradientConfig
        : public FastNoise2GradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2CellularGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2CellularGradientConfig, "{4C6E8A0B-3D5F-4B27-9A1C-8E0F2A4B6D73}", FastNoise2GradientConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoise2CellularGradientConfig& rhs) const;

        AZ::u32 GetMinkowskiParameterVisibility() const;

        FastNoise2DistanceFunction m_distanceFunction = FastNoise2DistanceFunction::EuclideanSquared;
        float m_minkowskiP = 1.5f;
        float m_gridJitter = 1.0f;
        float m_sizeJitter = 0.0f;
    };

    class FastNoise2CellularValueGradientConfig
        : public FastNoise2CellularGradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2CellularValueGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2CellularValueGradientConfig, "{7F9B1D3E-5A6C-4E38-B2D4-0A1C3E5F7B84}", FastNoise2CellularGradientConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoise2CellularValueGradientConfig& rhs) const;

        int m_valueIndex = 0;
    };

    class FastNoise2CellularDistanceGradientConfig
        : public FastNoise2CellularGradientConfig
    {
    public:
        AZ_CLASS_ALLOCATOR(FastNoise2CellularDistanceGradientConfig, AZ::SystemAllocator);
        AZ_RTTI(FastNoise2CellularDistanceGradientConfig, "{1A3C5E7F-9B2D-4F49-A6C8-2E4A6C8E0D95}", FastNoise2CellularGradientConfig);
        static void Reflect(AZ::ReflectContext* context);

        bool operator==(const FastNoise2CellularDistanceGradientConfig& rhs) const;

        int m_distanceIndex0 = 0;
        int m_distanceIndex1 = 1;
        FastNoise2CellularDistanceReturnType m_returnType = FastNoise2CellularDistanceReturnType::Index0;
    };

    //////////////////////////////////////////////////////////////////////////
    // Components

    //! Implements the gradient queries for a FastNoise2 node tree. Each noise type derives from this and builds its source node.
    class FastNoise2GradientComponentBase
        : public AZ::Component
        , private GradientSignal::GradientRequestBus::Handler
        , private GradientSignal::GradientTransformNotificationBus::Handler
        , private FastNoise2GradientRequestBus::Handler
    {
    public:
        AZ_RTTI(FastNoise2GradientComponentBase, "{6B8D0F2A-4C5E-4A3B-9D7F-1B3D5F7A9C06}", AZ::Component);
        static void GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& services);
        static void GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& services);
        static void GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& services);
        static void Reflect(AZ::ReflectContext* context);

        FastNoise2GradientComponentBase();
        ~FastNoise2GradientComponentBase() override;

        // AZ::Component overrides...
        void Activate() override;
        void Deactivate() override;

        // GradientRequestBus overrides...
        float GetValue(const GradientSignal::GradientSampleParams& sampleParams) const override;
        void GetValues(AZStd::span<const AZ::Vector3> positions, AZStd::span<float> outValues) const override;

    protected:
        virtual FastNoise2GradientConfig& GetBaseConfiguration() = 0;
        virtual const FastNoise2GradientConfig& GetBaseConfiguration() const = 0;

        //! Creates the noise source node; the base class wraps it in the configured fractal.
        virtual void CreateSourceNode(FastNoise2Generator& generator) const = 0;

        //! Applies a configuration change, rebuilds the node tree and notifies dependents.
        template<typename TModifier>
        void ModifyConfiguration(TModifier&& modifier);

    private:
        void RebuildGenerator();

        // GradientTransformNotificationBus overrides...
        void OnGradientTransformChanged(const GradientSignal::GradientTransform& newTransform) override;

        // FastNoise2GradientRequestBus overrides...
        int GetRandomSeed() const override;
        void SetRandomSeed(int seed) override;
        float GetFrequency() const override;
        void SetFrequency(float frequency) override;
        FastNoise2FractalType GetFractalType() const override;
        void SetFractalType(FastNoise2FractalType type) override;
        int GetOctaves() const override;
        void SetOctaves(int octaves) override;
        float GetLacunarity() const override;
        void SetLacunarity(float lacunarity) override;
        float GetGain() const override;
        void SetGain(float gain) override;
        float GetWeightedStrength() const override;
        void SetWeightedStrength(float weightedStrength) override;

        AZStd::unique_ptr<FastNoise2Generator> m_generator;
        GradientSignal::GradientTransform m_gradientTransform;
        mutable AZStd::shared_mutex m_queryMutex;
    };

    //! Adds the FastNoise2CellularGradientRequestBus to the cellular noise components.
    class FastNoise2CellularGradientComponentBase
        : public FastNoise2GradientComponentBase
        , private FastNoise2CellularGradientRequestBus::Handler
    {
    public:
        AZ_RTTI(FastNoise2CellularGradientComponentBase, "{8D0F2B4C-6E7A-4C5D-B1F3-3D5F7B9C1E28}", FastNoise2GradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        // AZ::Component overrides...
        void Activate() override;
        void Deactivate() override;

    protected:
        virtual FastNoise2CellularGradientConfig& GetCellularConfiguration() = 0;
        virtual const FastNoise2CellularGradientConfig& GetCellularConfiguration() const = 0;

    private:
        // FastNoise2CellularGradientRequestBus overrides...
        FastNoise2DistanceFunction GetDistanceFunction() const override;
        void SetDistanceFunction(FastNoise2DistanceFunction distanceFunction) override;
        float GetMinkowskiP() const override;
        void SetMinkowskiP(float minkowskiP) override;
        float GetGridJitter() const override;
        void SetGridJitter(float gridJitter) override;
        float GetSizeJitter() const override;
        void SetSizeJitter(float sizeJitter) override;
    };

    inline constexpr AZ::TypeId FastNoise2PerlinGradientComponentTypeId{ "{A1B3C5D7-E9F1-4A3B-8C5D-7E9F1A3B5C70}" };
    inline constexpr AZ::TypeId FastNoise2SimplexGradientComponentTypeId{ "{B2C4D6E8-F0A2-4B4C-9D6E-8F0A2B4C6D81}" };
    inline constexpr AZ::TypeId FastNoise2SuperSimplexGradientComponentTypeId{ "{C3D5E7F9-A1B3-4C5D-AE7F-9A1B3C5D7E92}" };
    inline constexpr AZ::TypeId FastNoise2ValueGradientComponentTypeId{ "{D4E6F8A0-B2C4-4D6E-BF8A-0B2C4D6E8FA3}" };
    inline constexpr AZ::TypeId FastNoise2CellularValueGradientComponentTypeId{ "{E5F7A9B1-C3D5-4E7F-80A9-1C3D5E7F9AB4}" };
    inline constexpr AZ::TypeId FastNoise2CellularDistanceGradientComponentTypeId{ "{F6A8B0C2-D4E6-4F80-91B0-2D4E6F80ABC5}" };

    class FastNoise2PerlinGradientComponent
        : public FastNoise2GradientComponentBase
    {
    public:
        friend class EditorFastNoise2PerlinGradientComponent;
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoise2PerlinGradientComponent, FastNoise2PerlinGradientComponentTypeId, FastNoise2GradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoise2PerlinGradientComponent(const FastNoise2PerlinGradientConfig& configuration);
        FastNoise2PerlinGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoise2GradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoise2GradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoise2Generator& generator) const override;

        FastNoise2PerlinGradientConfig m_configuration;
    };

    class FastNoise2SimplexGradientComponent
        : public FastNoise2GradientComponentBase
    {
    public:
        friend class EditorFastNoise2SimplexGradientComponent;
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoise2SimplexGradientComponent, FastNoise2SimplexGradientComponentTypeId, FastNoise2GradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoise2SimplexGradientComponent(const FastNoise2SimplexGradientConfig& configuration);
        FastNoise2SimplexGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoise2GradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoise2GradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoise2Generator& generator) const override;

        FastNoise2SimplexGradientConfig m_configuration;
    };

    class FastNoise2SuperSimplexGradientComponent
        : public FastNoise2GradientComponentBase
    {
    public:
        friend class EditorFastNoise2SuperSimplexGradientComponent;
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoise2SuperSimplexGradientComponent, FastNoise2SuperSimplexGradientComponentTypeId, FastNoise2GradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoise2SuperSimplexGradientComponent(const FastNoise2SuperSimplexGradientConfig& configuration);
        FastNoise2SuperSimplexGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoise2GradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoise2GradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoise2Generator& generator) const override;

        FastNoise2SuperSimplexGradientConfig m_configuration;
    };

    class FastNoise2ValueGradientComponent
        : public FastNoise2GradientComponentBase
    {
    public:
        friend class EditorFastNoise2ValueGradientComponent;
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoise2ValueGradientComponent, FastNoise2ValueGradientComponentTypeId, FastNoise2GradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoise2ValueGradientComponent(const FastNoise2ValueGradientConfig& configuration);
        FastNoise2ValueGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoise2GradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoise2GradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoise2Generator& generator) const override;

        FastNoise2ValueGradientConfig m_configuration;
    };

    class FastNoise2CellularValueGradientComponent
        : public FastNoise2CellularGradientComponentBase
    {
    public:
        friend class EditorFastNoise2CellularValueGradientComponent;
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoise2CellularValueGradientComponent, FastNoise2CellularValueGradientComponentTypeId, FastNoise2CellularGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoise2CellularValueGradientComponent(const FastNoise2CellularValueGradientConfig& configuration);
        FastNoise2CellularValueGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoise2GradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoise2GradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        FastNoise2CellularGradientConfig& GetCellularConfiguration() override { return m_configuration; }
        const FastNoise2CellularGradientConfig& GetCellularConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoise2Generator& generator) const override;

        FastNoise2CellularValueGradientConfig m_configuration;
    };

    class FastNoise2CellularDistanceGradientComponent
        : public FastNoise2CellularGradientComponentBase
    {
    public:
        friend class EditorFastNoise2CellularDistanceGradientComponent;
        template<typename, typename> friend class LmbrCentral::EditorWrappedComponentBase;
        AZ_COMPONENT(FastNoise2CellularDistanceGradientComponent, FastNoise2CellularDistanceGradientComponentTypeId, FastNoise2CellularGradientComponentBase);
        static void Reflect(AZ::ReflectContext* context);

        explicit FastNoise2CellularDistanceGradientComponent(const FastNoise2CellularDistanceGradientConfig& configuration);
        FastNoise2CellularDistanceGradientComponent() = default;

        // AZ::Component overrides...
        bool ReadInConfig(const AZ::ComponentConfig* baseConfig) override;
        bool WriteOutConfig(AZ::ComponentConfig* outBaseConfig) const override;

    protected:
        FastNoise2GradientConfig& GetBaseConfiguration() override { return m_configuration; }
        const FastNoise2GradientConfig& GetBaseConfiguration() const override { return m_configuration; }
        FastNoise2CellularGradientConfig& GetCellularConfiguration() override { return m_configuration; }
        const FastNoise2CellularGradientConfig& GetCellularConfiguration() const override { return m_configuration; }
        void CreateSourceNode(FastNoise2Generator& generator) const override;

        FastNoise2CellularDistanceGradientConfig m_configuration;
    };
} // namespace FastNoiseGem
