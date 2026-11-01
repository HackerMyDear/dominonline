// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"
#include "Math/RandomStream.h"

enum class EDominoOfflineBotDifficulty : uint8
{
	Easy,
	Medium,
	Hard,
};

/** Public-only context supplied to an offline practice bot. No opponent hands exist in this API. */
struct DOMINONLINE_API FDominoOfflineBotContext
{
	int32 ActingSeat = INDEX_NONE;
	TArray<int32> PublicHandCounts;
	int32 RequiredOpeningDoubleId = INDEX_NONE;
	/** Per seat, bit N is set once that seat publicly passed with pip N open. */
	TArray<uint8> PublicPassedPipMasks;
};

/** How a practice bot weighs its options; the computer levels are built from these. */
struct DOMINONLINE_API FDominoOfflineBotProfile
{
	/** Chance of ignoring the scores and playing any legal tile. */
	float BlunderChance = 0.f;
	bool bWeighPips = true;
	bool bWeighFlexibility = true;
	bool bWeighPartner = true;
	/** Bonus for shedding a double, which can only follow one pip. */
	int32 DoubleBonus = 0;
	/** Penalty per estimated chance that an opponent can follow an open end. */
	int32 EndpointRiskWeight = 0;
	/** Bonus per open end an opponent is publicly known to lack. */
	int32 PassMemoryWeight = 0;

	static FDominoOfflineBotProfile ForDifficulty(EDominoOfflineBotDifficulty Difficulty);
	/** Level 1 plays any legal tile; level 7 counts tiles and remembers every pass. */
	static FDominoOfflineBotProfile ForLevel(int32 Level);
};

struct DOMINONLINE_API FDominoOfflineBotChoice
{
	bool bHasMove = false;
	int32 HandTileIndex = INDEX_NONE;
	EDominoBoardSide Side = EDominoBoardSide::Left;
	int32 EvaluatedOptionCount = 0;
	int32 BestScore = 0;
};

/** Small bounded selector for computer-controlled seats in explicit offline practice only. */
struct DOMINONLINE_API FDominoOfflineBotRules
{
	static FDominoOfflineBotChoice ChooseMove(
		const FDominoBoard& Board,
		const TArray<FDominoTile>& OwnHand,
		const FDominoOfflineBotContext& PublicContext,
		EDominoOfflineBotDifficulty Difficulty,
		const FRandomStream& RandomStream);
	static FDominoOfflineBotChoice ChooseMove(
		const FDominoBoard& Board,
		const TArray<FDominoTile>& OwnHand,
		const FDominoOfflineBotContext& PublicContext,
		const FDominoOfflineBotProfile& Profile,
		const FRandomStream& RandomStream);
};
