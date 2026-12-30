#pragma once

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Tank::Map
{
    struct RiverControlPoint
    {
        std::array<float, 2> centerXZ{};
        float halfWidth = 1.0f;
        bool operator==(const RiverControlPoint&) const = default;
    };

    struct RiverSample
    {
        std::array<float, 2> centerXZ{};
        float halfWidth = 0.0f;
        float distanceAlong = 0.0f;
    };

    struct RiverLocation
    {
        std::array<float, 2> tangentXZ{};
        float distanceAlong = 0.0f;
        float signedAcross = 0.0f;
        float distanceToCenterline = 0.0f;
        float halfWidth = 0.0f;
        bool IsInside() const { return distanceToCenterline <= halfWidth; }
    };

    inline constexpr unsigned MaxRiverControlPoints = 32;
    inline constexpr unsigned MaxRiverSamples = 256;
    std::optional<std::vector<RiverSample>> SampleRiverSpline(
        std::span<const RiverControlPoint> points, float chordErrorMeters = 0.05f);
    std::optional<RiverLocation> LocateOnRiver(
        std::span<const RiverSample> samples, const std::array<float, 2>& positionXZ);
}
