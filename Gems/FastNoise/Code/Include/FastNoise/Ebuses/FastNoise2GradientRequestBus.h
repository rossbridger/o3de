/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Component/ComponentBus.h>
#include <AzCore/RTTI/TypeInfoSimple.h>

namespace FastNoiseGem
{
    //! Fractal applied on top of a FastNoise2 noise source.
    enum class FastNoise2FractalType : AZ::u8
    {
        None,
        FBm,
        Ridged,
    };

    //! Mirrors FastNoise::DistanceFunction.
    enum class FastNoise2DistanceFunction : AZ::u8
    {
        Euclidean,
        EuclideanSquared,
        Manhattan,
        Hybrid,
        MaxAxis,
        Minkowski,
    };

    //! Mirrors FastNoise::CellularDistance::ReturnType.
    enum class FastNoise2CellularDistanceReturnType : AZ::u8
    {
        Index0,
        Index0Add1,
        Index0Sub1,
        Index0Mul1,
        Index0Div1,
    };
} // namespace FastNoiseGem

namespace AZ
{
    AZ_TYPE_INFO_SPECIALIZE(FastNoiseGem::FastNoise2FractalType, "{5B0C9F63-2E86-4E2B-9D7A-6A2F5C1C7E41}");
    AZ_TYPE_INFO_SPECIALIZE(FastNoiseGem::FastNoise2DistanceFunction, "{C0E1B3B6-0B5F-4D84-8E6D-3F2E6B2A9D17}");
    AZ_TYPE_INFO_SPECIALIZE(FastNoiseGem::FastNoise2CellularDistanceReturnType, "{8F3A7D52-6C1E-4B8A-A0E4-2D9B7F5C3E68}");
} // namespace AZ

namespace FastNoiseGem
{
    //! Settings shared by every FastNoise2 gradient component.
    class FastNoise2GradientRequests
        : public AZ::ComponentBus
    {
    public:
        static const AZ::EBusHandlerPolicy HandlerPolicy = AZ::EBusHandlerPolicy::Single;

        virtual int GetRandomSeed() const = 0;
        virtual void SetRandomSeed(int seed) = 0;

        virtual float GetFrequency() const = 0;
        virtual void SetFrequency(float frequency) = 0;

        virtual FastNoise2FractalType GetFractalType() const = 0;
        virtual void SetFractalType(FastNoise2FractalType type) = 0;

        virtual int GetOctaves() const = 0;
        virtual void SetOctaves(int octaves) = 0;

        virtual float GetLacunarity() const = 0;
        virtual void SetLacunarity(float lacunarity) = 0;

        virtual float GetGain() const = 0;
        virtual void SetGain(float gain) = 0;

        virtual float GetWeightedStrength() const = 0;
        virtual void SetWeightedStrength(float weightedStrength) = 0;
    };

    using FastNoise2GradientRequestBus = AZ::EBus<FastNoise2GradientRequests>;

    //! Settings shared by the FastNoise2 cellular gradient components.
    class FastNoise2CellularGradientRequests
        : public AZ::ComponentBus
    {
    public:
        static const AZ::EBusHandlerPolicy HandlerPolicy = AZ::EBusHandlerPolicy::Single;

        virtual FastNoise2DistanceFunction GetDistanceFunction() const = 0;
        virtual void SetDistanceFunction(FastNoise2DistanceFunction distanceFunction) = 0;

        virtual float GetMinkowskiP() const = 0;
        virtual void SetMinkowskiP(float minkowskiP) = 0;

        virtual float GetGridJitter() const = 0;
        virtual void SetGridJitter(float gridJitter) = 0;

        virtual float GetSizeJitter() const = 0;
        virtual void SetSizeJitter(float sizeJitter) = 0;
    };

    using FastNoise2CellularGradientRequestBus = AZ::EBus<FastNoise2CellularGradientRequests>;
} // namespace FastNoiseGem
