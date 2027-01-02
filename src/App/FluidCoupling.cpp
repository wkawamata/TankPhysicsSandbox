#include "App/FluidCoupling.h"

#include "Physics/PhysicsWorld.h"
#include "Physics/TankCollisionProfile.h"
#include "RtFluid/Jolt/BodySnapshot.h"
#include "RtFluid/Jolt/Hydrodynamics.h"
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace Tank::App
{
    HRESULT FluidCoupling::Initialize(ID3D12Device& device, ID3D12CommandQueue& queue,
        const RtFluid::PicSimulationSettings& settings, const std::array<double, 3>& origin,
        std::span<const RtFluid::PicParticleState> seed, std::span<const float> terrain) noexcept
    {
        Microsoft::WRL::ComPtr<ID3D12Device> queueDevice;
        if (m_queue || queue.GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT ||
            FAILED(queue.GetDevice(IID_PPV_ARGS(&queueDevice))) || queueDevice.Get() != &device ||
            (!seed.empty() && seed.size() != settings.particleCount) ||
            (settings.terrainHeightfield != !terrain.empty()) ||
            (!terrain.empty() && terrain.size() != size_t(settings.cells[0] + 1) * (settings.cells[2] + 1)) ||
            (settings.timeStep != FixedStep && settings.timeStep != FixedStep * 0.5f) ||
            settings.obstacle.type == RtFluid::PicObstacleType::None ||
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
        Microsoft::WRL::ComPtr<ID3D12Resource> heightBuffer;
        if (!terrain.empty())
        {
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            desc.Width = terrain.size_bytes();
            desc.Height = desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
            desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            D3D12_HEAP_PROPERTIES heap{};
            heap.CreationNodeMask = heap.VisibleNodeMask = 1;
            heap.Type = D3D12_HEAP_TYPE_UPLOAD;
            Microsoft::WRL::ComPtr<ID3D12Resource> source;
            hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&source));
            if (FAILED(hr)) return hr;
            const D3D12_RANGE noRead{};
            void* mapped = nullptr;
            hr = source->Map(0, &noRead, &mapped);
            if (FAILED(hr)) return hr;
            std::memcpy(mapped, terrain.data(), terrain.size_bytes());
            source->Unmap(0, nullptr);
            heap.Type = D3D12_HEAP_TYPE_DEFAULT;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&heightBuffer));
            if (FAILED(hr)) return hr;
            m_faulted = false;
            hr = Begin();
            if (FAILED(hr)) return hr;
            m_commands->CopyResource(heightBuffer.Get(), source.Get());
            D3D12_RESOURCE_BARRIER barrier{};
            barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barrier.Transition = {heightBuffer.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS};
            m_commands->ResourceBarrier(1, &barrier);
            hr = Submit();
            if (FAILED(hr)) return hr;
            m_faulted = true;
        }
        hr = m_simulation.Initialize(&device, configuration, heightBuffer.Get());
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

    HRESULT FluidCoupling::EnableTiming(ID3D12Device& device) noexcept
    {
        HRESULT hr = m_queue->GetTimestampFrequency(&m_timerFrequency);
        if (FAILED(hr) || !m_timerFrequency)
            return FAILED(hr) ? hr : E_FAIL;

        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC buffer{};
        buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        buffer.Width = 2 * sizeof(UINT64);
        buffer.Height = buffer.DepthOrArraySize = buffer.MipLevels = buffer.SampleDesc.Count = 1;
        buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_timerReadback));
        if (FAILED(hr))
            return hr;

        const D3D12_QUERY_HEAP_DESC queries{D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 2, 0};
        return device.CreateQueryHeap(&queries, IID_PPV_ARGS(&m_timer));
    }

    void FluidCoupling::BeginTickTiming() noexcept
    {
        if (m_timer)
        {
            m_timing = {};
            m_commands->EndQuery(m_timer.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
        }
    }

    HRESULT FluidCoupling::EnableOutlet(ID3D12Device& device, float referenceLevel) noexcept
    {
        if (!std::isfinite(referenceLevel) || referenceLevel <= 0)
            return E_INVALIDARG;
        D3D12_HEAP_PROPERTIES heap{};
        heap.CreationNodeMask = heap.VisibleNodeMask = 1;
        heap.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC buffer{};
        buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        buffer.Width = sizeof(RtFluid::PicOutletSample);
        buffer.Height = buffer.DepthOrArraySize = buffer.MipLevels = buffer.SampleDesc.Count = 1;
        buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        buffer.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        HRESULT hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr, IID_PPV_ARGS(&m_outletGpu));
        if (FAILED(hr))
            return hr;

        heap.Type = D3D12_HEAP_TYPE_READBACK;
        buffer.Flags = D3D12_RESOURCE_FLAG_NONE;
        m_referenceLevel = referenceLevel;
        return device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_outletReadback));
    }

    void FluidCoupling::RecordOutletCopy() noexcept
    {
        m_outletSample.reset();
        m_outletPending = m_outletReadback && m_tick % 6 == 0;
        if (!m_outletPending)
            return;
        m_simulation.RecordOutletSample(*m_commands.Get(), *m_outletGpu.Get(), m_referenceLevel);
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition = {m_outletGpu.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE};
        m_commands->ResourceBarrier(1, &barrier);
        m_commands->CopyResource(m_outletReadback.Get(), m_outletGpu.Get());
        std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
        m_commands->ResourceBarrier(1, &barrier);
    }

    void FluidCoupling::ReadOutletSample() noexcept
    {
        if (!m_outletPending)
            return;
        const D3D12_RANGE read{0, sizeof(RtFluid::PicOutletSample)};
        const D3D12_RANGE noWrite{};
        void* mapped = nullptr;
        if (SUCCEEDED(m_outletReadback->Map(0, &read, &mapped)))
        {
            m_outletSample = *static_cast<const RtFluid::PicOutletSample*>(mapped);
            m_outletReadback->Unmap(0, &noWrite);
        }
        m_outletPending = false;
    }

    HRESULT FluidCoupling::FinishTick() noexcept
    {
        RecordOutletCopy();
        if (!m_timer)
        {
            const HRESULT hr = Submit();
            if (SUCCEEDED(hr))
                ReadOutletSample();
            return hr;
        }

        m_commands->EndQuery(m_timer.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
        m_commands->ResolveQueryData(m_timer.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, m_timerReadback.Get(), 0);
        HRESULT hr = Submit(true);
        if (FAILED(hr))
            return hr;

        ReadOutletSample();
        const D3D12_RANGE read{0, 2 * sizeof(UINT64)};
        void* mapped = nullptr;
        hr = m_timerReadback->Map(0, &read, &mapped);
        if (FAILED(hr))
            return hr;
        const auto* times = static_cast<const UINT64*>(mapped);
        if (times[1] >= times[0])
            m_timing.gpuMs = float(1000.0 * double(times[1] - times[0]) / double(m_timerFrequency));
        const D3D12_RANGE noWrite{};
        m_timerReadback->Unmap(0, &noWrite);
        return S_OK;
    }

    void FluidCoupling::StepWorld(Physics::PhysicsWorld& world, float dt) noexcept
    {
        if (!m_timer)
        {
            world.Step(dt);
            return;
        }
        const auto start = std::chrono::steady_clock::now();
        world.Step(dt);
        m_timing.joltMs = std::chrono::duration<float, std::milli>(
            std::chrono::steady_clock::now() - start).count();
    }

    HRESULT FluidCoupling::Submit(bool profile) noexcept
    {
        HRESULT hr = m_commands->Close();
        if (SUCCEEDED(hr))
        {
            ID3D12CommandList* lists[] = {m_commands.Get()};
            m_queue->ExecuteCommandLists(1, lists);
            hr = m_queue->Signal(m_fence.Get(), ++m_signal);
            if (SUCCEEDED(hr))
            {
                if (profile)
                {
                    const auto start = std::chrono::steady_clock::now();
                    hr = m_fence->SetEventOnCompletion(m_signal, nullptr);
                    m_timing.fenceMs = std::chrono::duration<float, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                }
                else
                    hr = m_fence->SetEventOnCompletion(m_signal, nullptr);
            }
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
            m_lastPressure = {};
            m_lastRawPressure = {};
            m_lastPressureScale = 1;
            m_paused = true;
        }
        return submitted;
    }

    HRESULT FluidCoupling::Synchronize() noexcept
    {
        const HRESULT hr = Begin();
        return FAILED(hr) ? hr : Submit();
    }

    HRESULT FluidCoupling::ReadWaterStats(FluidWaterStats& stats) noexcept
    {
        if (!m_queue || m_faulted)
            return E_UNEXPECTED;
        auto* source = m_simulation.ParticleBuffer();
        auto desc = source->GetDesc();
        desc.Flags = D3D12_RESOURCE_FLAG_NONE;
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_READBACK;
        heap.CreationNodeMask = 1;
        heap.VisibleNodeMask = 1;
        Microsoft::WRL::ComPtr<ID3D12Device> device;
        HRESULT hr = source->GetDevice(IID_PPV_ARGS(&device));
        if (FAILED(hr))
            return hr;
        Microsoft::WRL::ComPtr<ID3D12Resource> readback;
        hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback));
        if (FAILED(hr))
            return hr;
        hr = Begin();
        if (FAILED(hr))
            return hr;

        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition = {source, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                              D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE};
        m_commands->ResourceBarrier(1, &barrier);
        m_commands->CopyResource(readback.Get(), source);
        std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
        m_commands->ResourceBarrier(1, &barrier);
        hr = Submit();
        if (FAILED(hr))
            return hr;

        void* mapped = nullptr;
        const D3D12_RANGE readRange{0, static_cast<SIZE_T>(desc.Width)};
        hr = readback->Map(0, &readRange, &mapped);
        if (FAILED(hr))
            return hr;
        stats = {};
        stats.particles = m_simulation.Settings().particleCount;
        const auto limits = m_simulation.Settings().Extent();
        const auto* particles = static_cast<const RtFluid::PicParticleState*>(mapped);
        for (unsigned i = 0; i < stats.particles; ++i)
        {
            const auto& p = particles[i];
            bool inside = true;
            for (unsigned axis = 0; axis < 3; ++axis)
                inside &= p.position[axis] >= 0 && p.position[axis] <= limits[axis] && std::isfinite(p.velocity[axis]);
            if (inside)
            {
                ++stats.retained;
                stats.highestY = (std::max)(stats.highestY, p.position[1]);
            }
        }
        const D3D12_RANGE noWrites{};
        readback->Unmap(0, &noWrites);
        return S_OK;
    }

    HRESULT FluidCoupling::TickTerrain(Physics::PhysicsWorld& world) noexcept
    {
        const HRESULT hr = Begin();
        if (FAILED(hr)) return hr;
        BeginTickTiming();
        m_simulation.RecordTerrainStep(*m_commands.Get(), m_inlet);
        const HRESULT result = FinishTick();
        if (FAILED(result)) return result;
        m_lastPressure = {};
        m_lastRawPressure = {};
        m_lastPressureScale = 1;
        StepWorld(world, m_simulation.Settings().timeStep);
        ++m_tick;
        return S_OK;
    }

    HRESULT FluidCoupling::Tick(Physics::PhysicsWorld& world, JPH::BodyID body,
        bool singleStep, PressureStepLimits limits, const Physics::TankShapeSettings* proxy) noexcept
    {
        if (!m_queue || m_faulted)
            return E_UNEXPECTED;
        if (m_paused && !singleStep)
            return S_FALSE;
        m_lastMotion.reset();
        auto& physics = world.GetPhysicsSystem();
        const auto snapshot = RtFluid::Jolt::ReadBodySnapshot(physics, body, m_origin);
        if (!snapshot || snapshot->motion != RtFluid::Jolt::BodyMotion::Dynamic)
            return E_INVALIDARG;

        HRESULT hr = Begin();
        if (FAILED(hr))
            return hr;
        auto motion = RtFluid::Jolt::ToObstacleMotion(*snapshot);
        if (proxy)
        {
            const auto& q = snapshot->rotation;
            const JPH::Quat bodyRotation(q[0], q[1], q[2], q[3]);
            const auto& p = proxy->localPosition;
            const auto offset = bodyRotation * JPH::Vec3(p.x, p.y, p.z);
            for (unsigned axis = 0; axis < 3; ++axis)
                motion.center[axis] += offset[axis];

            const auto& e = proxy->localRotationDegrees;
            constexpr float radiansPerDegree = JPH::JPH_PI / 180.0f;
            const JPH::Quat rotation = bodyRotation * JPH::Quat::sEulerAngles(
                radiansPerDegree * JPH::Vec3(e.x, e.y, e.z));
            motion.rotation = {rotation.GetX(), rotation.GetY(), rotation.GetZ(), rotation.GetW()};
        }
        BeginTickTiming();
        RtFluid::PicPressureTimestamps pressureDiagnostics;
        pressureDiagnostics.tracePeakConnectivity = m_timer.Get() != nullptr;
        if (!m_simulation.RecordMovingStep(*m_commands.Get(), motion, false, m_pressure.Output(),
            pressureDiagnostics, m_inlet))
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
        hr = FinishTick();
        if (FAILED(hr))
            return hr;

        RtFluid::PicPressureSample sample;
        hr = m_pressure.TryPop(sample);
        if (hr != S_OK || sample.ticket.body != key || sample.ticket.tick != m_tick)
        {
            m_faulted = true;
            return FAILED(hr) ? hr : E_UNEXPECTED;
        }

        const float dt = m_simulation.Settings().timeStep;
        m_lastRawPressure = sample.impulse;
        m_lastPressureScale = 1;
        if (limits.linearAcceleration > 0 && limits.angularAcceleration > 0)
        {
            const auto vector = [](const auto& v) { return JPH::Vec3(v[0], v[1], v[2]); };
            const auto linear = vector(sample.impulse.linear);
            const auto aboutCom = vector(sample.impulse.angular) - vector(sample.ticket.centerOfMass).Cross(linear);
            const JPH::BodyLockRead lock(physics.GetBodyLockInterface(), body);
            if (!lock.Succeeded())
            {
                m_faulted = true;
                return E_UNEXPECTED;
            }
            const auto& rigid = lock.GetBody();
            const float dv = linear.Length() * rigid.GetMotionProperties()->GetInverseMass();
            const float dw = rigid.GetInverseInertia().Multiply3x3(aboutCom).Length();
            if (!std::isfinite(dv) || !std::isfinite(dw))
            {
                m_faulted = true;
                return E_UNEXPECTED;
            }
            if (dv > limits.linearAcceleration * dt)
                m_lastPressureScale = limits.linearAcceleration * dt / dv;
            if (dw > limits.angularAcceleration * dt)
                m_lastPressureScale = (std::min)(m_lastPressureScale, limits.angularAcceleration * dt / dw);
            for (auto& value : sample.impulse.linear)
                value *= m_lastPressureScale;
            for (auto& value : sample.impulse.angular)
                value *= m_lastPressureScale;
        }
        if (!RtFluid::Jolt::ApplyPressureSample(physics, sample, m_generation))
        {
            m_faulted = true;
            return E_UNEXPECTED;
        }

        m_lastMotion = motion;
        m_lastPressure = sample.impulse;
        StepWorld(world, dt);
        ++m_tick;
        return S_OK;
    }
}
