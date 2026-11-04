#pragma once

#include "CoreMinimal.h"

/** Three short tips shown during the player's first computer match, until seen once or dismissed. */
enum class EDominoCoachStep : uint8
{
	None,
	ChooseTile,
	PlaceTile,
	WellDone,
	Finished,
};

struct FDominoCoachInput
{
	/** A computer match the player has not finished the tips in. */
	bool bEligible = false;
	bool bMyMove = false;
	bool bTileSelected = false;
	/** A tile landed on the table since the PlaceTile tip appeared. */
	bool bPlacedOwnTile = false;
	double SecondsInStep = 0.0;
};

namespace DominoOnboarding
{
	constexpr double WellDoneSeconds = 6.0;
	DOMINONLINE_API EDominoCoachStep Next(EDominoCoachStep Step, const FDominoCoachInput& Input);
	DOMINONLINE_API bool IsVisible(EDominoCoachStep Step, const FDominoCoachInput& Input);
	/** Authored English text for the tip, or empty. */
	DOMINONLINE_API const TCHAR* Message(EDominoCoachStep Step);
	DOMINONLINE_API bool IsDone(const FString& Path);
	DOMINONLINE_API void MarkDone(const FString& Path);
}
