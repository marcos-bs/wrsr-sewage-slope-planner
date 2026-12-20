#include "profile.h"

#include <cmath>

namespace esgoto {
namespace {

constexpr float kLimitMargin = 1e-3f;   // no limite exato, não promete que passa
constexpr float kMinDistance = 1e-3f;

}  // namespace

bool flows(float outHeight, float inHeight, const SlopeRule& rule)
{
    return outHeight - inHeight + rule.maxRise > kLimitMargin;
}

Profile makeProfile(const std::vector<Vec3>& points)
{
    Profile out;
    for (const Vec3& p : points)
        if (!isFinite(p)) return out;

    float dist = 0, steepest = 0;
    for (size_t i = 1; i < points.size(); ++i) {
        const Vec3 &a = points[i - 1], &b = points[i];
        const float d = std::hypot(b.x - a.x, b.z - a.z);
        if (d < kMinDistance) continue;
        const float slope = (b.y - a.y) / d;
        if (slope > steepest) { steepest = slope; out.steepest = static_cast<int>(out.segments.size()); }
        out.segments.push_back({dist, dist + d, a.y, b.y});
        dist += d;
    }
    out.length = dist;
    if (!out.segments.empty()) out.slope = (points.back().y - points.front().y) / dist;
    return out;
}

}  // namespace esgoto
