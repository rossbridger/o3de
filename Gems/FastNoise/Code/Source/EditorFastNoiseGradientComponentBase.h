/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzFramework/Translation/TranslationDef.h>
#include <GradientSignal/Editor/EditorGradientComponentBase.h>

#include "FastNoiseLegacyMigration.h"

namespace FastNoiseGem
{
    //! Shared editor reflection for the FastNoise noise components. The editor component for a noise type only needs to
    //! derive from EditorGradientComponentBase and call ReflectFastNoiseEditorComponent<TEditorComponent>(context) from
    //! its Reflect implementation.
    template<typename TEditorComponent>
    void ReflectFastNoiseEditorComponent(AZ::ReflectContext* context)
    {
        TEditorComponent::BaseClassType::Reflect(context);

        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            FastNoiseMigration::DeprecateClassOnce(
                *serializeContext,
                "EditorFastNoiseGradientComponent",
                AZ::Uuid("{FD018DE5-5EB4-4219-9D0C-CB3C55DE656B}"),
                [](AZ::SerializeContext& context, AZ::SerializeContext::DataElementNode& classElement)
                {
                    // EditorFastNoise<Value/Perlin/Simplex/White/CellularDistance>GradientComponent type ids.
                    const AZ::TypeId targetTypeIds[FastNoiseMigration::TargetCount] = {
                        AZ::TypeId("{C103F581-E8CE-4FF0-9CA8-D532C4267098}"),
                        AZ::TypeId("{C1EADC44-6327-4B3C-ADA7-35A9362FA8A4}"),
                        AZ::TypeId("{EA99B4A4-1350-4BE9-A3D2-3EBD846DA61B}"),
                        AZ::TypeId("{A34FEF5F-6134-42FE-BD10-76C434EB5769}"),
                        AZ::TypeId("{8410D42B-5920-4025-B019-F09C5F48F7B1}"),
                        AZ::TypeId("{5D320EDA-1078-484F-8A88-98A6D4B49260}"),
                    };
                    return FastNoiseMigration::ConvertLegacyNoiseComponent(context, classElement, targetTypeIds);
                });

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

} // namespace FastNoiseGem
