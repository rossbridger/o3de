/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include "FastNoiseGradientComponentBase.h"
#include "FastNoiseCellularDistanceGradientComponent.h"
#include "FastNoiseCellularValueGradientComponent.h"

// Migration of the legacy single-component FastNoise integration (the FastNoiseGradientComponent and
// EditorFastNoiseGradientComponent that shipped in earlier O3DE releases) to the per-noise-type components.

namespace FastNoiseGem
{
    namespace FastNoiseMigration
    {
        // Matches the AZ_TYPE_INFO of the legacy FastNoise::NoiseType enum, so the serialized enum value can be
        // read back whether it was written with the enum's own type id or its underlying int type id.
        enum class LegacyNoiseTypeShim : int
        {
        };

        // Matches the legacy FastNoise::CellularReturnType enum the same way.
        enum class LegacyCellularReturnTypeShim : int
        {
        };

        // Legacy FastNoise::NoiseType values: the index of each target noise in the mapping table.
        enum LegacyNoiseTarget
        {
            ValueTarget,
            PerlinTarget,
            SimplexTarget,
            WhiteTarget,
            CellularDistanceTarget,
            CellularValueTarget,
            TargetCount,
        };

        struct LegacyNoiseSettings
        {
            int m_noiseType = 2; // Perlin
            int m_cellularReturnType = 2; // Distance
            int m_seed = 1;
            float m_frequency = 1.0f;
            int m_octaves = 3;
            float m_lacunarity = 2.0f;
            float m_gain = 0.5f;
        };

        // Maps a legacy noise configuration to the closest new noise type and whether it used a fractal.
        inline LegacyNoiseTarget PickLegacyNoiseTarget(const LegacyNoiseSettings& settings, bool& usesFractal)
        {
            usesFractal = false;
            switch (settings.m_noiseType)
            {
            case 0: // Value
                return ValueTarget;
            case 1: // ValueFractal
                usesFractal = true;
                return ValueTarget;
            case 3: // PerlinFractal
                usesFractal = true;
                return PerlinTarget;
            case 4: // Simplex
                return SimplexTarget;
            case 5: // SimplexFractal
                usesFractal = true;
                return SimplexTarget;
            case 6: // Cellular: CellValue maps to the cellular value noise, the distance-based return types to cellular distance
                if (settings.m_cellularReturnType == 0) // CellValue
                {
                    return CellularValueTarget;
                }
                return CellularDistanceTarget;
            case 7: // WhiteNoise
                return WhiteTarget;
            case 8: // Cubic, not available in FastNoise2: value noise is the closest smooth noise
                return ValueTarget;
            case 9: // CubicFractal
                usesFractal = true;
                return ValueTarget;
            case 2: // Perlin
            default:
                return PerlinTarget;
            }
        }

        template<typename T>
        void ReadConfigElement(AZ::SerializeContext::DataElementNode& configElement, AZ::Crc32 fieldCrc, T& outValue)
        {
            const int index = configElement.FindElement(fieldCrc);
            if (index != -1)
            {
                configElement.GetSubElement(index).template GetData<T>(outValue);
            }
        }

        inline LegacyNoiseSettings ReadLegacyNoiseSettings(AZ::SerializeContext::DataElementNode& configElement)
        {
            LegacyNoiseSettings settings;
            LegacyNoiseTypeShim noiseTypeShim = static_cast<LegacyNoiseTypeShim>(settings.m_noiseType);
            ReadConfigElement(configElement, AZ_CRC_CE("NoiseType"), noiseTypeShim);
            settings.m_noiseType = static_cast<int>(noiseTypeShim);
            LegacyCellularReturnTypeShim cellularReturnTypeShim = static_cast<LegacyCellularReturnTypeShim>(settings.m_cellularReturnType);
            ReadConfigElement(configElement, AZ_CRC_CE("CellularReturnType"), cellularReturnTypeShim);
            settings.m_cellularReturnType = static_cast<int>(cellularReturnTypeShim);
            ReadConfigElement(configElement, AZ_CRC_CE("Seed"), settings.m_seed);
            ReadConfigElement(configElement, AZ_CRC_CE("Frequency"), settings.m_frequency);
            ReadConfigElement(configElement, AZ_CRC_CE("Octaves"), settings.m_octaves);
            ReadConfigElement(configElement, AZ_CRC_CE("Lacunarity"), settings.m_lacunarity);
            ReadConfigElement(configElement, AZ_CRC_CE("Gain"), settings.m_gain);
            return settings;
        }

