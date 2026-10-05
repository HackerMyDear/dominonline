#pragma once

// Presentation timing shared by the V2 server continuation and local effects.
namespace DominoPresentationTiming
{
inline constexpr float ResultHold = 1.8f;
inline constexpr float Shuffle = 2.2f;
inline constexpr float Transition = ResultHold + Shuffle;
inline constexpr float TileRelease = .42f;
inline constexpr float TileLanding = .65f;
}
