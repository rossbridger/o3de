/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>

#include <AzCore/Component/Entity.h>
#include <AzFramework/Components/TransformComponent.h>
#include <FastNoise2GradientComponent.h>
#include <FastNoiseTest.h>
#include <GradientSignalTestHelpers.h>
#include <GradientSignal/Components/GradientTransformComponent.h>
#include <GradientSignal/Ebuses/GradientRequestBus.h>
#include <LmbrCentral/Shape/BoxShapeComponentBus.h>

namespace UnitTest
{
    template<typename TComponent, typename TConfig>
    struct FastNoise2ComponentTypes
    {
        using Component = TComponent;
        using Config = TConfig;
    };

    using FastNoise2ComponentTypeList = ::testing::Types<
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2PerlinGradientComponent, FastNoiseGem::FastNoise2PerlinGradientConfig>,
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2SimplexGradientComponent, FastNoiseGem::FastNoise2SimplexGradientConfig>,
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2SuperSimplexGradientComponent, FastNoiseGem::FastNoise2SuperSimplexGradientConfig>,
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2ValueGradientComponent, FastNoiseGem::FastNoise2ValueGradientConfig>,
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2CellularValueGradientComponent, FastNoiseGem::FastNoise2CellularValueGradientConfig>,
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2CellularDistanceGradientComponent, FastNoiseGem::FastNoise2CellularDistanceGradientConfig>>;

    template<typename T>
    class FastNoise2Test : public ::testing::Test
    {
    protected:
        using Component = typename T::Component;
        using Config = typename T::Config;

        static constexpr float ShapeHalfBounds = 128.0f;

        AZStd::unique_ptr<AZ::Entity> CreateNoiseEntity(const Config& config)
        {
            auto entity = AZStd::make_unique<AZ::Entity>("noise_entity");
            entity->CreateComponent<AzFramework::TransformComponent>();
            entity->CreateComponent<GradientSignal::GradientTransformComponent>();

            LmbrCentral::BoxShapeConfig boxConfig(AZ::Vector3(ShapeHalfBounds * 2.0f));
            AZ::Component* boxComponent = entity->CreateComponent(LmbrCentral::BoxShapeComponentTypeId);
            boxComponent->SetConfiguration(boxConfig);

            entity->CreateComponent<Component>(config);
            entity->Init();
            entity->Activate();
            return entity;
        }

        static Config CreateTestConfig()
        {
            Config config;
            config.m_frequency = 0.05f;
            return config;
        }
    };

    TYPED_TEST_CASE(FastNoise2Test, FastNoise2ComponentTypeList);

    TYPED_TEST(FastNoise2Test, ComponentCreatesSuccessfully)
    {
        using Component = typename TestFixture::Component;

        AZ::Entity entity("noise_entity");
        Component* createdComponent = entity.CreateComponent<Component>();
        EXPECT_NE(createdComponent, nullptr);
        EXPECT_EQ(entity.FindComponent<Component>(), createdComponent);
    }

    TYPED_TEST(FastNoise2Test, ComponentMatchesConfiguration)
    {
        using Component = typename TestFixture::Component;
        using Config = typename TestFixture::Config;

        Config config;
        config.m_seed = 1234;
        config.m_frequency = 0.25f;
        config.m_fractalType = FastNoiseGem::FastNoise2FractalType::Ridged;
        config.m_octaves = 5;

        Component component(config);
        Config componentConfig;
        EXPECT_TRUE(component.WriteOutConfig(&componentConfig));
        EXPECT_EQ(config, componentConfig);

        Config readConfig;
        readConfig.m_seed = 42;
        Component readComponent;
        EXPECT_TRUE(readComponent.ReadInConfig(&readConfig));
        EXPECT_TRUE(readComponent.WriteOutConfig(&componentConfig));
        EXPECT_EQ(readConfig, componentConfig);
    }

    TYPED_TEST(FastNoise2Test, ValuesAreInRangeAndVary)
    {
        for (auto fractalType : { FastNoiseGem::FastNoise2FractalType::None, FastNoiseGem::FastNoise2FractalType::FBm,
                                  FastNoiseGem::FastNoise2FractalType::Ridged })
        {
            auto config = TestFixture::CreateTestConfig();
            config.m_fractalType = fractalType;
            auto entity = this->CreateNoiseEntity(config);

            float minValue = 1.0f;
            float maxValue = 0.0f;
            GradientSignal::GradientSampleParams params;
            for (float y = -TestFixture::ShapeHalfBounds; y < TestFixture::ShapeHalfBounds; y += 7.0f)
            {
                for (float x = -TestFixture::ShapeHalfBounds; x < TestFixture::ShapeHalfBounds; x += 7.0f)
                {
                    params.m_position = AZ::Vector3(x, y, 0.0f);
                    float value = -1.0f;
                    GradientSignal::GradientRequestBus::EventResult(value, entity->GetId(), &GradientSignal::GradientRequestBus::Events::GetValue, params);
                    EXPECT_GE(value, 0.0f);
                    EXPECT_LE(value, 1.0f);
                    minValue = AZStd::min(minValue, value);
                    maxValue = AZStd::max(maxValue, value);
                }
            }
            EXPECT_LT(minValue, maxValue);

            entity->Deactivate();
        }
    }

