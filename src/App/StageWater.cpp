#include "App/StageWater.h"

#include "Physics/PhysicsWorld.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Tank::App
{
    namespace
    {
        constexpr UINT PressureDebugField = 2;
    }
    namespace
    {
        std::vector<float> RasterizeBed(const Map::WaterArea& area, std::span<const Map::HitTriangleMesh> meshes)
        {
            const unsigned stride = area.cells[0] + 1;
            std::vector heights(size_t(stride) * (area.cells[2] + 1), -std::numeric_limits<float>::infinity());
            for (const auto& mesh : meshes)
            {
                if (mesh.breakable || mesh.gate)
                    continue;
                for (const auto& indices : mesh.triangles)
                {
                    const auto& a = mesh.vertices[indices[0]];
                    const auto& b = mesh.vertices[indices[1]];
                    const auto& c = mesh.vertices[indices[2]];
                    const float inverseArea = (b[0]-a[0])*(c[2]-a[2]) - (b[2]-a[2])*(c[0]-a[0]);
                    if (std::abs(inverseArea) <= 1e-7f)
                        continue;
                    const auto node = [&](float value, unsigned axis)
                    {
                        return std::clamp((value - area.origin[axis]) / area.spacing,
                                          0.0f, float(area.cells[axis]));
                    };
                    const unsigned firstX = unsigned(std::floor(node((std::min)({a[0], b[0], c[0]}), 0)));
                    const unsigned lastX = unsigned(std::ceil(node((std::max)({a[0], b[0], c[0]}), 0)));
                    const unsigned firstZ = unsigned(std::floor(node((std::min)({a[2], b[2], c[2]}), 2)));
                    const unsigned lastZ = unsigned(std::ceil(node((std::max)({a[2], b[2], c[2]}), 2)));
                    for (unsigned z = firstZ; z <= lastZ; ++z)
                        for (unsigned x = firstX; x <= lastX; ++x)
                        {
                            const float px = area.origin[0] + x*area.spacing - a[0];
                            const float pz = area.origin[2] + z*area.spacing - a[2];
                            const float u = (px*(c[2]-a[2]) - pz*(c[0]-a[0])) / inverseArea;
                            const float v = ((b[0]-a[0])*pz - (b[2]-a[2])*px) / inverseArea;
                            if (u >= -1e-5f && v >= -1e-5f && u+v <= 1.00001f)
                            {
                                auto& h = heights[size_t(z)*stride+x];
                                h = (std::max)(h, a[1] + u*(b[1]-a[1]) + v*(c[1]-a[1]) - area.origin[1]);
                            }
                        }
                }
            }
            return heights;
        }

        std::vector<RtFluid::PicParticleState> SeedBed(const Map::WaterArea& area, std::span<const float> heights)
        {
            const unsigned stride = area.cells[0] + 1;
            const float spacing = area.spacing * 0.5f;
            const float top = area.surfaceY - area.origin[1];
            std::vector<RtFluid::PicParticleState> seeds;
            for (unsigned z = 0; z < 2 * area.cells[2]; ++z)
                for (unsigned x = 0; x < 2 * area.cells[0]; ++x)
                {
                    const unsigned bottom = (z / 2) * stride + x / 2;
                    const float ax = (x % 2 + 0.5f) * 0.5f, az = (z % 2 + 0.5f) * 0.5f;
                    const float bed = (std::max)(0.0f, std::lerp(std::lerp(heights[bottom], heights[bottom+1], ax),
                        std::lerp(heights[bottom+stride], heights[bottom+stride+1], ax), az));
                    for (float y = bed + 0.5f*spacing; y < top; y += spacing)
                    {
                        seeds.push_back({{(x+0.5f)*spacing, y, (z+0.5f)*spacing}, 0, {}, 0});
                        if (seeds.size() > 262144)
                            return seeds;
                    }
                }
            return seeds;
        }
    }

    bool StageWater::Start(GraphicsDevice& graphics, RtPbrSurvey::SceneRenderer& renderer,
        const Map::WaterArea& area, std::span<const Map::HitTriangleMesh> meshes,
        const Physics::TankShapeSettings& hull, std::string& error, bool timing, bool adaptive, bool outletFeedback)
    {
        Stop(renderer);
        auto heights = RasterizeBed(area, meshes);
        if (!std::ranges::all_of(heights, [](float v) { return std::isfinite(v); }))
        {
            error = "Water grid requires hit-mesh ground at every XZ node.";
            return false;
        }
        const auto seeds = SeedBed(area, heights);
        if (seeds.empty() || seeds.size() > 262144)
        {
            error = "Water grid has no wet samples or exceeds the particle limit.";
            return false;
        }

        RtFluid::PicSimulationSettings settings;
        settings.cells = area.cells;
        settings.cellSpacing = area.spacing;
        settings.minimumSubsteps = 6;
        settings.timeStep = FluidCoupling::FixedStep;
        settings.transfer = RtFluid::PicTransfer::Flip;
        settings.flipRatio = 0.8f;
        settings.terrainHeightfield = true;
        settings.particleCount = static_cast<unsigned>(seeds.size());
        m_extent = settings.Extent();
        m_origin = {area.origin[0], area.origin[1], area.origin[2]};
        m_initialLevel = area.surfaceY;
        m_hull = hull;
        const std::array<float, 3> hullHalfExtent{0.5f * hull.sizeMeters.x, 0.5f * hull.sizeMeters.y,
            0.5f * hull.sizeMeters.z};
        settings.obstacle = {RtFluid::PicObstacleType::Box,
            {m_extent[0]*0.5f, m_extent[1]*0.5f, m_extent[2]*0.5f}, hullHalfExtent};
        auto fluid = std::make_unique<FluidCoupling>();
        if (FAILED(fluid->Initialize(*graphics.Device(), *graphics.CommandQueue(), settings, m_origin, seeds, heights)))
        {
            error = "Could not initialize the stage water solver.";
            return false;
        }
        if (timing && FAILED(fluid->EnableTiming(*graphics.Device())))
        {
            error = "Could not initialize the stage water GPU timer.";
            return false;
        }
        if (outletFeedback && FAILED(fluid->EnableOutlet(*graphics.Device(), area.surfaceY - area.origin[1])))
        {
            error = "Could not initialize the PIC outlet probe.";
            return false;
        }
        fluid->SetPaused(false);
        m_fluid = std::move(fluid);
        m_bedHeights = std::move(heights);
        m_fixedTicks = m_bodyTicks = m_wetTicks = m_fixedAfterWet = 0;
        m_peakForce = 0;
        m_failed = false;
        m_adaptive = adaptive;
        m_suspended = adaptive;
        m_changed = !adaptive;
        m_outsideTicks = m_inactiveTicks = m_wakeCount = m_suspendCount = 0;
        if (adaptive)
        {
            for (unsigned i = 0; i < 2; ++i)
            {
                const unsigned axis = 2 * i;
                const auto byAxis = [axis](const auto& a, const auto& b) { return a.position[axis] < b.position[axis]; };
                const auto [lo, hi] = std::minmax_element(seeds.begin(), seeds.end(), byAxis);
                m_wetMin[i] = float(m_origin[axis]) + lo->position[axis] - 0.25f * area.spacing;
                m_wetMax[i] = float(m_origin[axis]) + hi->position[axis] + 0.25f * area.spacing;
            }
            m_hullReach = std::hypot(hullHalfExtent[0], hullHalfExtent[2]) +
                std::hypot(hull.localPosition.x, hull.localPosition.z);
        }
        m_previous = renderer.GetRenderingPath();
        renderer.SetRenderingPath(RtPbrSurveyEngine::RenderingPath::Deferred);
        auto& engine = renderer.EngineForDebugTools();
        RtPbrSurvey::ParticleSystemSettings particles;
        particles.enabled = true;
        particles.capacity = settings.particleCount;
        renderer.SetParticleSystem(particles);
        engine.SetParticleGpuProducer([this](ID3D12GraphicsCommandList& cmd,
            ID3D12Resource& output, ID3D12Resource& args, UINT capacity)
        {
            m_fluid->RecordParticles(cmd, output, args, capacity);
        });
        engine.SetFluidGpuProducers([this](ID3D12GraphicsCommandList&)
        {
            return !m_suspended && std::exchange(m_changed, false);
        }, [this](UINT field, ID3D12GraphicsCommandList& commands,
            ID3D12Resource& markers, ID3D12Resource& args, UINT capacity)
        {
            if (field == PressureDebugField)
                m_fluid->RecordPressureMarkers(commands, markers, args, capacity, m_pressureRegion);
        });
        Engine::WaterMeshSettings water;
        water.extent = m_extent;
        for (unsigned axis = 0; axis < 3; ++axis)
            water.offset[axis] = -float(m_origin[axis]);
        water.splatRadius = 0.6f * area.spacing;
        engine.SetWaterMeshSettings(water);
        engine.SetWaterSurfaceEnabled(!m_suspended);
        return true;
    }

    int StageWater::PressureLayerCount() const noexcept
    {
        return m_fluid ? static_cast<int>(m_fluid->Settings().cells[1]) : 0;
    }

    void StageWater::SetPressureDebug(RtPbrSurvey::SceneRenderer& renderer, bool enabled, int layer)
    {
        std::array<RtPbrSurveyEngine::FluidDebugGlyph, RtPbrSurveyEngine::FluidDebugGlyphCount> glyphs{};
        if (enabled && m_fluid && !m_suspended)
        {
            const int slice = std::clamp(layer, -1, PressureLayerCount() - 1);
            m_pressureRegion = {};
            if (slice >= 0)
                m_pressureRegion.first[1] = m_pressureRegion.last[1] = static_cast<unsigned>(slice);
            auto& pressure = glyphs[PressureDebugField];
            pressure.enabled = true;
            pressure.capacity = m_fluid->Settings().CellCount();
            pressure.worldOffset = {float(m_origin[0]) + 0.5f * m_extent[0], float(m_origin[1]),
                                    float(m_origin[2]) + 0.5f * m_extent[2]};
            pressure.dataVersion = m_fluid->TickCount() * 128 + static_cast<unsigned>(slice + 1);
        }
        renderer.EngineForDebugTools().SetFluidDebugGlyphs(glyphs, true);
    }

    void StageWater::SetBedDebug(RtPbrSurvey::SceneRenderer& renderer, BedView view, bool bounds)
    {
        if (!m_fluid || (view == m_bedView && bounds == m_showBounds)) return;
        for (const auto line : m_bedLines) renderer.RemoveDebugLine(line);
        m_bedLines.clear();
        m_bedView = view;
        m_showBounds = bounds;
        const auto addLine = [&](DirectX::XMFLOAT3 start, DirectX::XMFLOAT3 end, DirectX::XMFLOAT4 color)
        {
            const auto handle = renderer.AddDebugLine(
                {start, end, color, true, RtPbrSurvey::DebugLineDepthMode::Overlay});
            if (handle != RtPbrSurvey::kInvalidDebugLineHandle) m_bedLines.push_back(handle);
        };
        const auto world = [&](float x, float y, float z)
        {
            return DirectX::XMFLOAT3{float(m_origin[0]) + x, float(m_origin[1]) + y, float(m_origin[2]) + z};
        };
        if (bounds)
        {
            for (unsigned corner = 0; corner < 8; ++corner)
            {
                const auto position = [&](unsigned bits)
                {
                    return world((bits & 1) ? m_extent[0] : 0, (bits & 2) ? m_extent[1] : 0,
                        (bits & 4) ? m_extent[2] : 0);
                };
                for (const unsigned axis : {1u, 2u, 4u})
                    if (!(corner & axis))
                        addLine(position(corner), position(corner | axis), {1.0f, 0.85f, 0.2f, 1.0f});
            }
        }
        if (view == BedView::Off) return;

        const auto& settings = m_fluid->Settings();
        const auto [nx, ny, nz] = settings.cells;
        const float spacing = settings.cellSpacing;
        // Keep a 64 x 64 patch below the shared renderer's line budget.
        constexpr unsigned stride = 4;
        const auto [lowest, highest] = std::minmax_element(m_bedHeights.begin(), m_bedHeights.end());
        const float waterY = m_initialLevel - float(m_origin[1]);
        const auto height = [&](unsigned x, unsigned z) { return m_bedHeights[size_t(z) * (nx + 1) + x]; };
        const auto segment = [&](unsigned x, unsigned z, unsigned nextX, unsigned nextZ)
        {
            const float a = height(x, z), b = height(nextX, nextZ);
            const float y = (a + b) * 0.5f;
            DirectX::XMFLOAT4 color;
            if (view == BedView::Depth)
            {
                const float depth = waterY - y;
                const float t = std::clamp(depth / std::max(waterY - *lowest, 0.01f), 0.0f, 1.0f);
                color = depth <= 0 ? DirectX::XMFLOAT4{0.65f, 0.54f, 0.36f, 1.0f} :
                    DirectX::XMFLOAT4{0.10f, std::lerp(1.0f, 0.35f, t), 1.0f, 1.0f};
            }
            else
            {
                const float t = std::clamp((y - *lowest) / std::max(*highest - *lowest, 0.01f), 0.0f, 1.0f);
                color = {std::lerp(0.15f, 1.0f, t), std::lerp(0.6f, 0.38f, t), std::lerp(1.0f, 0.1f, t), 1.0f};
            }
            addLine(world(x * spacing, a, z * spacing), world(nextX * spacing, b, nextZ * spacing), color);
        };
        for (unsigned z = 0;; z = std::min(z + stride, nz))
        {
            for (unsigned x = 0;; x = std::min(x + stride, nx))
            {
                if (x < nx) segment(x, z, std::min(x + stride, nx), z);
                if (z < nz) segment(x, z, x, std::min(z + stride, nz));
                if (x == nx) break;
            }
            if (z == nz) break;
        }
    }

    void StageWater::SetBoundaryVelocityDebug(RtPbrSurvey::SceneRenderer& renderer, bool enabled)
    {
        using namespace DirectX;
        size_t used = 0;
        const auto line = [&](FXMVECTOR from, FXMVECTOR to)
        {
            RtPbrSurvey::DebugLineDesc desc;
            XMStoreFloat3(&desc.start, from);
            XMStoreFloat3(&desc.end, to);
            desc.color = {1.0f, 0.75f, 0.15f, 1.0f};
            desc.depthMode = RtPbrSurvey::DebugLineDepthMode::Overlay;
            if (used < m_boundaryVelocityLines.size() && renderer.UpdateDebugLine(m_boundaryVelocityLines[used], desc))
            {
                ++used;
                return;
            }
            const auto handle = renderer.AddDebugLine(desc);
            if (handle == RtPbrSurvey::kInvalidDebugLineHandle) return;
            if (used == m_boundaryVelocityLines.size()) m_boundaryVelocityLines.push_back(handle);
            else m_boundaryVelocityLines[used] = handle;
            ++used;
        };
        const auto motion = enabled && m_fluid && !m_suspended ? m_fluid->LastMovingBoundary() : std::nullopt;
        if (motion)
        {
            const auto vector = [](const std::array<float, 3>& value)
            { return XMVectorSet(value[0], value[1], value[2], 0.0f); };
            const auto rotation = XMVectorSet(motion->rotation[0], motion->rotation[1], motion->rotation[2], motion->rotation[3]);
            const auto center = vector(motion->center);
            const auto com = vector(motion->centerOfMass);
            const auto linear = vector(motion->linearVelocity);
            const auto angular = vector(motion->angularVelocity);
            const auto origin = XMVectorSet(float(m_origin[0]), float(m_origin[1]), float(m_origin[2]), 0.0f);
            const auto& settings = m_fluid->Settings();
            const auto& extent = settings.obstacle.extent;
            const float waterY = m_initialLevel - float(m_origin[1]);
            for (unsigned axis = 0; axis < 3; ++axis)
            {
                const unsigned u = (axis + 1) % 3, v = (axis + 2) % 3;
                for (float sign : {-1.0f, 1.0f})
                {
                    std::array<float, 3> localNormal{}, localSide{};
                    localNormal[axis] = sign;
                    localSide[u] = 1.0f;
                    const auto normal = XMVector3Rotate(vector(localNormal), rotation);
                    const auto side = XMVector3Rotate(vector(localSide), rotation);
                    for (float a : {-0.5f, 0.5f})
                    {
                        for (float b : {-0.5f, 0.5f})
                        {
                            std::array<float, 3> local{};
                            local[axis] = sign * extent[axis];
                            local[u] = a * extent[u];
                            local[v] = b * extent[v];
                            const auto point = center + XMVector3Rotate(vector(local), rotation);
                            const float y = XMVectorGetY(point);
                            if (y > waterY) continue;
                            const float gx = XMVectorGetX(point) / settings.cellSpacing;
                            const float gz = XMVectorGetZ(point) / settings.cellSpacing;
                            const auto nx = settings.cells[0], nz = settings.cells[2];
                            if (gx < 0 || gz < 0 || gx > nx || gz > nz) continue;
                            const auto ix = std::min(static_cast<unsigned>(gx), nx - 1);
                            const auto iz = std::min(static_cast<unsigned>(gz), nz - 1);
                            const size_t i = size_t(iz) * (nx + 1) + ix;
                            const float bed = std::lerp(
                                std::lerp(m_bedHeights[i], m_bedHeights[i + 1], gx - ix),
                                std::lerp(m_bedHeights[i + nx + 1], m_bedHeights[i + nx + 2], gx - ix), gz - iz);
                            if (y <= bed) continue;

                            const auto velocity = linear + XMVector3Cross(angular, point - com);
                            const float speed = XMVectorGetX(XMVector3Dot(velocity, normal));
                            if (speed <= 0.05f) continue;
                            const float length = std::min(2.0f, speed * 0.35f);
                            const auto start = origin + point;
                            const auto tip = start + normal * length;
                            const auto head = tip - normal * (length * 0.28f);
                            line(start, tip);
                            line(tip, head + side * (length * 0.18f));
                            line(tip, head - side * (length * 0.18f));
                        }
                    }
                }
            }
        }
        while (m_boundaryVelocityLines.size() > used)
        {
            renderer.RemoveDebugLine(m_boundaryVelocityLines.back());
            m_boundaryVelocityLines.pop_back();
        }
    }

    std::optional<StageWater::PressureReaction> StageWater::LastPressureReaction() const noexcept
    {
        if (!m_fluid || m_suspended || !m_fluid->LastMovingBoundary()) return std::nullopt;
        using namespace DirectX;
        const auto& center = m_fluid->LastMovingBoundary()->centerOfMass;
        const auto vector = [](const std::array<float, 3>& value)
        { return XMVectorSet(value[0], value[1], value[2], 0.0f); };
        const auto com = vector(center);
        const float inverseStep = 1.0f / m_fluid->Settings().timeStep;
        const auto convert = [&](const RtFluid::PicPressureImpulse& impulse, XMFLOAT3& force, XMFLOAT3& torque)
        {
            const auto linear = vector(impulse.linear);
            XMStoreFloat3(&force, linear * inverseStep);
            XMStoreFloat3(&torque, (vector(impulse.angular) - XMVector3Cross(com, linear)) * inverseStep);
        };
        PressureReaction reaction{};
        reaction.origin = {float(m_origin[0]) + center[0], float(m_origin[1]) + center[1],
                           float(m_origin[2]) + center[2]};
        reaction.appliedScale = m_fluid->LastPressureScale();
        const auto& raw = m_fluid->LastRawPressure();
        reaction.maxAbsContactPressure = raw.maxAbsContactPressure;
        reaction.contactFaceSamples = raw.contactFaceSamples;
        const auto& cells = m_fluid->Settings().cells;
        if (raw.peakCell >= 1.0f && raw.peakCell <= m_fluid->Settings().CellCount())
        {
            const unsigned index = static_cast<unsigned>(raw.peakCell) - 1;
            reaction.peakCell = std::array{index % cells[0], (index / cells[0]) % cells[1],
                                           index / (cells[0] * cells[1])};
            reaction.peakSubstep = static_cast<unsigned>(raw.peakSubstep);
            reaction.peakNeighborKinds = static_cast<unsigned>(raw.peakNeighborKinds);
            reaction.peakConnectivity = static_cast<unsigned>(raw.peakConnectivity);
            reaction.peakSignedPressure = raw.peakSignedPressure;
            reaction.peakDiagonal = raw.peakDiagonal;
            reaction.peakDivergenceBefore = raw.peakDivergenceBefore;
            reaction.peakDivergenceAfter = raw.peakDivergenceAfter;
        }
        convert(raw, reaction.rawForce, reaction.rawTorque);
        convert(m_fluid->LastPressure(), reaction.appliedForce, reaction.appliedTorque);
        return reaction;
    }

    void StageWater::SetPressureReactionDebug(RtPbrSurvey::SceneRenderer& renderer, bool enabled)
    {
        using namespace DirectX;
        const auto reaction = enabled ? LastPressureReaction() : std::nullopt;
        const auto update = [&](size_t i, FXMVECTOR from, FXMVECTOR to, XMFLOAT4 color)
        {
            RtPbrSurvey::DebugLineDesc desc;
            XMStoreFloat3(&desc.start, from);
            XMStoreFloat3(&desc.end, to);
            desc.color = color;
            desc.depthMode = RtPbrSurvey::DebugLineDepthMode::Overlay;
            auto& handle = m_pressureReactionLines[i];
            if (!renderer.UpdateDebugLine(handle, desc)) handle = renderer.AddDebugLine(desc);
        };
        const auto arrow = [&](size_t first, const XMFLOAT3& force, XMFLOAT4 color, float sideShift)
        {
            const auto vector = XMLoadFloat3(&force);
            const float magnitude = XMVectorGetX(XMVector3Length(vector));
            if (magnitude > 1.0f)
            {
                const auto direction = vector / magnitude;
                const auto up = std::abs(XMVectorGetY(direction)) < 0.9f ?
                    XMVectorSet(0, 1, 0, 0) : XMVectorSet(0, 0, 1, 0);
                const auto side = XMVector3Normalize(XMVector3Cross(direction, up));
                const float length = std::min(4.0f, magnitude / 4000.0f);
                const auto start = XMLoadFloat3(&reaction->origin) + side * sideShift;
                const auto tip = start + direction * length;
                const auto head = tip - direction * (length * 0.24f);
                update(first, start, tip, color);
                update(first + 1, tip, head + side * (length * 0.14f), color);
                update(first + 2, tip, head - side * (length * 0.14f), color);
                return;
            }
            for (size_t i = first; i < first + 3; ++i)
            {
                if (m_pressureReactionLines[i]) renderer.RemoveDebugLine(m_pressureReactionLines[i]);
                m_pressureReactionLines[i] = 0;
            }
        };
        if (reaction)
        {
            arrow(0, reaction->rawForce, {1.0f, 0.35f, 0.75f, 1.0f}, -0.18f);
            arrow(3, reaction->appliedForce, {0.2f, 1.0f, 1.0f, 1.0f}, 0.18f);
            return;
        }
        for (auto& handle : m_pressureReactionLines)
        {
            if (handle) renderer.RemoveDebugLine(handle);
            handle = 0;
        }
    }

    void StageWater::Stop(RtPbrSurvey::SceneRenderer& renderer)
    {
        if (!m_fluid)
            return;
        auto& engine = renderer.EngineForDebugTools();
        SetPressureReactionDebug(renderer, false);
        SetBoundaryVelocityDebug(renderer, false);
        SetBedDebug(renderer, BedView::Off, false);
        m_bedHeights.clear();
        engine.SetWaterSurfaceEnabled(false);
        engine.SetWaterEffects(true, false);
        engine.SetFluidDebugGlyphs({}, true);
        engine.SetFluidGpuProducers({}, {});
        engine.SetParticleGpuProducer({});
        renderer.SetParticleSystem({});
        renderer.SetRenderingPath(m_previous);
        (void)m_fluid->Synchronize();
        m_fluid.reset();
    }

    void StageWater::UpdateActivity(RtPbrSurvey::SceneRenderer& renderer, const Physics::Vec3& position)
    {
        if (!m_adaptive)
            return;

        const float dx = (std::max)({m_wetMin[0] - position.x, position.x - m_wetMax[0], 0.0f});
        const float dz = (std::max)({m_wetMin[1] - position.z, position.z - m_wetMax[1], 0.0f});
        const float distance = std::hypot(dx, dz);
        const float wakeDistance = m_hullReach + 0.8f;
        if (m_suspended)
        {
            if (distance <= wakeDistance)
            {
                m_suspended = false;
                m_changed = true;
                m_outsideTicks = 0;
                ++m_wakeCount;
                renderer.EngineForDebugTools().SetWaterSurfaceEnabled(true);
            }
        }
        else
        {
            constexpr unsigned holdTicks = 30; // 0.5 s at the host's fixed tick
            m_outsideTicks = distance > wakeDistance + 0.5f ? m_outsideTicks + 1 : 0;
            if (m_outsideTicks >= holdTicks)
            {
                m_suspended = true;
                ++m_suspendCount;
                renderer.EngineForDebugTools().SetWaterSurfaceEnabled(false);
            }
        }
    }

    bool StageWater::Step(Physics::PhysicsWorld& world, std::uint32_t key, float seconds)
    {
        if (!m_fluid || m_failed || std::abs(seconds - FluidCoupling::FixedStep) > 1e-6f)
            return false;
        if (m_suspended)
        {
            ++m_inactiveTicks;
            m_lastPhase = m_wakeCount ? "sleep" : "standby";
            return false; // Let the host advance its ordinary Jolt step.
        }
        const JPH::BodyID body(key);
        // The solver validates the predicted oriented hull bounds and wall speed.
        // Coarse cells can produce force spikes near the sloped bed. Preserve track
        // traction while the pressure magnitude remains uncalibrated.
        constexpr PressureStepLimits stageFeedback{2.0f, 1.0f};
        HRESULT hr = m_fluid->Tick(world, body, false, stageFeedback, &m_hull);
        if (hr == S_OK)
        {
            ++m_bodyTicks;
            const auto& j = m_fluid->LastPressure().linear;
            const float force = std::hypot(j[0], j[1], j[2]) / seconds;
            m_peakForce = (std::max)(m_peakForce, force);
            m_wetTicks += force >= 50.0f;
            m_lastPhase = force >= 50.0f ? "wet" : "hull";
        }
        else if (hr == E_INVALIDARG)
            hr = S_FALSE;
        if (hr == S_FALSE)
        {
            hr = m_fluid->TickTerrain(world);
            if (hr == S_OK)
            {
                ++m_fixedTicks;
                m_fixedAfterWet += m_wetTicks != 0;
                m_lastPhase = m_wetTicks ? "exit" : "approach";
            }
        }
        m_changed |= hr == S_OK;
        m_failed |= FAILED(hr);
        return hr == S_OK;
    }

    bool StageWater::Report(FILE* log)
    {
        if (!m_fluid || !log)
            return false;
        FluidWaterStats stats;
        const bool read = SUCCEEDED(m_fluid->ReadWaterStats(stats));
        const bool pass = read && !m_failed && stats.retained == stats.particles && m_fixedTicks > 0 &&
            m_wetTicks > 0 && m_fixedAfterWet > 0;
        std::fprintf(log, "[STAGE WATER] %s fixed=%u coupled=%u wet=%u afterWet=%u "
                          "peakForce=%.1f particles=%u/%u maxY=%.3f initialLevel=%.3f\n",
            pass ? "PASS" : "FAIL", m_fixedTicks, m_bodyTicks, m_wetTicks, m_fixedAfterWet,
            m_peakForce, stats.retained, stats.particles, stats.highestY + m_origin[1], m_initialLevel);
        if (m_adaptive)
            std::fprintf(log, "[PIC ACTIVITY] skips=%u wake=%u suspend=%u\n",
                m_inactiveTicks, m_wakeCount, m_suspendCount);
        std::fflush(log);
        return pass;
    }
}
