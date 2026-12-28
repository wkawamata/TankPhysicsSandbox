#include "App/WaterTestMode.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <algorithm>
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
        constexpr RtFluid::PicFloorRamp Ramp{0.26f, 1.35f, 0.035f};
        constexpr float RampStart = static_cast<float>(GridOrigin[0]);
        constexpr float RampEnd = RampStart + Ramp.length;
        constexpr float RampSlope = Ramp.height / Ramp.length;
        constexpr float FloorBottom = -0.06f;
        constexpr float HalfTankWidth = 1.0f;
        constexpr float StartSpeed = 0.8f;
        constexpr std::array HullExtent{0.37f, 0.14f, 0.20f};

        float FloorHeight(float localX)
        {
            return Ramp.base + Ramp.height * std::clamp(1.0f - localX / Ramp.length, 0.0f, 1.0f);
        }

        const std::array<XMFLOAT3, 8> RampVertices{{
            {RampStart, FloorBottom, -HalfTankWidth}, {RampStart, FloorBottom, HalfTankWidth},
            {RampStart, Ramp.base + Ramp.height, -HalfTankWidth}, {RampStart, Ramp.base + Ramp.height, HalfTankWidth},
            {RampEnd, FloorBottom, -HalfTankWidth}, {RampEnd, FloorBottom, HalfTankWidth},
            {RampEnd, Ramp.base, -HalfTankWidth}, {RampEnd, Ramp.base, HalfTankWidth},
        }};

        Engine::SceneMesh CreateRampMesh()
        {
            Engine::SceneMesh mesh;
            const auto face = [&](const XMFLOAT3& normal, unsigned a, unsigned b, unsigned c, unsigned d)
            {
                const auto first = static_cast<unsigned>(mesh.vertices.size());
                for (unsigned vertex : {a, b, c, d})
                {
                    Engine::SceneVertex value{RampVertices[vertex], {}, normal};
                    value.materialId = kGltfVertexMaterialFromInstance;
                    mesh.vertices.push_back(value);
                }
                for (unsigned offset : {0u, 2u, 1u, 0u, 3u, 2u})
                    mesh.indices.push_back(first + offset);
            };
            const float n = 1.0f / std::sqrt(1.0f + RampSlope * RampSlope);
            face({RampSlope * n, n, 0}, 2, 6, 7, 3);
            face({-1, 0, 0}, 1, 0, 2, 3);
            face({1, 0, 0}, 4, 5, 7, 6);
            face({0, 0, -1}, 0, 4, 6, 2);
            face({0, 0, 1}, 5, 1, 3, 7);
            face({0, -1, 0}, 1, 5, 4, 0);
            return mesh;
        }

        std::vector<RtFluid::PicParticleState> SeedPool(float depth)
        {
            std::vector<RtFluid::PicParticleState> seed;
            for (int x = 24; x < 63; ++x)
            {
                const float worldX = (x + 0.5f) * 0.05f;
                const float floor = FloorHeight(worldX);
                const float columnHeight = Ramp.base + depth - floor;
                const int layers = static_cast<int>(std::ceil(columnHeight / 0.05f));
                for (int y = 0; y < layers; ++y)
                    for (int z = 1; z < 39; ++z)
                        seed.push_back({{worldX, floor + columnHeight * (y + 0.5f) / layers,
                                         (z + 0.5f) * 0.05f}, 0, {}, 0});
            }
            return seed;
        }
    }

    bool WaterTestMode::Enter(RtPbrSurvey::SceneRenderer& renderer, GraphicsDevice& graphics, int depth)
    {
        m_graphics = &graphics;
        m_history.Clear();
        m_scene.Clear();
        m_scene.SetMesh(CreateRampMesh());
        const unsigned floor = m_scene.AddSolidColorMaterial(115, 120, 128, 255);
        const unsigned rim = m_scene.AddSolidColorMaterial(80, 103, 125, 255);
        const unsigned ramp = m_scene.AddSolidColorMaterial(157, 148, 128, 255);
        const unsigned tracks = m_scene.AddSolidColorMaterial(38, 44, 49, 255);
        const unsigned hull = m_scene.AddSolidColorMaterial(168, 164, 104, 255);
        m_scene.AddInstance(0, XMMatrixIdentity(), ramp);
        const auto cubeMesh = m_scene.AddCube(1.0f);
        const auto cube = [&](float sx, float sy, float sz, float x, float y, float z, unsigned material)
        {
            m_scene.AddInstance(cubeMesh, XMMatrixScaling(sx, sy, sz) * XMMatrixTranslation(x, y, z), material);
        };
        cube(3.4f, 0.12f, 2.2f, 0, Ramp.base - 0.06f, 0, floor);
        cube(3.25f, 0.06f, 0.035f, 0, 0.03f, 1.015f, rim);
        cube(3.25f, 0.06f, 0.035f, 0, 0.03f, -1.015f, rim);
        cube(0.035f, 0.06f, 2.03f, 1.6f, 0.03f, 0, rim);
        cube(0.035f, 0.06f, 2.03f, -1.6f, 0.03f, 0, rim);
        m_vehicleFirst = Scene().instances.size();
        cube(0.70f, 0.17f, 0.30f, 0, 0, 0, hull);
        cube(0.74f, 0.13f, 0.08f, 0, 0, 0, tracks);
        cube(0.74f, 0.13f, 0.08f, 0, 0, 0, tracks);
        cube(0.29f, 0.09f, 0.22f, 0, 0, 0, hull);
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
        const float tilt = -std::atan(RampSlope);
        const float startY = FloorHeight(StartX - RampStart) + HullExtent[1] / std::cos(tilt) + 0.015f;
        JPH::BodyCreationSettings bodySettings(shape, JPH::RVec3(StartX, startY, 0),
            JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), tilt), JPH::EMotionType::Dynamic, 1);
        bodySettings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY |
            JPH::EAllowedDOFs::RotationZ;
        bodySettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        bodySettings.mMassPropertiesOverride.mMass = 130.0f;
        bodySettings.mLinearVelocity = JPH::Vec3(StartSpeed, StartSpeed * -RampSlope, 0);
        bodySettings.mLinearDamping = 0;
        const auto body = bodies.CreateAndAddBody(bodySettings, JPH::EActivation::Activate);
        const JPH::RefConst<JPH::Shape> floorShape = new JPH::BoxShape(JPH::Vec3(1.65f, 0.05f, 1.05f));
        JPH::BodyCreationSettings floor(floorShape, JPH::RVec3(0, Ramp.base - 0.05f, 0), JPH::Quat::sIdentity(),
            JPH::EMotionType::Static, 0);
        floor.mFriction = 0;
        const auto floorId = bodies.CreateAndAddBody(floor, JPH::EActivation::DontActivate);
        JPH::Array<JPH::Vec3> rampPoints;
        for (const auto& point : RampVertices)
            rampPoints.emplace_back(point.x, point.y, point.z);
        auto rampShape = JPH::ConvexHullShapeSettings(rampPoints).Create();
        if (rampShape.HasError())
        {
            m_status = "Could not create the ramp shape.";
            return false;
        }
        JPH::BodyCreationSettings rampBody(rampShape.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(),
            JPH::EMotionType::Static, 0);
        rampBody.mFriction = 0;
        const auto rampId = bodies.CreateAndAddBody(rampBody, JPH::EActivation::DontActivate);
        if (body.IsInvalid() || floorId.IsInvalid() || rampId.IsInvalid())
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
            settings.floorRamp = Ramp;
            settings.obstacle = {RtFluid::PicObstacleType::Box, {StartX - RampStart, startY, 1.0f}, HullExtent};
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
        const auto& bodies = m_world->GetBodyInterface();
        const auto position = bodies.GetPosition(m_body);
        const auto rotation = bodies.GetRotation(m_body);
        const auto pose = XMMatrixRotationQuaternion(XMVectorSet(
            rotation.GetX(), rotation.GetY(), rotation.GetZ(), rotation.GetW())) *
            XMMatrixTranslation(float(position.GetX()), float(position.GetY()), float(position.GetZ()));
        auto& scene = Scene();
        const auto move = [&](size_t part, float sx, float sy, float sz, float y, float z)
        {
            auto& instance = scene.instances[m_vehicleFirst + part];
            instance.prevWorld = instance.world;
            XMStoreFloat4x4(&instance.world, XMMatrixTranspose(
                XMMatrixScaling(sx, sy, sz) * XMMatrixTranslation(0, y, z) * pose));
        };
        move(0, 0.70f, 0.17f, 0.30f, 0, 0);
        move(1, 0.74f, 0.13f, 0.08f, -0.07f, -0.16f);
        move(2, 0.74f, 0.13f, 0.08f, -0.07f, 0.16f);
        move(3, 0.29f, 0.09f, 0.22f, 0.12f, 0);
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
        const auto position = bodies.GetPosition(m_body);
        ImGui::Text("X %.3f m   Y %.3f m", float(position.GetX()), float(position.GetY()));
        ImGui::Text("Speed %.3f m/s", bodies.GetLinearVelocity(m_body).GetX());
        if (!m_status.empty())
            ImGui::TextUnformatted(m_status.c_str());
        ImGui::End();
    }
}
