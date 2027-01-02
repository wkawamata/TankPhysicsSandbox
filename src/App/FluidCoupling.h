#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include "RtFluid/PicPressureReadback.h"
#include <span>
#include <optional>

namespace Tank::Physics
{
    class PhysicsWorld;
    struct TankShapeSettings;
}

namespace Tank::App
{
    struct FluidWaterStats
    {
        unsigned particles = 0;
        unsigned retained = 0;
        float highestY = 0;
    };

    struct FluidTickTiming
    {
        float gpuMs = -1;
        float fenceMs = -1;
        float joltMs = -1;
    };

    struct PressureStepLimits
    {
        // Both positive enables the optional host-side feedback limits.
        float linearAcceleration = 0;
        float angularAcceleration = 0;
    };

    // Synchronous reference for a scene that owns its world and DIRECT queue.
    // Call on the host thread at the fixed-step boundary.
    class FluidCoupling
    {
    public:
        static constexpr float FixedStep = 1.0f / 60.0f;

        [[nodiscard]] HRESULT Initialize(ID3D12Device& device, ID3D12CommandQueue& queue,
            const RtFluid::PicSimulationSettings& settings, const std::array<double, 3>& origin,
            std::span<const RtFluid::PicParticleState> seed = {}, std::span<const float> terrain = {}) noexcept;
        [[nodiscard]] HRESULT Reset() noexcept;
        [[nodiscard]] HRESULT Tick(Physics::PhysicsWorld& world, JPH::BodyID body,
            bool singleStep = false, PressureStepLimits limits = {}, const Physics::TankShapeSettings* proxy = nullptr) noexcept;
        [[nodiscard]] HRESULT Synchronize() noexcept;
        [[nodiscard]] HRESULT TickTerrain(Physics::PhysicsWorld& world) noexcept;
        [[nodiscard]] HRESULT ReadWaterStats(FluidWaterStats& stats) noexcept;
        [[nodiscard]] HRESULT EnableTiming(ID3D12Device& device) noexcept;
        const FluidTickTiming& LastTiming() const noexcept { return m_timing; }
        [[nodiscard]] HRESULT EnableOutlet(ID3D12Device& device, float referenceLevel) noexcept;
        std::optional<RtFluid::PicOutletSample> LastOutlet() const noexcept { return m_outletSample; }
        const std::optional<RtFluid::PicObstacleMotion>& LastMovingBoundary() const noexcept { return m_lastMotion; }
        const RtFluid::PicPressureImpulse& LastPressure() const noexcept { return m_lastPressure; }
        const RtFluid::PicPressureImpulse& LastRawPressure() const noexcept { return m_lastRawPressure; }
        float LastPressureScale() const noexcept { return m_lastPressureScale; }
        void RecordParticles(ID3D12GraphicsCommandList& commands, ID3D12Resource& particles,
            ID3D12Resource& args, UINT capacity) const noexcept
        {
            const auto extent = m_simulation.Settings().Extent();
            m_simulation.RecordRenderOutput(commands, particles, args, capacity, RtFluid::PicDisplay::Particles,
                {}, {}, {}, {float(m_origin[0]) + extent[0] * 0.5f, float(m_origin[1]),
                             float(m_origin[2]) + extent[2] * 0.5f});
        }
        const RtFluid::PicSimulationSettings& Settings() const noexcept { return m_simulation.Settings(); }
        void RecordPressureMarkers(ID3D12GraphicsCommandList& commands, ID3D12Resource& markers,
            ID3D12Resource& args, UINT capacity, const RtFluid::PicDebugRegion& region) const noexcept
        {
            RtFluid::PicFieldStyle style;
            style.size = 0.55f * Settings().cellSpacing;
            m_simulation.RecordRenderOutput(commands, markers, args, capacity, RtFluid::PicDisplay::Pressure,
                region, {}, style);
        }
        void SetPaused(bool paused) noexcept { m_paused = paused; }
        [[nodiscard]] std::uint64_t TickCount() const noexcept { return m_tick; }
        [[nodiscard]] ID3D12Resource* ParticleBuffer() const noexcept { return m_simulation.ParticleBuffer(); }

        void SetInlet(RtFluid::PicInletTarget target) noexcept { m_inlet = target; }

    private:
        RtFluid::PicInletTarget m_inlet{};
        [[nodiscard]] HRESULT Begin() noexcept;
        [[nodiscard]] HRESULT Submit(bool profile = false) noexcept;
        void BeginTickTiming() noexcept;
        [[nodiscard]] HRESULT FinishTick() noexcept;
        void RecordOutletCopy() noexcept;
        void ReadOutletSample() noexcept;
        void StepWorld(Physics::PhysicsWorld& world, float dt) noexcept;

        RtFluid::PicSimulation m_simulation;
        RtFluid::PicPressureReadback m_pressure;
        Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_queue;
        Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> m_allocator;
        Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commands;
        Microsoft::WRL::ComPtr<ID3D12Resource> m_seed;
        Microsoft::WRL::ComPtr<ID3D12QueryHeap> m_timer;
        Microsoft::WRL::ComPtr<ID3D12Resource> m_timerReadback;
        Microsoft::WRL::ComPtr<ID3D12Resource> m_outletGpu;
        Microsoft::WRL::ComPtr<ID3D12Resource> m_outletReadback;
        std::optional<RtFluid::PicOutletSample> m_outletSample;
        float m_referenceLevel = 0;
        bool m_outletPending = false;
        UINT64 m_timerFrequency = 0;
        FluidTickTiming m_timing;
        std::optional<RtFluid::PicObstacleMotion> m_lastMotion;
        RtFluid::PicPressureImpulse m_lastPressure{};
        RtFluid::PicPressureImpulse m_lastRawPressure{};
        float m_lastPressureScale = 1;
        std::array<double, 3> m_origin{};
        std::uint64_t m_signal = 0;
        std::uint64_t m_generation = 0;
        std::uint64_t m_tick = 0;
        bool m_paused = true;
        bool m_faulted = false;
    };
}
