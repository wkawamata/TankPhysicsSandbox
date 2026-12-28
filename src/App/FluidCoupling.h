#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include "RtFluid/PicPressureReadback.h"
#include <span>

namespace Tank::Physics
{
    class PhysicsWorld;
}

namespace Tank::App
{
    struct FluidWaterStats
    {
        unsigned particles = 0;
        unsigned retained = 0;
        float highestY = 0;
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
            std::span<const RtFluid::PicParticleState> seed = {}) noexcept;
        [[nodiscard]] HRESULT Reset() noexcept;
        [[nodiscard]] HRESULT Tick(Physics::PhysicsWorld& world, JPH::BodyID body,
            bool singleStep = false, PressureStepLimits limits = {}) noexcept;
        [[nodiscard]] HRESULT Synchronize() noexcept;
        [[nodiscard]] HRESULT ReadWaterStats(FluidWaterStats& stats) noexcept;
        const RtFluid::PicPressureImpulse& LastPressure() const noexcept { return m_lastPressure; }
        const RtFluid::PicPressureImpulse& LastRawPressure() const noexcept { return m_lastRawPressure; }
        float LastPressureScale() const noexcept { return m_lastPressureScale; }
        void RecordParticles(ID3D12GraphicsCommandList& commands, ID3D12Resource& particles,
            ID3D12Resource& args, UINT capacity) const noexcept
        {
            m_simulation.RecordRenderOutput(commands, particles, args, capacity);
        }
        void SetPaused(bool paused) noexcept { m_paused = paused; }
        [[nodiscard]] std::uint64_t TickCount() const noexcept { return m_tick; }
        [[nodiscard]] ID3D12Resource* ParticleBuffer() const noexcept { return m_simulation.ParticleBuffer(); }

    private:
        [[nodiscard]] HRESULT Begin() noexcept;
        [[nodiscard]] HRESULT Submit() noexcept;

        RtFluid::PicSimulation m_simulation;
        RtFluid::PicPressureReadback m_pressure;
        Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_queue;
        Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> m_allocator;
        Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commands;
        Microsoft::WRL::ComPtr<ID3D12Resource> m_seed;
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
