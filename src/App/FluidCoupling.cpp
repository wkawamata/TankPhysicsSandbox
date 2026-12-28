#include "App/FluidCoupling.h"

#include "Physics/PhysicsWorld.h"
#include "RtFluid/Jolt/BodySnapshot.h"
#include "RtFluid/Jolt/Hydrodynamics.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Tank::App
{
    HRESULT FluidCoupling::Initialize(ID3D12Device& device, ID3D12CommandQueue& queue,
        const RtFluid::PicSimulationSettings& settings, const std::array<double, 3>& origin,
        std::span<const RtFluid::PicParticleState> seed) noexcept
    {
        Microsoft::WRL::ComPtr<ID3D12Device> queueDevice;
        if (m_queue || queue.GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT ||
            FAILED(queue.GetDevice(IID_PPV_ARGS(&queueDevice))) || queueDevice.Get() != &device ||
            (!seed.empty() && seed.size() != settings.particleCount) ||
            settings.timeStep != FixedStep || settings.obstacle.type == RtFluid::PicObstacleType::None ||
            !std::ranges::all_of(origin, [](double position) { return std::isfinite(position); }))
            return E_INVALIDARG;

        m_queue = &queue;
        m_origin = origin;
        m_faulted = true;
        HRESULT hr = device.CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence));
        if (FAILED(hr))
            return hr;
        hr = device.CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_allocator));
        if (FAILED(hr))
            return hr;
        hr = device.CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_allocator.Get(),
            nullptr, IID_PPV_ARGS(&m_commands));
        if (FAILED(hr))
            return hr;
        hr = m_commands->Close();
        if (FAILED(hr))
            return hr;
        auto configuration = settings;
        configuration.externalParticleSeed = !seed.empty();
        hr = m_simulation.Initialize(&device, configuration);
        if (FAILED(hr))
            return hr;
        hr = m_pressure.Initialize(device, *m_fence.Get());
        if (FAILED(hr))
            return hr;

        if (!seed.empty())
        {
            auto desc = m_simulation.ParticleBuffer()->GetDesc();
            desc.Flags = D3D12_RESOURCE_FLAG_NONE;
            D3D12_HEAP_PROPERTIES heap{};
            heap.Type = D3D12_HEAP_TYPE_UPLOAD;
            heap.CreationNodeMask = 1;
            heap.VisibleNodeMask = 1;
            hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&m_seed));
            if (FAILED(hr))
                return hr;
            const D3D12_RANGE noRead{};
            void* mapped = nullptr;
            hr = m_seed->Map(0, &noRead, &mapped);
            if (FAILED(hr))
                return hr;
            std::memcpy(mapped, seed.data(), seed.size_bytes());
            m_seed->Unmap(0, nullptr);
        }
        m_faulted = false;
        return Reset();
    }

    HRESULT FluidCoupling::Begin() noexcept
    {
        if (!m_queue || m_faulted)
            return E_UNEXPECTED;
        HRESULT hr = m_allocator->Reset();
        if (SUCCEEDED(hr))
            hr = m_commands->Reset(m_allocator.Get(), nullptr);
        m_faulted = FAILED(hr);
        return hr;
    }

    HRESULT FluidCoupling::Submit() noexcept
    {
        HRESULT hr = m_commands->Close();
        if (SUCCEEDED(hr))
        {
            ID3D12CommandList* lists[] = {m_commands.Get()};
            m_queue->ExecuteCommandLists(1, lists);
            hr = m_queue->Signal(m_fence.Get(), ++m_signal);
            if (SUCCEEDED(hr))
                hr = m_fence->SetEventOnCompletion(m_signal, nullptr);
            if (SUCCEEDED(hr) && m_fence->GetCompletedValue() == UINT64_MAX)
                hr = DXGI_ERROR_DEVICE_REMOVED;
        }
        m_faulted = FAILED(hr);
        return hr;
    }

    HRESULT FluidCoupling::Reset() noexcept
    {
        const HRESULT hr = Begin();
        if (FAILED(hr))
            return hr;
        m_simulation.RecordReset(*m_commands.Get());
        if (m_seed)
        {
            D3D12_RESOURCE_BARRIER barrier{};
            barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barrier.Transition = {m_simulation.ParticleBuffer(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                                  D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST};
            m_commands->ResourceBarrier(1, &barrier);
            m_commands->CopyResource(m_simulation.ParticleBuffer(), m_seed.Get());
            std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
            m_commands->ResourceBarrier(1, &barrier);
        }
        const HRESULT submitted = Submit();
        if (SUCCEEDED(submitted))
        {
            ++m_generation;
            m_tick = 0;
            m_paused = true;
        }
        return submitted;
    }

    HRESULT FluidCoupling::Synchronize() noexcept
    {
        const HRESULT hr = Begin();
        return FAILED(hr) ? hr : Submit();
    }

    HRESULT FluidCoupling::Tick(Physics::PhysicsWorld& world, JPH::BodyID body, bool singleStep) noexcept
    {
        if (!m_queue || m_faulted)
            return E_UNEXPECTED;
        if (m_paused && !singleStep)
            return S_FALSE;
        auto& physics = world.GetPhysicsSystem();
        const auto snapshot = RtFluid::Jolt::ReadBodySnapshot(physics, body, m_origin);
        if (!snapshot || snapshot->motion != RtFluid::Jolt::BodyMotion::Dynamic)
            return E_INVALIDARG;

        HRESULT hr = Begin();
        if (FAILED(hr))
            return hr;
        if (!m_simulation.RecordMovingStep(*m_commands.Get(), RtFluid::Jolt::ToObstacleMotion(*snapshot),
            false, m_pressure.Output()))
        {
            hr = m_commands->Close();
            m_faulted = FAILED(hr);
            return m_faulted ? hr : E_INVALIDARG;
        }
        const auto key = body.GetIndexAndSequenceNumber();
        const RtFluid::PicPressureTicket ticket{m_generation, m_tick, key, snapshot->centerOfMass};
        hr = m_pressure.RecordCopy(*m_commands.Get(), ticket, m_signal + 1);
        if (hr != S_OK)
        {
            m_faulted = true;
            return FAILED(hr) ? hr : E_UNEXPECTED;
        }
        hr = Submit();
        if (FAILED(hr))
            return hr;

        RtFluid::PicPressureSample sample;
        hr = m_pressure.TryPop(sample);
        if (hr != S_OK || sample.ticket.body != key || sample.ticket.tick != m_tick ||
            !RtFluid::Jolt::ApplyPressureSample(physics, sample, m_generation))
        {
            m_faulted = true;
            return FAILED(hr) ? hr : E_UNEXPECTED;
        }

        world.Step(FixedStep);
        ++m_tick;
        return S_OK;
    }
}
