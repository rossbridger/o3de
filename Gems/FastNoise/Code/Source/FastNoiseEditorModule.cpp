/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <FastNoiseEditorModule.h>
#include <FastNoiseSystemComponent.h>
#include <EditorFastNoiseGradientComponent.h>
#include <EditorFastNoise2GradientComponent.h>

namespace FastNoiseGem
{
    FastNoiseEditorModule::FastNoiseEditorModule()
    {
        m_descriptors.insert(m_descriptors.end(), {
            EditorFastNoiseGradientComponent::CreateDescriptor(),
            EditorFastNoise2PerlinGradientComponent::CreateDescriptor(),
            EditorFastNoise2SimplexGradientComponent::CreateDescriptor(),
            EditorFastNoise2SuperSimplexGradientComponent::CreateDescriptor(),
            EditorFastNoise2ValueGradientComponent::CreateDescriptor(),
            EditorFastNoise2CellularValueGradientComponent::CreateDescriptor(),
            EditorFastNoise2CellularDistanceGradientComponent::CreateDescriptor(),
        });
    }

    AZ::ComponentTypeList FastNoiseEditorModule::GetRequiredSystemComponents() const
    {
        AZ::ComponentTypeList requiredComponents = FastNoiseModule::GetRequiredSystemComponents();

        return requiredComponents;
    }
}

#if defined(O3DE_GEM_NAME)
AZ_DECLARE_MODULE_CLASS(AZ_JOIN(Gem_, O3DE_GEM_NAME, _Editor), FastNoiseGem::FastNoiseEditorModule)
#else
AZ_DECLARE_MODULE_CLASS(Gem_FastNoise_Editor, FastNoiseGem::FastNoiseEditorModule)
#endif
