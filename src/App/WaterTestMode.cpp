#include "App/WaterTestMode.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <GltfLoader.h>
#include <imgui.h>
#include <cmath>
#include <cfloat>
#include <utility>

using namespace DirectX;

namespace Tank::App
{
    namespace
    {
        constexpr std::array DepthLabels{"Dry (0.00 m)", "Shallow (0.08 m)", "Medium (0.18 m)", "Deep (0.32 m)"};
        constexpr std::array DepthMeters{0.0f, 0.08f, 0.18f, 0.32f};
        constexpr std::array<double, 3> GridOrigin{-1.6, 0.0, -1.0};
        constexpr float StartX = -1.05f;
        constexpr float StartY = 0.22f;
        constexpr float StartSpeed = 0.8f;
        constexpr std::array HullExtent{0.37f, 0.14f, 0.20f};

        std::vector<RtFluid::PicParticleState> SeedPool(float depth)
        {
            std::vector<RtFluid::PicParticleState> seed;
            const int layers = static_cast<int>(std::ceil(depth / 0.05f));
            for (int y = 0; y < layers; ++y)
                for (int z = 1; z < 39; ++z)
                    for (int x = 24; x < 63; ++x)
                        seed.push_back({{(x + 0.5f) * 0.05f, depth * (y + 0.5f) / layers,
                                         (z + 0.5f) * 0.05f}, 0, {}, 0});
            return seed;
        }
    }

    bool WaterTestMode::Enter(RtPbrSurvey::SceneRenderer& renderer, GraphicsDevice& graphics, int depth)
    {
        m_graphics = &graphics;
        m_history.Clear();
        m_scene.Clear();
        const unsigned floor = m_scene.AddSolidColorMaterial(115, 120, 128, 255);
        const unsigned rim = m_scene.AddSolidColorMaterial(80, 103, 125, 255);
        const unsigned tracks = m_scene.AddSolidColorMaterial(38, 44, 49, 255);
        const unsigned hull = m_scene.AddSolidColorMaterial(168, 164, 104, 255);
        const auto cube = [&](float sx, float sy, float sz, float x, float y, float z, unsigned material)
        {
            m_scene.AppendCube(1.0f, kGltfVertexMaterialFromInstance);
            m_scene.AddInstance(XMMatrixScaling(sx, sy, sz) * XMMatrixTranslation(x, y, z), material);
        };
        cube(3.4f, 0.12f, 2.2f, 0, -0.06f, 0, floor);
        cube(3.25f, 0.06f, 0.035f, 0, 0.03f, 1.015f, rim);
        cube(3.25f, 0.06f, 0.035f, 0, 0.03f, -1.015f, rim);
        cube(0.035f, 0.06f, 2.03f, 1.6f, 0.03f, 0, rim);
        cube(0.035f, 0.06f, 2.03f, -1.6f, 0.03f, 0, rim);
        cube(0.70f, 0.17f, 0.30f, StartX, StartY, 0, hull);
        cube(0.74f, 0.13f, 0.08f, StartX, StartY - 0.07f, -0.16f, tracks);
        cube(0.74f, 0.13f, 0.08f, StartX, StartY - 0.07f, 0.16f, tracks);
        cube(0.29f, 0.09f, 0.22f, StartX, StartY + 0.12f, 0, hull);
        Engine::CameraState camera;
        camera.pos = {-2.5f, 2.1f, -3.1f};
        camera.gazePoint = {0, 0.14f, 0};
        camera.fov = 49.0f;
        camera.nearZ = 0.05f;
        camera.farZ = 100.0f;
        m_scene.SetCamera(camera);
        if (!Reset(renderer, depth))
            return false;
        m_previousPath = renderer.GetRenderingPath();
        renderer.SetRenderingPath(RtPbrSurveyEngine::RenderingPath::Deferred);
        renderer.ReloadSceneResources(Scene());
        renderer.SetDisplayInstanceCount(static_cast<int>(Scene().instances.size()));
        return true;
    }

