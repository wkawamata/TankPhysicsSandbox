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
#include <numbers>

using namespace DirectX;

namespace Tank::App
{
    namespace
    {
        constexpr std::array DepthLabels{"Dry (0.00 m)", "Shallow (0.30 m)", "Medium (0.65 m)", "Deep (1.05 m)"};
        constexpr std::array DepthMeters{0.0f, 0.30f, 0.65f, 1.05f};
        constexpr std::array RunLabels{"Straight", "Turn", "Fast entry"};
        constexpr std::array<double, 3> GridOrigin{-8.0, 0.0, -6.0};
        constexpr std::array<unsigned, 3> Cells{64, 24, 48};
        constexpr float CellSpacing = 0.25f;
        constexpr float StartX = -5.3f;
        constexpr RtFluid::PicFloorRamp Ramp{1.2f, 6.0f, 2 * CellSpacing};
        constexpr unsigned CoupledSteps = 2;
        constexpr float CoupledDt = FluidCoupling::FixedStep / CoupledSteps;
        constexpr PressureStepLimits DrivePressureLimits{12.0f, 4.0f};
        constexpr float RampStart = static_cast<float>(GridOrigin[0]);
        constexpr float RampEnd = RampStart + Ramp.length;
        constexpr float RampSlope = Ramp.height / Ramp.length;
        constexpr float FloorBottom = -0.25f;
        constexpr float HalfTankWidth = 6.0f;
        constexpr std::array HullExtent{1.2f, 0.5f, 2.0f};
        constexpr float EndX = 5.0f;

