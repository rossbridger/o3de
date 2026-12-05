/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "EditorFastNoise2GradientComponent.h"
#include <AzFramework/Translation/TranslationDef.h>

namespace FastNoiseGem
{
    namespace
    {
        template<typename TEditorComponent>
        void ReflectEditorComponent(AZ::ReflectContext* context)
        {
            TEditorComponent::BaseClassType::Reflect(context);

            if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
            {
                serializeContext->Class<TEditorComponent, typename TEditorComponent::BaseClassType>()
                    ->Version(0)
                    ;

                if (auto editContext = serializeContext->GetEditContext())
                {
                    editContext->Class<TEditorComponent>(TEditorComponent::s_componentName, TEditorComponent::s_componentDescription)
                        ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                        ->Attribute(AZ::Edit::Attributes::Icon, TEditorComponent::s_icon)
                        ->Attribute(AZ::Edit::Attributes::ViewportIcon, TEditorComponent::s_viewportIcon)
                        ->Attribute(AZ::Edit::Attributes::HelpPageURL, TEditorComponent::s_helpUrl)
                        ->Attribute(AZ::Edit::Attributes::Category, TEditorComponent::s_categoryName)
                        ->Attribute(AZ::Edit::Attributes::AppearsInAddComponentMenu, AZ_CRC_CE("Game"))
                        ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                        ->UIElement(AZ::Edit::UIHandlers::Button, QT_TRANSLATE_NOOP("FastNoiseGem", "GenerateRandomSeed"), QT_TRANSLATE_NOOP("FastNoiseGem", "Generate a new random seed"))
                        ->Attribute(AZ::Edit::Attributes::NameLabelOverride, "")
                        ->Attribute(AZ::Edit::Attributes::ButtonText, QT_TRANSLATE_NOOP("FastNoiseGem", "Generate Random Seed"))
                        ->Attribute(AZ::Edit::Attributes::ChangeNotify, &TEditorComponent::OnGenerateRandomSeed)
                        ;
                }
            }
        }
    } // namespace

    void EditorFastNoise2PerlinGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectEditorComponent<EditorFastNoise2PerlinGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoise2PerlinGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }

    void EditorFastNoise2SimplexGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectEditorComponent<EditorFastNoise2SimplexGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoise2SimplexGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }

    void EditorFastNoise2SuperSimplexGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectEditorComponent<EditorFastNoise2SuperSimplexGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoise2SuperSimplexGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }

    void EditorFastNoise2ValueGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectEditorComponent<EditorFastNoise2ValueGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoise2ValueGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }

    void EditorFastNoise2CellularValueGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectEditorComponent<EditorFastNoise2CellularValueGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoise2CellularValueGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }

    void EditorFastNoise2CellularDistanceGradientComponent::Reflect(AZ::ReflectContext* context)
    {
        ReflectEditorComponent<EditorFastNoise2CellularDistanceGradientComponent>(context);
    }

    AZ::Crc32 EditorFastNoise2CellularDistanceGradientComponent::OnGenerateRandomSeed()
    {
        m_configuration.m_seed = rand();
        return AZ::Crc32(ConfigurationChanged());
    }
} // namespace FastNoiseGem