    bool WaterTestMode::Reset(RtPbrSurvey::SceneRenderer& renderer, int depth)
    {
        auto world = std::make_unique<Physics::PhysicsWorld>();
        world->Initialize();
        auto& bodies = world->GetBodyInterface();
        const JPH::RefConst<JPH::Shape> shape = new JPH::BoxShape(JPH::Vec3(HullExtent[0], HullExtent[1], HullExtent[2]));
        JPH::BodyCreationSettings bodySettings(shape, JPH::RVec3(StartX, StartY, 0), JPH::Quat::sIdentity(),
            JPH::EMotionType::Dynamic, 1);
        bodySettings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY;
        bodySettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        bodySettings.mMassPropertiesOverride.mMass = 130.0f;
        bodySettings.mLinearVelocity = JPH::Vec3(StartSpeed, 0, 0);
        bodySettings.mLinearDamping = 0;
        const auto body = bodies.CreateAndAddBody(bodySettings, JPH::EActivation::Activate);
        const JPH::RefConst<JPH::Shape> floorShape = new JPH::BoxShape(JPH::Vec3(1.65f, 0.05f, 1.05f));
        JPH::BodyCreationSettings floor(floorShape, JPH::RVec3(0, -0.015f, 0), JPH::Quat::sIdentity(),
            JPH::EMotionType::Static, 0);
        floor.mFriction = 0;
        const auto floorId = bodies.CreateAndAddBody(floor, JPH::EActivation::DontActivate);
        if (body.IsInvalid() || floorId.IsInvalid())
        {
            m_status = "Could not create the test bodies.";
            return false;
        }

        const auto seed = SeedPool(DepthMeters.at(static_cast<size_t>(depth)));
        std::unique_ptr<FluidCoupling> fluid;
        if (!seed.empty())
        {
            RtFluid::PicSimulationSettings settings;
            settings.cellSpacing = 0.10f;
            settings.timeStep = FluidCoupling::FixedStep;
            settings.transfer = RtFluid::PicTransfer::Flip;
            settings.flipRatio = 0.8f;
            settings.particleCount = static_cast<unsigned>(seed.size());
            settings.obstacle = {RtFluid::PicObstacleType::Box, {StartX + 1.6f, StartY, 1.0f}, HullExtent};
            fluid = std::make_unique<FluidCoupling>();
            if (FAILED(fluid->Initialize(*m_graphics->Device(), *m_graphics->CommandQueue(), settings, GridOrigin, seed)))
            {
                m_status = "Could not initialize GPU fluid.";
                return false;
            }
            fluid->SetPaused(false);
        }
        else if (m_fluid && FAILED(m_fluid->Synchronize()))
        {
            m_status = "Could not synchronize the GPU queue.";
            return false;
        }

        m_fluid = std::move(fluid);
        m_world = std::move(world);
        m_body = body;
        m_depth = depth;
        m_ticks = 0;
        m_paused = true;
        m_singleStep = false;
        m_status.clear();
        auto& engine = renderer.EngineForDebugTools();
        RtPbrSurveyEngine::ParticleGpuProducer producer;
        if (m_fluid)
            producer = [this](ID3D12GraphicsCommandList& commands, ID3D12Resource& particles,
                              ID3D12Resource& args, UINT capacity)
            {
                m_fluid->RecordParticles(commands, particles, args, capacity);
            };
        engine.SetParticleGpuProducer(std::move(producer));
        RtPbrSurvey::ParticleSystemSettings particles;
        particles.enabled = m_fluid != nullptr;
        particles.capacity = static_cast<unsigned>(seed.size());
        renderer.SetParticleSystem(particles);
        m_snapshotDirty = true;
        RtPbrSurveyEngine::FluidStepProducer snapshot;
        if (m_fluid)
            snapshot = [this](ID3D12GraphicsCommandList&) { return std::exchange(m_snapshotDirty, false); };
        engine.SetFluidGpuProducers(std::move(snapshot), {});
        Engine::WaterMeshSettings water;
        water.extent = {3.2f, 2.4f, 2.0f};
        water.offset = {1.6f, 0.0f, 1.0f};
        water.splatRadius = 0.055f;
        engine.SetWaterMeshSettings(water);
        engine.SetWaterSurfaceEnabled(particles.enabled);
        UpdatePose(renderer);
        return true;
    }

