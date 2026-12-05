/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <GradientSignal/Editor/EditorGradientComponentBase.h>
#include "FastNoise2GradientComponent.h"

namespace FastNoiseGem
{
    class EditorFastNoise2PerlinGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoise2PerlinGradientComponent, FastNoise2PerlinGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoise2PerlinGradientComponent, FastNoise2PerlinGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoise2PerlinGradientComponent, "{DD385EE4-B05A-4FC8-8F70-6DA403918FD6}", BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise2 Perlin Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient by sampling FastNoise2 Perlin noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };

    class EditorFastNoise2SimplexGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoise2SimplexGradientComponent, FastNoise2SimplexGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoise2SimplexGradientComponent, FastNoise2SimplexGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoise2SimplexGradientComponent, "{D36281AF-72ED-40AE-AE3F-18AACF7E5A32}", BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise2 Simplex Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient by sampling FastNoise2 Simplex noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };

    class EditorFastNoise2SuperSimplexGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoise2SuperSimplexGradientComponent, FastNoise2SuperSimplexGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoise2SuperSimplexGradientComponent, FastNoise2SuperSimplexGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoise2SuperSimplexGradientComponent, "{B72C1A41-C4FC-464D-8767-87C17EA0B4F4}", BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise2 SuperSimplex Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient by sampling FastNoise2 SuperSimplex noise, a smoother variant of Simplex noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };

    class EditorFastNoise2ValueGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoise2ValueGradientComponent, FastNoise2ValueGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoise2ValueGradientComponent, FastNoise2ValueGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoise2ValueGradientComponent, "{9177AE91-0A53-4150-BF7C-4B4F43CB438B}", BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise2 Value Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient by sampling FastNoise2 Value noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };

    class EditorFastNoise2CellularValueGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoise2CellularValueGradientComponent, FastNoise2CellularValueGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoise2CellularValueGradientComponent, FastNoise2CellularValueGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoise2CellularValueGradientComponent, "{2958C193-E9D1-44BA-8FE9-A863A556784A}", BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise2 Cellular Value Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient from the value of the closest cells using FastNoise2 Cellular noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };

    class EditorFastNoise2CellularDistanceGradientComponent
        : public GradientSignal::EditorGradientComponentBase<FastNoise2CellularDistanceGradientComponent, FastNoise2CellularDistanceGradientConfig>
    {
    public:
        using BaseClassType = GradientSignal::EditorGradientComponentBase<FastNoise2CellularDistanceGradientComponent, FastNoise2CellularDistanceGradientConfig>;
        AZ_EDITOR_COMPONENT(EditorFastNoise2CellularDistanceGradientComponent, "{D2ABA1B9-D5C8-4AEE-8899-AB2AB613BCCD}", BaseClassType);
        static void Reflect(AZ::ReflectContext* context);

        static constexpr const char* const s_categoryName = "Gradients";
        static constexpr const char* const s_componentName = "FastNoise2 Cellular Distance Gradient";
        static constexpr const char* const s_componentDescription = "Generates a gradient from the distance to the closest cells using FastNoise2 Cellular noise";
        static constexpr const char* const s_icon = "Editor/Icons/Components/Gradient.svg";
        static constexpr const char* const s_viewportIcon = "Editor/Icons/Components/Viewport/Gradient.svg";
        static constexpr const char* const s_helpUrl = "";

        AZ::Crc32 OnGenerateRandomSeed();
    };
} // namespace FastNoiseGem
