#pragma once

#include "App/FluidCoupling.h"
#include "Map/GltfHitMesh.h"
#include "Physics/TankCollisionProfile.h"
#include "Runtime/SceneRenderer.h"

#include <cstdio>
#include <memory>

namespace Tank::App
{
    class StageWater
    {
    public:
        bool Start(GraphicsDevice& graphics, RtPbrSurvey::SceneRenderer& renderer,
            const Map::WaterArea& area, std::span<const Map::HitTriangleMesh> meshes,
            const Physics::TankShapeSettings& hull, std::string& error, bool timing);
        void Stop(RtPbrSurvey::SceneRenderer& renderer);
        bool Step(Physics::PhysicsWorld& world, std::uint32_t body, float seconds);
        bool Active() const noexcept { return m_fluid != nullptr; }
        bool Report(FILE* log);
        void SetInlet(RtFluid::PicInletTarget target) { if (m_fluid) m_fluid->SetInlet(target); }
        FluidTickTiming LastTiming() const noexcept { return m_fluid ? m_fluid->LastTiming() : FluidTickTiming{}; }
        const char* LastPhase() const noexcept { return m_lastPhase; }
        bool Failed() const noexcept { return m_failed; }

    private:
        std::unique_ptr<FluidCoupling> m_fluid;
        RtPbrSurveyEngine::RenderingPath m_previous = RtPbrSurveyEngine::RenderingPath::Deferred;
        std::array<double, 3> m_origin{};
        std::array<float, 3> m_extent{};
        Physics::TankShapeSettings m_hull;
        float m_initialLevel = 0;
        float m_peakForce = 0;
        unsigned m_fixedTicks = 0;
        unsigned m_bodyTicks = 0;
        unsigned m_wetTicks = 0;
        unsigned m_fixedAfterWet = 0;
        const char* m_lastPhase = "fixed";
        bool m_changed = false;
        bool m_failed = false;
    };
}