    TYPED_TEST(FastNoise2Test, VerifyGetValueAndGetValuesMatch)
    {
        auto config = TestFixture::CreateTestConfig();
        config.m_fractalType = FastNoiseGem::FastNoise2FractalType::FBm;
        auto entity = this->CreateNoiseEntity(config);

        UnitTest::GradientSignalTestHelpers::CompareGetValueAndGetValues(entity->GetId(), -TestFixture::ShapeHalfBounds, TestFixture::ShapeHalfBounds);

        entity->Deactivate();
    }

    TYPED_TEST(FastNoise2Test, RequestBusChangesOutput)
    {
        auto entity = this->CreateNoiseEntity(TestFixture::CreateTestConfig());
        const AZ::EntityId entityId = entity->GetId();

        const AZStd::vector<AZ::Vector3> positions = { AZ::Vector3(1.5f, 2.5f, 0.0f), AZ::Vector3(13.0f, -7.0f, 0.0f),
                                                       AZ::Vector3(-40.0f, 21.0f, 0.0f), AZ::Vector3(77.0f, 64.0f, 0.0f) };
        auto sample = [&]()
        {
            AZStd::vector<float> values(positions.size(), -1.0f);
            GradientSignal::GradientRequestBus::Event(entityId, &GradientSignal::GradientRequestBus::Events::GetValues, positions, values);
            return values;
        };

        const auto originalValues = sample();

        FastNoiseGem::FastNoise2GradientRequestBus::Event(entityId, &FastNoiseGem::FastNoise2GradientRequestBus::Events::SetRandomSeed, 9876);
        int seed = 0;
        FastNoiseGem::FastNoise2GradientRequestBus::EventResult(seed, entityId, &FastNoiseGem::FastNoise2GradientRequestBus::Events::GetRandomSeed);
        EXPECT_EQ(seed, 9876);
        EXPECT_NE(originalValues, sample());

        FastNoiseGem::FastNoise2GradientRequestBus::Event(entityId, &FastNoiseGem::FastNoise2GradientRequestBus::Events::SetOctaves, 0);
        int octaves = 0;
        FastNoiseGem::FastNoise2GradientRequestBus::EventResult(octaves, entityId, &FastNoiseGem::FastNoise2GradientRequestBus::Events::GetOctaves);
        EXPECT_EQ(octaves, 1);

        entity->Deactivate();
    }

    template<typename T>
    class FastNoise2CellularTest : public FastNoise2Test<T>
    {
    };

    using FastNoise2CellularComponentTypeList = ::testing::Types<
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2CellularValueGradientComponent, FastNoiseGem::FastNoise2CellularValueGradientConfig>,
        FastNoise2ComponentTypes<FastNoiseGem::FastNoise2CellularDistanceGradientComponent, FastNoiseGem::FastNoise2CellularDistanceGradientConfig>>;

    TYPED_TEST_CASE(FastNoise2CellularTest, FastNoise2CellularComponentTypeList);

    TYPED_TEST(FastNoise2CellularTest, CellularRequestBusWorks)
    {
        auto entity = this->CreateNoiseEntity(TestFixture::CreateTestConfig());
        const AZ::EntityId entityId = entity->GetId();

        using Bus = FastNoiseGem::FastNoise2CellularGradientRequestBus;
        Bus::Event(entityId, &Bus::Events::SetDistanceFunction, FastNoiseGem::FastNoise2DistanceFunction::Manhattan);
        Bus::Event(entityId, &Bus::Events::SetGridJitter, 0.5f);

        auto distanceFunction = FastNoiseGem::FastNoise2DistanceFunction::Euclidean;
        float gridJitter = 0.0f;
        Bus::EventResult(distanceFunction, entityId, &Bus::Events::GetDistanceFunction);
        Bus::EventResult(gridJitter, entityId, &Bus::Events::GetGridJitter);
        EXPECT_EQ(distanceFunction, FastNoiseGem::FastNoise2DistanceFunction::Manhattan);
        EXPECT_FLOAT_EQ(gridJitter, 0.5f);

        UnitTest::GradientSignalTestHelpers::CompareGetValueAndGetValues(entityId, -TestFixture::ShapeHalfBounds, TestFixture::ShapeHalfBounds);

        entity->Deactivate();
    }
} // namespace UnitTest
