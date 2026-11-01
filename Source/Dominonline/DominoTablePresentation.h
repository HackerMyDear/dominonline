#pragma once

#include "CoreMinimal.h"

// Shared centimetre-scale presentation values; no logical board/rule changes.
namespace DominoTablePresentation
{
inline constexpr float SizeScale = .96f;
inline constexpr float PlacedTileScale = 2.f * SizeScale;
inline const FVector TableScale(SizeScale, 1.3f * SizeScale, 1.f);
inline constexpr float SeatX = 56.f * SizeScale + 32.f;
inline constexpr float SeatY = 56.f * 1.3f * SizeScale + 32.f;
}
