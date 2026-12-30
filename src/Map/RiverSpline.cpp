#include "Map/RiverSpline.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace Tank::Map
{
    namespace
    {
        using XZ = std::array<float, 2>;

        float Distance(const XZ& a, const XZ& b)
        {
            return std::hypot(a[0] - b[0], a[1] - b[1]);
        }

        XZ Interpolate(const XZ& a, const XZ& b, float t)
        {
            return {std::lerp(a[0], b[0], t), std::lerp(a[1], b[1], t)};
        }

        bool ValidPosition(const XZ& position)
        {
            return std::abs(position[0]) <= 100000.0f && std::abs(position[1]) <= 100000.0f;
        }

        class RiverSpan
        {
        public:
            RiverSpan(std::span<const RiverControlPoint> points, size_t index)
                : a(points[index].centerXZ), b(points[index + 1].centerXZ),
                  p(index == 0 ? XZ{2.0f * a[0] - b[0], 2.0f * a[1] - b[1]} : points[index - 1].centerXZ),
                  q(index + 2 == points.size() ? XZ{2.0f * b[0] - a[0], 2.0f * b[1] - a[1]} :
                      points[index + 2].centerXZ),
                  before(std::sqrt(Distance(p, a))), length(std::sqrt(Distance(a, b))),
                  after(std::sqrt(Distance(b, q)))
            {
            }

            XZ Evaluate(float t) const
            {
                const float offset = t * length;
                const auto left = Interpolate(p, a, 1.0f + offset / before);
                const auto middle = Interpolate(a, b, t);
                const auto right = Interpolate(b, q, (offset - length) / after);
                const auto first = Interpolate(left, middle, (before + offset) / (before + length));
                const auto second = Interpolate(middle, right, offset / (length + after));
                return Interpolate(first, second, t);
            }

        private:
            XZ a, b, p, q;
            float before, length, after;
        };
    }

    std::optional<std::vector<RiverSample>> SampleRiverSpline(
        std::span<const RiverControlPoint> points, float chordErrorMeters)
    {
        if (points.size() < 2 || points.size() > MaxRiverControlPoints ||
            !std::isfinite(chordErrorMeters) || chordErrorMeters <= 0.0f) return std::nullopt;
        for (size_t i = 0; i < points.size(); ++i)
        {
            const auto& point = points[i];
            if (!ValidPosition(point.centerXZ) || !(point.halfWidth > 0.0f && point.halfWidth <= 100000.0f) ||
                (i > 0 && Distance(points[i - 1].centerXZ, point.centerXZ) < 0.001f))
                return std::nullopt;
        }

        std::vector<RiverSample> samples{{points.front().centerXZ, points.front().halfWidth, 0.0f}};
        for (size_t i = 0; i + 1 < points.size(); ++i)
        {
            const RiverSpan curve(points, i);
            const auto appendSpan = [&](const auto& append, float start, float end,
                const XZ& a, const XZ& b, int depth) -> bool
            {
                for (float fraction : {0.25f, 0.5f, 0.75f})
                {
                    if (Distance(curve.Evaluate(std::lerp(start, end, fraction)), Interpolate(a, b, fraction)) <=
                        chordErrorMeters) continue;
                    if (depth == 8) return false;
                    const float mid = std::midpoint(start, end);
                    const auto middle = curve.Evaluate(mid);
                    return append(append, start, mid, a, middle, depth + 1) &&
                        append(append, mid, end, middle, b, depth + 1);
                }
                const float segmentLength = Distance(samples.back().centerXZ, b);
                if (samples.size() >= MaxRiverSamples || segmentLength <= 0.0f) return false;
                const float along = samples.back().distanceAlong + segmentLength;
                samples.push_back({b, std::lerp(points[i].halfWidth, points[i + 1].halfWidth, end), along});
                return true;
            };
            if (!appendSpan(appendSpan, 0.0f, 1.0f, points[i].centerXZ, points[i + 1].centerXZ, 0))
                return std::nullopt;
        }
        return samples;
    }

    std::optional<RiverLocation> LocateOnRiver(
        std::span<const RiverSample> samples, const std::array<float, 2>& positionXZ)
    {
        if (!ValidPosition(positionXZ)) return std::nullopt;
        std::optional<RiverLocation> result;
        float closest = std::numeric_limits<float>::infinity();
        for (size_t i = 1; i < samples.size(); ++i)
        {
            const auto& a = samples[i - 1];
            const auto& b = samples[i];
            const float length = Distance(a.centerXZ, b.centerXZ);
            if (!(length > 0.0f) || !std::isfinite(length)) continue;
            const XZ tangent{(b.centerXZ[0] - a.centerXZ[0]) / length, (b.centerXZ[1] - a.centerXZ[1]) / length};
            const XZ offset{positionXZ[0] - a.centerXZ[0], positionXZ[1] - a.centerXZ[1]};
            const float along = std::clamp(offset[0] * tangent[0] + offset[1] * tangent[1], 0.0f, length);
            const float distance = std::hypot(offset[0] - tangent[0] * along, offset[1] - tangent[1] * along);
            if (distance >= closest) continue;
            closest = distance;
            result = RiverLocation{tangent, std::lerp(a.distanceAlong, b.distanceAlong, along / length),
                tangent[0] * offset[1] - tangent[1] * offset[0], distance,
                std::lerp(a.halfWidth, b.halfWidth, along / length)};
        }
        return result;
    }
}
