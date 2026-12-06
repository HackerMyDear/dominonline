#include "DominoVariantRules.h"
#include "DominoSet.h"

namespace
{
	int32 VariantPipTotal(const TArray<FDominoTile>& Hand)
	{
		int32 Total = 0;
		for (const FDominoTile& Tile : Hand) Total += Tile.GetTotalPips();
		return Total;
	}
}

FDominoVariantRules::FDominoVariantRules(EDominoVariant InMode, int32 Seed)
	: Mode(InMode), Random(Seed)
{
}

bool FDominoVariantRules::StartNextHand()
{
	if (MatchWinner != INDEX_NONE || (Turn != INDEX_NONE && !bHandOver)) return false;

	Board = FDominoBoard{};
	if (Mode == EDominoVariant::Chaos)
	{
		// Never the same surprise twice in a row.
		const EDominoChaosRule Previous = ChaosRule;
		do ChaosRule = EDominoChaosRule(Random.RandRange(1, int32(EDominoChaosRule::Count) - 1));
		while (ChaosRule == Previous);
	}
	const int32 HandSize = ChaosRule == EDominoChaosRule::ShortHand ? 5 : 7;
	Stock = FDominoSet::CreateStandardSet();
	for (int32 Index = Stock.Num() - 1; Index > 0; --Index)
		Stock.Swap(Index, Random.RandRange(0, Index));
	for (auto& Hand : Hands)
	{
		Hand.Reset(HandSize);
		for (int32 Index = 0; Index < HandSize; ++Index) Hand.Add(Stock.Pop(EAllowShrinking::No));
	}

	ConsecutivePasses = 0;
	HandWinner = INDEX_NONE;
	LastMovePoints = 0;
	LastHandPoints = 0;
	bHandOver = false;
	bBlocked = false;
	SelectOpening();
	return true;
}

void FDominoVariantRules::SelectOpening()
{
	constexpr int32 PipRange = FDominoTile::MaxPipValue + 1;
	constexpr int32 DoublePriority = (2 * FDominoTile::MaxPipValue + 1) * PipRange;
	int32 BestRank = INDEX_NONE;
	for (int32 Seat = 0; Seat < 2; ++Seat)
	{
		for (int32 Index = 0; Index < Hands[Seat].Num(); ++Index)
		{
			const FDominoTile& Tile = Hands[Seat][Index];
			const int32 Rank = (Tile.IsDouble() ? DoublePriority : 0)
				+ PipRange * Tile.GetTotalPips() + FMath::Max(Tile.Left, Tile.Right);
			if (Rank > BestRank)
			{
				BestRank = Rank;
				Turn = Seat;
				OpeningIndex = Index;
			}
		}
	}
}

bool FDominoVariantRules::IsTurn(int32 Seat) const
{
	return (Seat == 0 || Seat == 1) && Seat == Turn && !bHandOver && MatchWinner == INDEX_NONE;
}

bool FDominoVariantRules::CanPlay(int32 Seat, int32 HandIndex, EDominoBoardSide Side) const
{
	if (!IsTurn(Seat) || !Hands[Seat].IsValidIndex(HandIndex)
		|| (Side != EDominoBoardSide::Left && Side != EDominoBoardSide::Right)) return false;
	return Board.IsEmpty() ? HandIndex == OpeningIndex : Board.CanPlace(Hands[Seat][HandIndex], Side);
}

bool FDominoVariantRules::HasMove(int32 Seat) const
{
	return IsTurn(Seat) && Board.HasAnyLegalMove(Hands[Seat]);
}

bool FDominoVariantRules::CanDraw(int32 Seat) const
{
	return IsTurn(Seat) && GetMarketCount() > 0 && !HasMove(Seat);
}

bool FDominoVariantRules::CanPass(int32 Seat) const
{
	return IsTurn(Seat) && GetMarketCount() == 0 && !HasMove(Seat);
}

bool FDominoVariantRules::DrawUntilPlayable(int32 Seat)
{
	if (!CanDraw(Seat)) return false;
	do
	{
		Hands[Seat].Add(Stock.Pop(EAllowShrinking::No));
	}
	while (!Stock.IsEmpty() && !Board.HasAnyLegalMove(Hands[Seat]));
	return true;
}

