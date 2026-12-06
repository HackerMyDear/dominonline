#pragma once

#include "DominoBoard.h"
#include "Math/RandomStream.h"
#include "Misc/Optional.h"

enum class EDominoVariant : uint8
{
	Draw,
	Block,
	AllFives,
	Chaos
};

/** Chaos cafe: every hand draws one surprise rule. */
enum class EDominoChaosRule : uint8
{
	None,
	FivesFever,    // open ends that sum to a multiple of five score, like All Fives
	ThreesFever,   // open ends that sum to a multiple of three score
	PeekMarket,    // the next market tile is shown face up
	DoubleBonus,   // every double placed scores +10 at once
	ClosedMarket,  // no market this hand: pass instead of drawing
	DoubleStakes,  // the hand's points count twice
	ShortHand,     // five tiles each instead of seven
	Blitz,         // the player has 5 seconds per turn (timed by the widget)
	Count
};

struct FDominoVariantMove
{
	int32 HandIndex = INDEX_NONE;
	EDominoBoardSide Side = EDominoBoardSide::Left;
};

/** A seeded double-six match for exactly two seats. The caller owns timing and presentation. */
class DOMINONLINE_API FDominoVariantRules
{
public:
	FDominoVariantRules(EDominoVariant InMode, int32 Seed);

	bool StartNextHand();
	bool Play(int32 Seat, int32 HandIndex, EDominoBoardSide Side);
	bool DrawUntilPlayable(int32 Seat);
	bool Pass(int32 Seat);

	bool CanPlay(int32 Seat, int32 HandIndex, EDominoBoardSide Side) const;
	bool HasMove(int32 Seat) const;
	bool CanDraw(int32 Seat) const;
	bool CanPass(int32 Seat) const;
	TOptional<FDominoVariantMove> ChooseMove(int32 Seat) const;

	EDominoVariant GetMode() const { return Mode; }
	const FDominoBoard& GetBoard() const { return Board; }
	const TArray<FDominoTile>& GetHand(int32 Seat) const { return Hands[Seat]; }
	int32 GetScore(int32 Seat) const { return Scores[Seat]; }
	int32 GetTarget() const { return Mode == EDominoVariant::AllFives ? 150 : 101; }
	int32 GetMarketCount() const { return Mode == EDominoVariant::Block || ChaosRule == EDominoChaosRule::ClosedMarket ? 0 : Stock.Num(); }
	EDominoChaosRule GetChaosRule() const { return ChaosRule; }
	bool ScoresFives() const { return Mode == EDominoVariant::AllFives || ChaosRule == EDominoChaosRule::FivesFever; }
	bool ScoresEnds() const { return ScoresFives() || ChaosRule == EDominoChaosRule::ThreesFever; }
	/** The tile the next draw takes, when the hand's rule shows it. */
	TOptional<FDominoTile> GetPeekTile() const
	{ return ChaosRule == EDominoChaosRule::PeekMarket && GetMarketCount() > 0 ? TOptional<FDominoTile>(Stock.Last()) : TOptional<FDominoTile>(); }
	int32 GetTurn() const { return Turn; }
	bool IsHandOver() const { return bHandOver; }
	bool WasBlocked() const { return bBlocked; }
	int32 GetHandWinner() const { return HandWinner; }
	int32 GetMatchWinner() const { return MatchWinner; }
	int32 GetLastMovePoints() const { return LastMovePoints; }
	int32 GetLastHandPoints() const { return LastHandPoints; }

private:
	friend struct FDominoVariantRulesTestAccess;

	void SelectOpening();
	bool IsTurn(int32 Seat) const;
	int32 PlacementPoints(const FDominoBoard& Position) const;
	int32 MovePoints(const FDominoBoard& Position, const FDominoTile& Tile) const;
	void FinishHand(int32 Winner, int32 OpponentPips, bool bInBlocked);
	void CheckMatchWinner(int32 Seat);

	EDominoVariant Mode;
	FRandomStream Random;
	FDominoBoard Board;
	TArray<FDominoTile> Hands[2];
	TArray<FDominoTile> Stock;
	int32 Scores[2] = {};
	int32 Turn = INDEX_NONE;
	int32 OpeningIndex = INDEX_NONE;
	int32 ConsecutivePasses = 0;
	int32 HandWinner = INDEX_NONE;
	int32 MatchWinner = INDEX_NONE;
	int32 LastMovePoints = 0;
	int32 LastHandPoints = 0;
	bool bHandOver = false;
	bool bBlocked = false;
	EDominoChaosRule ChaosRule = EDominoChaosRule::None;
};