        // Replaces the element's class with a new type while preserving all of its serialized sub elements except
        // the configuration, which is rewritten with the migrated settings. The legacy and new component classes
        // serialize the same base data, so the remaining sub elements are valid as-is.
        template<typename TConfig>
        bool ConvertComponentElement(
            AZ::SerializeContext& context,
            AZ::SerializeContext::DataElementNode& classElement,
            const AZ::TypeId& targetTypeId,
            const LegacyNoiseSettings& settings,
            bool usesFractal)
        {
            AZStd::vector<AZ::SerializeContext::DataElementNode> preservedElements;
            for (int index = 0; index < classElement.GetNumSubElements(); index++)
            {
                if (classElement.GetSubElement(index).GetName() != AZ_CRC_CE("Configuration"))
                {
                    preservedElements.push_back(classElement.GetSubElement(index));
                }
            }

            if (!classElement.Convert(context, targetTypeId))
            {
                return false;
            }

            for (const auto& element : preservedElements)
            {
                classElement.AddElement(element);
            }

            TConfig configuration;
            configuration.m_seed = settings.m_seed;
            configuration.m_frequency = settings.m_frequency;
            configuration.m_octaves = settings.m_octaves;
            configuration.m_lacunarity = settings.m_lacunarity;
            configuration.m_gain = settings.m_gain;
            configuration.m_fractalType = usesFractal ? FastNoiseFractalType::FBm : FastNoiseFractalType::None;
            return classElement.AddElementWithData(context, "Configuration", configuration) != -1;
        }

        // Converts a legacy FastNoiseGradientComponent or EditorFastNoiseGradientComponent element to the per-noise-type
        // component matching its NoiseType setting. targetTypeIds is indexed by LegacyNoiseTarget.
        inline bool ConvertLegacyNoiseComponent(
            AZ::SerializeContext& context,
            AZ::SerializeContext::DataElementNode& classElement,
            const AZ::TypeId (&targetTypeIds)[TargetCount])
        {
            const int configIndex = classElement.FindElement(AZ_CRC_CE("Configuration"));
            if (configIndex == -1)
            {
                return false;
            }

            const LegacyNoiseSettings settings = ReadLegacyNoiseSettings(classElement.GetSubElement(configIndex));

            bool usesFractal = false;
            const LegacyNoiseTarget target = PickLegacyNoiseTarget(settings, usesFractal);

            if (target == CellularDistanceTarget)
            {
                return ConvertComponentElement<FastNoiseCellularDistanceGradientConfig>(
                    context, classElement, targetTypeIds[target], settings, usesFractal);
            }
            if (target == CellularValueTarget)
            {
                return ConvertComponentElement<FastNoiseCellularValueGradientConfig>(
                    context, classElement, targetTypeIds[target], settings, usesFractal);
            }
            return ConvertComponentElement<FastNoiseGradientConfig>(
                context, classElement, targetTypeIds[target], settings, usesFractal);
        }

        // ClassDeprecate asserts when a class is registered twice, and every FastNoise component reflects the shared
        // base types, so guard the registration on the deprecated class not being present yet.
        inline void DeprecateClassOnce(
            AZ::SerializeContext& context, const char* name, const AZ::Uuid& typeId, AZ::SerializeContext::VersionConverter converter)
        {
            if (context.IsRemovingReflection() || context.FindClassData(typeId) == nullptr)
            {
                context.ClassDeprecate(name, typeId, converter);
            }
        }
    } // namespace FastNoiseMigration
} // namespace FastNoiseGem

namespace AZ
{
    AZ_TYPE_INFO_SPECIALIZE(FastNoiseGem::FastNoiseMigration::LegacyNoiseTypeShim, "{0B54F0FB-F5D2-49DF-B5F8-30B209978D59}");
    AZ_TYPE_INFO_SPECIALIZE(FastNoiseGem::FastNoiseMigration::LegacyCellularReturnTypeShim, "{31CDBAC6-882C-4330-8C68-4039FE4D1A48}");
} // namespace AZ
