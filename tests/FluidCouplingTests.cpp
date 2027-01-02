#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include "App/FluidCoupling.h"
#include "Physics/PhysicsWorld.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>
#include <stdexcept>

using Microsoft::WRL::ComPtr;

namespace
{
    void Require(bool condition, const char* label)
    {
        if (!condition)
            throw std::runtime_error(label);
    }
}

int main()
{
    try
    {
        ComPtr<ID3D12Debug> debug;
        Require(SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))), "Get D3D12 debug interface");
        debug->EnableDebugLayer();
        ComPtr<ID3D12Device> device;
        Require(SUCCEEDED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))), "Create device");
        ComPtr<ID3D12InfoQueue> messages;
        Require(SUCCEEDED(device.As(&messages)), "Get D3D12 validation messages");
        D3D12_COMMAND_QUEUE_DESC desc{};
        desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        ComPtr<ID3D12CommandQueue> queue;
        Require(SUCCEEDED(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue))), "Create DIRECT queue");

        Tank::Physics::PhysicsWorld world;
        world.Initialize();
        world.GetPhysicsSystem().SetGravity(JPH::Vec3::sZero());
        auto& bodies = world.GetBodyInterface();

        RtFluid::PicSimulationSettings settings;
        settings.timeStep = Tank::App::FluidCoupling::FixedStep;
        settings.transfer = RtFluid::PicTransfer::Flip;
        settings.flipRatio = 0.8f;
        settings.obstacle = {RtFluid::PicObstacleType::Box, {0.52f, 0.18f, 0.51f}, {0.09f, 0.085f, 0.14f}};
        const std::array<double, 3> origin{4.0, 2.0, -3.0};
        const auto& center = settings.obstacle.center;
        const JPH::RVec3 position(origin[0] + center[0], origin[1] + center[1], origin[2] + center[2]);
        const JPH::Vec3 velocity(-0.6f, 0, 0);
        const JPH::RefConst<JPH::Shape> shape = new JPH::BoxShape(JPH::Vec3(0.09f, 0.085f, 0.14f));
        JPH::BodyCreationSettings bodySettings(shape, position, JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic, 1);
        bodySettings.mLinearVelocity = velocity;
        bodySettings.mLinearDamping = 0;
        bodySettings.mAngularDamping = 0;
        bodySettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        bodySettings.mMassPropertiesOverride.mMass = 1000;
        const auto body = bodies.CreateAndAddBody(bodySettings, JPH::EActivation::Activate);
        Require(!body.IsInvalid(), "Create Jolt body");

        Tank::App::FluidCoupling fluid;
        Require(fluid.Initialize(*device.Get(), *queue.Get(), settings, origin) == S_OK, "Initialize Tank fluid");
        Require(fluid.ParticleBuffer() && fluid.TickCount() == 0, "Initial particle buffer");
        Tank::App::FluidWaterStats initialWater;
        Require(fluid.ReadWaterStats(initialWater) == S_OK && initialWater.particles == settings.particleCount &&
            initialWater.retained == settings.particleCount && initialWater.highestY > 0,
            "Initial water validation preserves every particle");
        Require(fluid.Tick(world, body) == S_FALSE && bodies.GetPosition(body) == position &&
            bodies.GetLinearVelocity(body) == velocity, "Pause leaves fluid and Jolt unchanged");
        Require(fluid.Tick(world, body, true) == S_OK && fluid.TickCount() == 1, "Paused single step");
        const auto oneStep = bodies.GetPosition(body);
        const auto oneStepVelocity = bodies.GetLinearVelocity(body);
        Require(fluid.Tick(world, body) == S_FALSE && bodies.GetPosition(body) == oneStep, "Remain paused after step");
        fluid.SetPaused(false);
        Require(fluid.Tick(world, JPH::BodyID{}) == E_INVALIDARG && fluid.TickCount() == 1, "Reject missing body");
        for (unsigned tick = 1; tick < 18; ++tick)
            Require(fluid.Tick(world, body) == S_OK, "Advance Tank Jolt and GPU fluid");
        const float vx = bodies.GetLinearVelocity(body).GetX();
        const float dx = float(bodies.GetPosition(body).GetX() - position.GetX());
        Require(fluid.TickCount() == 18 && dx < -0.05f && vx > velocity.GetX() + 0.001f,
            "Fluid pressure slows the moving body");
        Require(fluid.Reset() == S_OK && fluid.TickCount() == 0 && fluid.Tick(world, body) == S_FALSE,
            "Reset returns to paused");
        bodies.SetPositionRotationAndVelocity(body, position, JPH::Quat::sIdentity(), velocity, JPH::Vec3::sZero());
        Require(fluid.Tick(world, body, true) == S_OK &&
            (bodies.GetPosition(body) - oneStep).Length() < 1e-5f &&
            (bodies.GetLinearVelocity(body) - oneStepVelocity).Length() < 1e-5f,
            "A reset world and GPU simulation reproduce the first tick");

        const auto messageCount = messages->GetNumStoredMessagesAllowedByRetrievalFilter();
        for (UINT64 i = 0; i < messageCount; ++i)
        {
            SIZE_T size = 0;
            Require(SUCCEEDED(messages->GetMessage(i, nullptr, &size)), "Read debug message size");
            std::vector<std::byte> bytes(size);
            auto* message = reinterpret_cast<D3D12_MESSAGE*>(bytes.data());
            Require(SUCCEEDED(messages->GetMessage(i, message, &size)), "Read debug message");
            Require(message->Severity > D3D12_MESSAGE_SEVERITY_ERROR, message->pDescription);
        }
        std::printf("Tank fluid integration PASS (18 ticks, vx %.6f m/s, x displacement %.6f m; pause/step/reset)\n", vx, dx);
        bodies.RemoveBody(body);
        bodies.DestroyBody(body);
        return 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "Tank fluid integration FAIL: %s\n", error.what());
        return 1;
    }
}
