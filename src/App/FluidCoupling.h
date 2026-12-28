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
        [[nodiscard]] HRESULT Tick(Physics::PhysicsWorld& world, JPH::BodyID body, bool singleStep = false) noexcept;
        [[nodiscard]] HRESULT Synchronize() noexcept;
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
        std::array<double, 3> m_origin{};
        std::uint64_t m_signal = 0;
        std::uint64_t m_generation = 0;
        std::uint64_t m_tick = 0;
        bool m_paused = true;
        bool m_faulted = false;
    };
}