    void WaterTestMode::Exit(RtPbrSurvey::SceneRenderer& renderer)
    {
        auto& engine = renderer.EngineForDebugTools();
        engine.SetWaterSurfaceEnabled(false);
        renderer.SetRenderingPath(m_previousPath);
        engine.SetFluidGpuProducers({}, {});
        engine.SetParticleGpuProducer({});
        renderer.SetParticleSystem({});
        if (m_fluid)
            (void)m_fluid->Synchronize();
        m_fluid.reset();
        m_world.reset();
        m_history.Clear();
        m_scene.Clear();
    }

    bool WaterTestMode::Update(RtPbrSurvey::SceneRenderer& renderer)
    {
        if (m_paused && !m_singleStep)
            return false;
        m_singleStep = false;
        if (float(m_world->GetBodyInterface().GetPosition(m_body).GetX()) > 1.05f)
        {
            m_paused = true;
            m_status = "End of test lane. Reset to run again.";
            return false;
        }
        if (m_fluid)
        {
            if (FAILED(m_fluid->Tick(*m_world, m_body)))
            {
                m_paused = true;
                m_status = "Fluid step failed. Reset to run again.";
                return false;
            }
        }
        else
            m_world->Step(FluidCoupling::FixedStep);
        ++m_ticks;
        m_snapshotDirty = true;
        UpdatePose(renderer);
        return true;
    }

    void WaterTestMode::UpdatePose(RtPbrSurvey::SceneRenderer& renderer)
    {
        const auto position = m_world->GetBodyInterface().GetPosition(m_body);
        auto& scene = Scene();
        for (size_t index = 5; index < scene.instances.size(); ++index)
        {
            auto& instance = scene.instances[index];
            instance.prevWorld = instance.world;
            const bool track = index == 6 || index == 7;
            instance.world._14 = float(position.GetX());
            instance.world._24 = float(position.GetY()) + (track ? -0.07f : (index == 8 ? 0.12f : 0.0f));
        }
        renderer.SetScene(scene);
    }

    void WaterTestMode::DrawUi(RtPbrSurvey::SceneRenderer& renderer)
    {
        ImGui::SetNextWindowSizeConstraints(ImVec2(300.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
        ImGui::Begin("Water Tank Test");
        if (ImGui::Button(m_paused ? "Play" : "Pause"))
            m_paused = !m_paused;
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_paused);
        if (ImGui::Button("Step 1/60 s"))
            m_singleStep = true;
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Reset"))
            Reset(renderer, m_depth);
        const int previous = m_depth;
        int selected = previous;
        if (ImGui::Combo("Water depth", &selected, DepthLabels.data(), static_cast<int>(DepthLabels.size())) &&
            Reset(renderer, selected))
        {
            m_history.RecordApplied(std::make_unique<LambdaUndoCommand>("Water depth",
                [this, &renderer, previous] { Reset(renderer, previous); },
                [this, &renderer, selected] { Reset(renderer, selected); }));
        }
        ImGui::BeginDisabled(!m_history.CanUndo());
        if (ImGui::Button("Undo depth"))
            m_history.Undo();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_history.CanRedo());
        if (ImGui::Button("Redo depth"))
            m_history.Redo();
        ImGui::EndDisabled();
        const auto& bodies = m_world->GetBodyInterface();
        ImGui::Text("Ticks %u   Time %.3f s", m_ticks, m_ticks * FluidCoupling::FixedStep);
        ImGui::Text("X %.3f m   Speed %.3f m/s", float(bodies.GetPosition(m_body).GetX()),
                    bodies.GetLinearVelocity(m_body).GetX());
        if (!m_status.empty())
            ImGui::TextUnformatted(m_status.c_str());
        ImGui::End();
    }
}
