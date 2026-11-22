// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoOfflineBotRules.h"

namespace
{
	struct FBotOption
	{
	int32 HandTileIndex = INDEX_NONE;
	EDominoBoardSide Side = EDominoBoardSide::Left;
	int32 Score = 0;
	};

	bool IsKnownSeat(int32 Seat)
	{
		return Seat >= 0 && Seat < 4;
	}

	int32 CountOwnFlexibility(const FDominoBoard& Board, const TArray<FDominoTile>& Hand)
	{
		int32 Count = 0;
		for (const FDominoTile& Tile : Hand)
			if (Tile.IsValid() && (Board.CanPlace(Tile, EDominoBoardSide::Left) || Board.CanPlace(Tile, EDominoBoardSide::Right))) ++Count;
		return Count;
	}

	double EstimateOpponentEndpointRisk(
		int32 Pip,
		const FDominoBoard& PublicBoard,
		const TArray<FDominoTile>& OwnHand,
		const FDominoOfflineBotContext& Context)
	{
		if (!IsKnownSeat(Context.ActingSeat) || Context.PublicHandCounts.Num() != 4) return 0.0;
		int32 OpponentTiles = 0;
		for (int32 Seat : { (Context.ActingSeat + 1) % 4, (Context.ActingSeat + 3) % 4 })
			OpponentTiles += FMath::Clamp(Context.PublicHandCounts[Seat], 0, 7);
		if (OpponentTiles == 0) return 0.0;

		int32 UnseenPipTiles = 7; // Double-six set has 7 tiles containing each pip.
		for (int32 Index = 0; Index < PublicBoard.GetPlayedTileCount(); ++Index)
		{
			const FDominoTile& Tile = PublicBoard.GetPlayedTiles()[Index].PhysicalTile;
			if (Tile.Left == Pip || Tile.Right == Pip) --UnseenPipTiles;
		}
		for (const FDominoTile& Tile : OwnHand)
		{
			if (Tile.Left == Pip || Tile.Right == Pip) --UnseenPipTiles;
		}
		UnseenPipTiles = FMath::Max(0, UnseenPipTiles);
		const int32 UnseenTiles = FMath::Max(1, 28 - PublicBoard.GetPlayedTileCount() - OwnHand.Num());
		const double OneTileChance = FMath::Clamp(static_cast<double>(UnseenPipTiles) / UnseenTiles, 0.0, 1.0);
		return 1.0 - FMath::Pow(1.0 - OneTileChance, OpponentTiles);
	}

	int32 ScoreOption(
		const FDominoBoard& Board,
		const TArray<FDominoTile>& OwnHand,
		const FDominoOfflineBotContext& Context,
		const FDominoOfflineBotProfile& Profile,
		int32 TileIndex,
		EDominoBoardSide Side)
	{
		const FDominoTile& Tile = OwnHand[TileIndex];
		FDominoBoard ResultingBoard = Board;
		const FDominoBoardPlacementResult Placement = Board.IsEmpty()
			? ResultingBoard.PlaceFirstTile(Tile)
			: ResultingBoard.PlaceTile(Tile, Side);
		if (!Placement.IsSuccess()) return MIN_int32;

		TArray<FDominoTile> RemainingHand = OwnHand;
		RemainingHand.RemoveAt(TileIndex);
		int32 Score = 0;
		if (Profile.bWeighPips) Score += (Tile.Left + Tile.Right) * 4;
		if (Profile.bWeighFlexibility) Score += CountOwnFlexibility(ResultingBoard, RemainingHand) * 3;
		const int32 PartnerSeat = IsKnownSeat(Context.ActingSeat) ? (Context.ActingSeat + 2) % 4 : INDEX_NONE;
		const bool bDistinctEnds = !ResultingBoard.IsEmpty() && ResultingBoard.GetLeftOpenPip() != ResultingBoard.GetRightOpenPip();
		if (Profile.bWeighPartner)
		{
			const int32 PartnerCount = Context.PublicHandCounts.IsValidIndex(PartnerSeat)
				? FMath::Clamp(Context.PublicHandCounts[PartnerSeat], 0, 7) : 7;
			// When the partner is close to emptying, preserve a more flexible public
			// board shape; their private tiles are never inspected.
			Score += (7 - PartnerCount) * (bDistinctEnds ? 2 : -1);
		}
		if (Tile.Left == Tile.Right) Score += Profile.DoubleBonus;
		if (ResultingBoard.IsEmpty()) return Score;
		const int32 Ends[2] = {ResultingBoard.GetLeftOpenPip(), ResultingBoard.GetRightOpenPip()};
		if (Profile.EndpointRiskWeight > 0)
		{
			const double Risk = EstimateOpponentEndpointRisk(Ends[0], ResultingBoard, RemainingHand, Context)
				+ EstimateOpponentEndpointRisk(Ends[1], ResultingBoard, RemainingHand, Context);
			Score -= FMath::RoundToInt(Risk * Profile.EndpointRiskWeight);
		}
		if (Profile.PassMemoryWeight > 0 && IsKnownSeat(Context.ActingSeat) && Context.PublicPassedPipMasks.Num() == 4)
		{
			// A seat that passed on a pip cannot follow it later in the same hand.
			// Leave such ends to the opponents and keep them away from the partner.
			// Avoid double-counting when both open ends share the same pip.
			const int32 EndCount = (Ends[0] == Ends[1]) ? 1 : 2;
			for (int32 EndIdx = 0; EndIdx < EndCount; ++EndIdx)
			{
				const int32 Pip = Ends[EndIdx];
				for (int32 Seat : { (Context.ActingSeat + 1) % 4, (Context.ActingSeat + 3) % 4 })
					if (Context.PublicPassedPipMasks[Seat] & (1 << Pip)) Score += Profile.PassMemoryWeight;
				if (Context.PublicPassedPipMasks[PartnerSeat] & (1 << Pip)) Score -= Profile.PassMemoryWeight / 2;
			}
		}
		return Score;
	}
}

