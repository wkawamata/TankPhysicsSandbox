#pragma once

#include "App/FluidCoupling.h"
#include "App/UndoHistory.h"
#include "Physics/PhysicsWorld.h"
#include "Scene/SceneBuilder.h"
#include "Runtime/SceneRenderer.h"

namespace Tank::App
{
    class WaterTestMode
    {
    public:
        bool Enter(RtPbrSurvey::SceneRenderer& renderer, GraphicsDevice& graphics, int depth);
        void Exit(RtPbrSurvey::SceneRenderer& renderer);
        bool Update(RtPbrSurvey::SceneRenderer& renderer);
        void DrawUi(RtPbrSurvey::SceneRenderer& renderer);
        Engine::Scene& Scene() { return m_scene.GetScene(); }
        void Play() { m_paused = false; }
        const std::string& Status() const { return m_status; }

    private:
        bool Reset(RtPbrSurvey::SceneRenderer& renderer, int depth);
        void UpdatePose(RtPbrSurvey::SceneRenderer& renderer);
        Engine::SceneBuilder m_scene;
        std::unique_ptr<Physics::PhysicsWorld> m_world;
        std::unique_ptr<FluidCoupling> m_fluid;
        GraphicsDevice* m_graphics = nullptr;
        JPH::BodyID m_body;
        UndoHistory m_history;
        std::string m_status;
        size_t m_vehicleFirst = 0;
        unsigned m_ticks = 0;
        int m_depth = 2;
        RtPbrSurveyEngine::RenderingPath m_previousPath = RtPbrSurveyEngine::RenderingPath::Deferred;
        bool m_snapshotDirty = true;
        bool m_paused = true;
        bool m_singleStep = false;
    };
}