        float EntrySpeed(WaterTestMode::Run run)
        {
            return run == WaterTestMode::Run::Fast ? 7.5f : 2.0f;
        }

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
            constexpr float spacing = CellSpacing * 0.5f;
            for (unsigned x = 52; x + 1 < Cells[0] * 2; ++x)
            {
                const float localX = (x + 0.5f) * spacing;
                const float floor = FloorHeight(localX);
                const float columnHeight = Ramp.base + depth - floor;
                const int layers = static_cast<int>(std::ceil(columnHeight / spacing));
                for (int y = 0; y < layers; ++y)
                    for (unsigned z = 1; z + 1 < Cells[2] * 2; ++z)
                        seed.push_back({{localX, floor + columnHeight * (y + 0.5f) / layers,
                                         (z + 0.5f) * spacing}, 0, {}, 0});
            }
            return seed;
        }
    }

    bool WaterTestMode::Enter(RtPbrSurvey::SceneRenderer& renderer, GraphicsDevice& graphics, int depth, Run run)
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
        cube(16.4f, 0.40f, 12.4f, 0, Ramp.base - 0.20f, 0, floor);
        cube(16.2f, 0.28f, 0.12f, 0, Ramp.base + 0.14f, 6.06f, rim);
        cube(16.2f, 0.28f, 0.12f, 0, Ramp.base + 0.14f, -6.06f, rim);
        cube(0.12f, 0.28f, 12.2f, 8.06f, Ramp.base + 0.14f, 0, rim);
        cube(0.12f, 0.28f, 12.2f, -8.06f, Ramp.base + 0.14f, 0, rim);
        m_vehicleFirst = Scene().instances.size();
        cube(2.4f, 1.0f, 4.0f, 0, 0, 0, hull);
        cube(0.32f, 0.58f, 4.30f, 0, 0, 0, tracks);
        cube(0.32f, 0.58f, 4.30f, 0, 0, 0, tracks);
        cube(1.45f, 0.46f, 1.72f, 0, 0, 0, hull);
        Engine::CameraState camera;
        camera.pos = {-13.0f, 11.0f, -16.0f};
        camera.gazePoint = {0, 0.68f, 0};
        camera.fov = 49.0f;
        camera.nearZ = 0.05f;
        camera.farZ = 100.0f;
        m_scene.SetCamera(camera);
        if (!Reset(renderer, depth, run))
            return false;
        m_previousPath = renderer.GetRenderingPath();
        renderer.SetRenderingPath(RtPbrSurveyEngine::RenderingPath::Deferred);
        renderer.ReloadSceneResources(Scene());
        renderer.SetDisplayInstanceCount(static_cast<int>(Scene().instances.size()));
        return true;
    }

    bool WaterTestMode::Reset(RtPbrSurvey::SceneRenderer& renderer, int depth, Run run)
    {
        auto world = std::make_unique<Physics::PhysicsWorld>();
        world->Initialize();
        auto& bodies = world->GetBodyInterface();
        const float tilt = -std::atan(RampSlope);
        const float startY = FloorHeight(StartX - RampStart) + 0.84f;
        const float heading = std::numbers::pi_v<float> * 0.5f;
        const auto rotation = JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), tilt) *
                              JPH::Quat::sRotation(JPH::Vec3::sAxisY(), heading);
        auto controller = std::make_unique<Physics::TankController>();
        Physics::TankSettings driving;
        driving.rollingInputEnabled = false;
        controller->Initialize(*world, driving, {{StartX, startY, 0}, heading});
        const float speed = EntrySpeed(run);
        controller->RestoreMotion({{StartX, startY, 0},
            {rotation.GetX(), rotation.GetY(), rotation.GetZ(), rotation.GetW()}}, {speed, -speed * RampSlope, 0});
        const JPH::BodyID body(controller->BodyId());
        const JPH::RefConst<JPH::Shape> floorShape = new JPH::BoxShape(JPH::Vec3(8.1f, 0.20f, 6.1f));
        JPH::BodyCreationSettings floor(floorShape, JPH::RVec3(0, Ramp.base - 0.20f, 0), JPH::Quat::sIdentity(),
            JPH::EMotionType::Static, 0);
        floor.mFriction = 0.75f;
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
        rampBody.mFriction = 0.75f;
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
            settings.cells = Cells;
            settings.minimumSubsteps = 3;
            settings.cellSpacing = CellSpacing;
            settings.timeStep = CoupledDt;
            settings.transfer = RtFluid::PicTransfer::Flip;
            settings.flipRatio = 0.8f;
            settings.particleCount = static_cast<unsigned>(seed.size());
            settings.floorRamp = Ramp;
            settings.obstacle = {RtFluid::PicObstacleType::Box, {StartX - RampStart, startY, HalfTankWidth}, HullExtent};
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
        m_controller.reset();
        m_world = std::move(world);
        m_controller = std::move(controller);
        m_body = body;
        m_depth = depth;
        m_run = run;
        m_peakForce = 0;
        m_peakRawForce = 0;
        m_limitedSteps = 0;
        m_firstContactSpeed = 0;
        m_firstContactTick = 0;
        m_stepFailed = false;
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
        water.extent = {Cells[0] * CellSpacing, Cells[1] * CellSpacing, Cells[2] * CellSpacing};
        water.offset = {-float(GridOrigin[0]), 0.0f, -float(GridOrigin[2])};
        water.splatRadius = 0.15f;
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
        m_controller.reset();
        m_world.reset();
        m_history.Clear();
        m_scene.Clear();
    }

    bool WaterTestMode::Update(RtPbrSurvey::SceneRenderer& renderer)
    {
        if (m_paused && !m_singleStep)
            return false;
        m_singleStep = false;
        const auto position = m_world->GetBodyInterface().GetPosition(m_body);
        if (float(position.GetX()) > EndX || std::abs(float(position.GetZ())) > 2.8f)
        {
            m_paused = true;
            m_status = "End of test lane. Reset to run again.";
            return false;
        }
        Physics::TankInput input;
        input.throttle = 0.75f;
        if (m_run == Run::Turn && m_ticks >= 12)
            input.leftTrack = 0.35f;
        m_controller->SetInput(input);
        m_controller->PreStep();
        const float speedBeforeStep = m_world->GetBodyInterface().GetLinearVelocity(m_body).Length();
        JPH::Vec3 tickImpulse = JPH::Vec3::sZero();
        JPH::Vec3 rawTickImpulse = JPH::Vec3::sZero();
        for (unsigned step = 0; step < CoupledSteps; ++step)
        {
            if (m_fluid)
            {
                if (m_fluid->Tick(*m_world, m_body, false, DrivePressureLimits) != S_OK)
                {
                    m_paused = true;
                    m_stepFailed = true;
                    m_status = "Fluid step failed. Reset to run again.";
                    return false;
                }
                const auto& j = m_fluid->LastPressure().linear;
                tickImpulse += JPH::Vec3(j[0], j[1], j[2]);
                const auto& raw = m_fluid->LastRawPressure().linear;
                rawTickImpulse += JPH::Vec3(raw[0], raw[1], raw[2]);
                m_limitedSteps += m_fluid->LastPressureScale() < 1.0f;
            }
            else
                m_world->Step(CoupledDt);
        }
        m_controller->PostStep(FluidCoupling::FixedStep);
        if (m_fluid)
        {
            const float force = tickImpulse.Length() / FluidCoupling::FixedStep;
            m_peakForce = (std::max)(m_peakForce, force);
            m_peakRawForce = (std::max)(m_peakRawForce, rawTickImpulse.Length() / FluidCoupling::FixedStep);
            // Ignore small pressure changes when the first wet grid cells reach the hull.
            if (m_firstContactTick == 0 && force >= 50.0f)
            {
                m_firstContactTick = m_ticks + 1;
                m_firstContactSpeed = speedBeforeStep;
            }
        }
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
        const auto move = [&](size_t part, float sx, float sy, float sz, float x, float y)
        {
            auto& instance = scene.instances[m_vehicleFirst + part];
            instance.prevWorld = instance.world;
            XMStoreFloat4x4(&instance.world, XMMatrixTranspose(
                XMMatrixScaling(sx, sy, sz) * XMMatrixTranslation(x, y, 0) * pose));
        };
        move(0, 2.4f, 1.0f, 4.0f, 0, 0);
        move(1, 0.32f, 0.58f, 4.30f, -1.2f, -0.42f);
        move(2, 0.32f, 0.58f, 4.30f, 1.2f, -0.42f);
        move(3, 1.45f, 0.46f, 1.72f, 0, 0.71f);
        renderer.SetScene(scene);
    }

    bool WaterTestMode::WriteValidation(FILE* log)
    {
        if (!log || !m_world)
            return false;
        FluidWaterStats water;
        if (m_fluid && FAILED(m_fluid->ReadWaterStats(water)))
            return false;
        const auto& bodies = m_world->GetBodyInterface();
        const auto position = bodies.GetPosition(m_body);
        const auto velocity = bodies.GetLinearVelocity(m_body);
        const auto forward = bodies.GetRotation(m_body) * JPH::Vec3::sAxisZ();
        const float yaw = std::atan2(forward.GetZ(), forward.GetX()) * 180.0f / std::numbers::pi_v<float>;
        const float pitch = std::atan2(forward.GetY(), std::hypot(forward.GetX(), forward.GetZ())) *
            180.0f / std::numbers::pi_v<float>;
        const bool pass = !m_stepFailed && m_ticks > 0 && water.retained == water.particles;
        std::fprintf(log, "[WATER] %s depth=%.2f run=%d ticks=%u X=%.3f Y=%.3f Z=%.3f speed=%.3f "
            "yaw=%.2f pitch=%.2f angular=%.3f peakForce=%.1f rawPeak=%.1f limited=%u firstWetTick=%u firstWetSpeed=%.3f particles=%u/%u maxY=%.3f\n",
            pass ? "PASS" : "FAIL", DepthMeters[m_depth], static_cast<int>(m_run), m_ticks,
            double(position.GetX()), double(position.GetY()), double(position.GetZ()), velocity.Length(),
            yaw, pitch, bodies.GetAngularVelocity(m_body).Length(), m_peakForce, m_peakRawForce, m_limitedSteps,
            m_firstContactTick, m_firstContactSpeed,
            water.retained, water.particles, water.highestY);
        std::fflush(log);
        return pass;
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
            Reset(renderer, m_depth, m_run);
        const int previousDepth = m_depth;
        const Run previousRun = m_run;
        int depth = previousDepth;
        int run = static_cast<int>(previousRun);
        const bool changedDepth = ImGui::Combo("Water depth", &depth, DepthLabels.data(), static_cast<int>(DepthLabels.size()));
        const bool changedRun = ImGui::Combo("Drive test", &run, RunLabels.data(), static_cast<int>(RunLabels.size()));
        const auto selectedRun = static_cast<Run>(run);
        if ((changedDepth || changedRun) && Reset(renderer, depth, selectedRun))
        {
            m_history.RecordApplied(std::make_unique<LambdaUndoCommand>(changedDepth ? "Water depth" : "Drive test",
                [this, &renderer, previousDepth, previousRun] { Reset(renderer, previousDepth, previousRun); },
                [this, &renderer, depth, selectedRun] { Reset(renderer, depth, selectedRun); }));
        }
        ImGui::BeginDisabled(!m_history.CanUndo());
        if (ImGui::Button("Undo setting"))
            m_history.Undo();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_history.CanRedo());
        if (ImGui::Button("Redo setting"))
            m_history.Redo();
        ImGui::EndDisabled();
        const auto& bodies = m_world->GetBodyInterface();
        ImGui::Text("Ticks %u   Time %.3f s", m_ticks, m_ticks * FluidCoupling::FixedStep);
        const auto position = bodies.GetPosition(m_body);
        ImGui::Text("X %.3f m   Y %.3f m", float(position.GetX()), float(position.GetY()));
        ImGui::Text("Speed %.3f m/s", bodies.GetLinearVelocity(m_body).Length());
        ImGui::Text("Peak applied water force %.0f N", m_peakForce);
        if (m_limitedSteps)
            ImGui::Text("Limited coupling steps %u", m_limitedSteps);
        if (!m_status.empty())
            ImGui::TextUnformatted(m_status.c_str());
        ImGui::End();
    }
}