FDominoOfflineBotProfile FDominoOfflineBotProfile::ForDifficulty(EDominoOfflineBotDifficulty Difficulty)
{
	FDominoOfflineBotProfile Profile;
	if (Difficulty == EDominoOfflineBotDifficulty::Easy) Profile.BlunderChance = 1.f;
	if (Difficulty == EDominoOfflineBotDifficulty::Hard) Profile.EndpointRiskWeight = 8;
	return Profile;
}

FDominoOfflineBotProfile FDominoOfflineBotProfile::ForLevel(int32 Level)
{
	FDominoOfflineBotProfile Profile;
	switch (FMath::Clamp(Level, 1, 7))
	{
	case 1: Profile.BlunderChance = 1.f; break;
	case 2: Profile.BlunderChance = .55f; Profile.bWeighFlexibility = false; Profile.bWeighPartner = false; break;
	case 3: Profile.BlunderChance = .30f; Profile.bWeighPartner = false; break;
	case 4: Profile.BlunderChance = .12f; break;
	case 5: Profile.BlunderChance = .04f; Profile.DoubleBonus = 6; break;
	case 6: Profile.DoubleBonus = 6; Profile.EndpointRiskWeight = 8; break;
	default: Profile.DoubleBonus = 6; Profile.EndpointRiskWeight = 12; Profile.PassMemoryWeight = 14; break;
	}
	return Profile;
}

FDominoOfflineBotChoice FDominoOfflineBotRules::ChooseMove(
	const FDominoBoard& Board,
	const TArray<FDominoTile>& OwnHand,
	const FDominoOfflineBotContext& PublicContext,
	EDominoOfflineBotDifficulty Difficulty,
	const FRandomStream& RandomStream)
{
	return ChooseMove(Board, OwnHand, PublicContext, FDominoOfflineBotProfile::ForDifficulty(Difficulty), RandomStream);
}

FDominoOfflineBotChoice FDominoOfflineBotRules::ChooseMove(
	const FDominoBoard& Board,
	const TArray<FDominoTile>& OwnHand,
	const FDominoOfflineBotContext& PublicContext,
	const FDominoOfflineBotProfile& Profile,
	const FRandomStream& RandomStream)
{
	FDominoOfflineBotChoice Result;
	TArray<FBotOption> Options;
	const bool bMandatoryOpen = Board.IsEmpty() && PublicContext.RequiredOpeningDoubleId != INDEX_NONE;
	for (int32 Index = 0; Index < OwnHand.Num(); ++Index)
	{
		const FDominoTile& Tile = OwnHand[Index];
		if (!Tile.IsValid()) continue;
		const int32 TileId = FMath::Min(Tile.Left, Tile.Right) * 7 + FMath::Max(Tile.Left, Tile.Right);
		if (bMandatoryOpen && TileId != PublicContext.RequiredOpeningDoubleId) continue;
		if (Board.IsEmpty())
		{
			Options.Add({Index, EDominoBoardSide::Left, 0});
			continue;
		}
		if (Board.CanPlace(Tile, EDominoBoardSide::Left)) Options.Add({Index, EDominoBoardSide::Left, 0});
		if (Board.CanPlace(Tile, EDominoBoardSide::Right)) Options.Add({Index, EDominoBoardSide::Right, 0});
	}
	Result.EvaluatedOptionCount = Options.Num();
	if (Options.IsEmpty()) return Result; // caller handles PASS through authoritative GameMode rules.

	// A certain blunder skips scoring and the extra roll, so a seed replays identically.
	const bool bAlwaysBlunder = Profile.BlunderChance >= 1.f;
	int32 BestScore = MIN_int32;
	TArray<int32> BestIndices;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		Options[Index].Score = bAlwaysBlunder ? 0
			: ScoreOption(Board, OwnHand, PublicContext, Profile, Options[Index].HandTileIndex, Options[Index].Side);
		if (Options[Index].Score > BestScore)
		{
			BestScore = Options[Index].Score;
			BestIndices.Reset();
			BestIndices.Add(Index);
		}
		else if (Options[Index].Score == BestScore)
		{
			BestIndices.Add(Index);
		}
	}
	const bool bBlunder = bAlwaysBlunder || (Profile.BlunderChance > 0.f && RandomStream.FRand() < Profile.BlunderChance);
	const int32 ChosenIndex = bBlunder
		? RandomStream.RandHelper(Options.Num())
		: BestIndices[RandomStream.RandHelper(BestIndices.Num())];
	Result.bHasMove = true;
	Result.HandTileIndex = Options[ChosenIndex].HandTileIndex;
	Result.Side = Options[ChosenIndex].Side;
	Result.BestScore = Options[ChosenIndex].Score;
	return Result;
}
