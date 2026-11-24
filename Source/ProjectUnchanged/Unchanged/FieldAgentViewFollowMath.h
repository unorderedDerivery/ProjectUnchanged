#pragma once

#include <algorithm>
#include <cmath>

// Shared by the animation proxy and the offline control/preview checks.
// Degrees are UE view pitch: positive looks up, negative looks down.
namespace FieldAgentViewFollow
{
inline constexpr float PitchScale = 0.5f;
inline constexpr float MaxUp = 12.f;
inline constexpr float MaxDown = 16.f;
inline constexpr float NeckShare = 0.3f;
inline constexpr float FollowSpeed = 12.f;
inline constexpr float HairCounterPitch = 0.9f;

inline float TargetPitch(float ViewPitch, float Scale, float Up, float Down)
{
    if (!std::isfinite(ViewPitch) || !std::isfinite(Scale)
        || !std::isfinite(Up) || !std::isfinite(Down)) return 0.f;
    float SignedPitch = std::fmod(ViewPitch, 360.f);
    if (SignedPitch > 180.f) SignedPitch -= 360.f;
    if (SignedPitch < -180.f) SignedPitch += 360.f;
    return std::clamp(SignedPitch * std::clamp(Scale, 0.f, 1.f),
        -std::clamp(Down, 0.f, 45.f), std::clamp(Up, 0.f, 45.f));
}

inline float Follow(float Current, float Target, float Seconds, float Speed)
{
    if (!std::isfinite(Current)) Current = 0.f;
    if (!std::isfinite(Target)) Target = 0.f;
    if (!std::isfinite(Seconds) || Seconds <= 0.f) return Current;
    if (!std::isfinite(Speed) || Speed <= 0.f) return Target;
    const float Alpha = -std::expm1(-Speed * Seconds);
    return Current + (Target - Current) * Alpha;
}
}
