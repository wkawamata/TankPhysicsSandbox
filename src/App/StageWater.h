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
            const Physics::TankShapeSettings& hull, std::string& error, bool timing, bool adaptive, bool outletFeedback);
        void UpdateActivity(RtPbrSurvey::SceneRenderer& renderer, const Physics::Vec3& position);
        void Stop(RtPbrSurvey::SceneRenderer& renderer);
        bool Step(Physics::PhysicsWorld& world, std::uint32_t body, float seconds);
        void SetPressureDebug(RtPbrSurvey::SceneRenderer& renderer, bool enabled, int layer);
        int PressureLayerCount() const noexcept;
        struct PressureReaction
        {
            DirectX::XMFLOAT3 origin;
            DirectX::XMFLOAT3 rawForce, appliedForce;
            DirectX::XMFLOAT3 rawTorque, appliedTorque;
            float appliedScale;
            float maxAbsContactPressure;
            float contactFaceSamples;
            std::optional<std::array<unsigned, 3>> peakCell;
            unsigned peakSubstep;
            unsigned peakNeighborKinds;
            unsigned peakConnectivity;
            float peakSignedPressure;
            float peakDiagonal;
            float peakDivergenceBefore, peakDivergenceAfter;
        };
        std::optional<PressureReaction> LastPressureReaction() const noexcept;
        void SetPressureReactionDebug(RtPbrSurvey::SceneRenderer& renderer, bool enabled);
        void SetBoundaryVelocityDebug(RtPbrSurvey::SceneRenderer& renderer, bool enabled);
        enum class BedView { Off, Elevation, Depth };
        void SetBedDebug(RtPbrSurvey::SceneRenderer& renderer, BedView view, bool bounds);
        bool Active() const noexcept { return m_fluid != nullptr; }
        bool Report(FILE* log);
        void SetInlet(RtFluid::PicInletTarget target) { if (m_fluid) m_fluid->SetInlet(target); }
        FluidTickTiming LastTiming() const noexcept { return m_fluid && !m_suspended ? m_fluid->LastTiming() : FluidTickTiming{}; }
        const char* LastPhase() const noexcept { return m_lastPhase; }
        bool Failed() const noexcept { return m_failed; }
        bool HasWetContact() const noexcept { return m_wetTicks != 0; }
        std::optional<RtFluid::PicOutletSample> LastOutlet() const noexcept
        {
            return m_fluid && !m_suspended ? m_fluid->LastOutlet() : std::nullopt;
        }

    private:
        std::unique_ptr<FluidCoupling> m_fluid;
        std::vector<float> m_bedHeights;
        std::vector<RtPbrSurvey::DebugLineHandle> m_bedLines;
        BedView m_bedView = BedView::Off;
        bool m_showBounds = false;
        std::vector<RtPbrSurvey::DebugLineHandle> m_boundaryVelocityLines;
        std::array<RtPbrSurvey::DebugLineHandle, 6> m_pressureReactionLines{};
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
        std::array<float, 2> m_wetMin{};
        std::array<float, 2> m_wetMax{};
        float m_hullReach = 0;
        unsigned m_outsideTicks = 0;
        unsigned m_inactiveTicks = 0;
        unsigned m_wakeCount = 0;
        unsigned m_suspendCount = 0;
        bool m_adaptive = false;
        bool m_suspended = false;
        bool m_changed = false;
        RtFluid::PicDebugRegion m_pressureRegion;
        bool m_failed = false;
    };
}