bool FDominoVariantRules::Pass(int32 Seat)
{
	if (!CanPass(Seat)) return false;
	LastMovePoints = 0;
	++ConsecutivePasses;
	if (ConsecutivePasses == 2)
	{
		const int32 Pips0 = VariantPipTotal(Hands[0]);
		const int32 Pips1 = VariantPipTotal(Hands[1]);
		const int32 Winner = Pips0 == Pips1 ? INDEX_NONE : (Pips0 < Pips1 ? 0 : 1);
		FinishHand(Winner, FMath::Max(Pips0, Pips1), true);
	}
	else
	{
		Turn = 1 - Seat;
	}
	return true;
}

bool FDominoVariantRules::Play(int32 Seat, int32 HandIndex, EDominoBoardSide Side)
{
	if (!CanPlay(Seat, HandIndex, Side)) return false;
	const FDominoTile Tile = Hands[Seat][HandIndex];
	if (Board.IsEmpty()) Board.PlaceFirstTile(Tile);
	else Board.PlaceTile(Tile, Side);
	Hands[Seat].RemoveAt(HandIndex);
	ConsecutivePasses = 0;

	LastMovePoints = MovePoints(Board, Tile);
	Scores[Seat] += LastMovePoints;
	if (Hands[Seat].IsEmpty()) FinishHand(Seat, VariantPipTotal(Hands[1 - Seat]), false);
	else CheckMatchWinner(Seat);
	if (!bHandOver) Turn = 1 - Seat;
	return true;
}

int32 FDominoVariantRules::PlacementPoints(const FDominoBoard& Position) const
{
	if (!ScoresEnds() || Position.IsEmpty()) return 0;
	const auto& Tiles = Position.GetPlayedTiles();
	int32 Ends = Position.GetLeftOpenPip() + Position.GetRightOpenPip();
	// A lone tile already contributes both halves through the two open pips.
	if (Tiles.Num() > 1)
	{
		if (Tiles[0].PhysicalTile.IsDouble()) Ends += Position.GetLeftOpenPip();
		if (Tiles.Last().PhysicalTile.IsDouble()) Ends += Position.GetRightOpenPip();
	}
	return Ends % (ScoresFives() ? 5 : 3) == 0 ? Ends : 0;
}

int32 FDominoVariantRules::MovePoints(const FDominoBoard& Position, const FDominoTile& Tile) const
{
	return PlacementPoints(Position) + (ChaosRule == EDominoChaosRule::DoubleBonus && Tile.IsDouble() ? 10 : 0);
}

void FDominoVariantRules::FinishHand(int32 Winner, int32 OpponentPips, bool bInBlocked)
{
	bHandOver = true;
	bBlocked = bInBlocked;
	Turn = INDEX_NONE;
	HandWinner = Winner;
	if (Winner == INDEX_NONE) return;

	LastHandPoints = ScoresFives() ? ((OpponentPips + 2) / 5) * 5 : OpponentPips;
	if (ChaosRule == EDominoChaosRule::DoubleStakes) LastHandPoints *= 2;
	Scores[Winner] += LastHandPoints;
	CheckMatchWinner(Winner);
}

void FDominoVariantRules::CheckMatchWinner(int32 Seat)
{
	if (Scores[Seat] < GetTarget()) return;
	MatchWinner = Seat;
	bHandOver = true;
	Turn = INDEX_NONE;
}

TOptional<FDominoVariantMove> FDominoVariantRules::ChooseMove(int32 Seat) const
{
	TOptional<FDominoVariantMove> Best;
	if (!IsTurn(Seat)) return Best;
	if (Board.IsEmpty()) return FDominoVariantMove{OpeningIndex, EDominoBoardSide::Left};

	int32 BestPoints = INDEX_NONE;
	int32 BestWeight = INDEX_NONE;
	for (int32 Index = 0; Index < Hands[Seat].Num(); ++Index)
	{
		const FDominoTile& Tile = Hands[Seat][Index];
		for (EDominoBoardSide Side : Board.GetLegalPlacements(Tile))
		{
			int32 Points = 0;
			if (ScoresEnds() || ChaosRule == EDominoChaosRule::DoubleBonus)
			{
				FDominoBoard Candidate = Board;
				Candidate.PlaceTile(Tile, Side);
				Points = MovePoints(Candidate, Tile);
			}
			if (Points > BestPoints || (Points == BestPoints && Tile.GetTotalPips() > BestWeight))
			{
				Best = FDominoVariantMove{Index, Side};
				BestPoints = Points;
				BestWeight = Tile.GetTotalPips();
			}
		}
	}
	return Best;
}
