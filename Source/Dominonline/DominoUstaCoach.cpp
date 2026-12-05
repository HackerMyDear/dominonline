#include "DominoUstaCoach.h"

#include "DominoComputerLevels.h"
#include "DominoText.h"
#include "Math/RandomStream.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* UstaSection = TEXT("Dominonline.Usta");
	constexpr int32 SixSixId = 6 * 7 + 6;
	constexpr int32 FivesWeight = 10;

	int32 TileId(const FDominoTile& Tile) { return FMath::Min(Tile.Left, Tile.Right) * 7 + FMath::Max(Tile.Left, Tile.Right); }
	bool HasPip(const FDominoTile& Tile, int32 Pip) { return Tile.Left == Pip || Tile.Right == Pip; }
	int32 SeatCount(EDominoUstaMode Mode) { return Mode == EDominoUstaMode::KlassikPairs ? 4 : 2; }
	int32 Team(EDominoUstaMode Mode, int32 Seat) { return Mode == EDominoUstaMode::KlassikPairs ? Seat % 2 : Seat; }

	TArray<int32> Opponents(const FDominoOfflineBotContext& Context)
	{
		const int32 Seat = Context.ActingSeat;
		if (Context.PublicHandCounts.Num() == 4) return { (Seat + 1) % 4, (Seat + 3) % 4 };
		if (Context.PublicHandCounts.Num() == 2) return { 1 - FMath::Clamp(Seat, 0, 1) };
		return {};
	}

	int32 PartnerOf(const FDominoOfflineBotContext& Context)
	{
		return Context.PublicHandCounts.Num() == 4 && Context.ActingSeat >= 0 && Context.ActingSeat < 4 ? (Context.ActingSeat + 2) % 4 : INDEX_NONE;
	}

	/** Same estimate as the Legend computer: chance that the opponents still hold a tile with this pip. */
	double EndRisk(int32 Pip, const FDominoBoard& Board, const TArray<FDominoTile>& Remaining, const FDominoOfflineBotContext& Context)
	{
		const TArray<int32> Opps = Opponents(Context);
		if (Opps.IsEmpty() || Context.ActingSeat < 0) return 0.0;
		const int32 PerSeatCap = Context.PublicHandCounts.Num() == 4 ? 7 : 21;
		int32 OpponentTiles = 0;
		for (const int32 Seat : Opps) OpponentTiles += FMath::Clamp(Context.PublicHandCounts[Seat], 0, PerSeatCap);
		if (OpponentTiles == 0) return 0.0;
		int32 UnseenPipTiles = 7;
		for (const FDominoBoardTile& Played : Board.GetPlayedTiles()) if (HasPip(Played.PhysicalTile, Pip)) --UnseenPipTiles;
		for (const FDominoTile& Tile : Remaining) if (HasPip(Tile, Pip)) --UnseenPipTiles;
		UnseenPipTiles = FMath::Max(0, UnseenPipTiles);
		const int32 Unseen = FMath::Max(1, 28 - Board.GetPlayedTileCount() - Remaining.Num());
		const double One = FMath::Clamp(static_cast<double>(UnseenPipTiles) / Unseen, 0.0, 1.0);
		return 1.0 - FMath::Pow(1.0 - One, OpponentTiles);
	}

	bool Score(const FDominoBoard& Board, const TArray<FDominoTile>& Hand, const FDominoOfflineBotContext& Context,
		EDominoUstaMode Mode, int32 TileIndex, EDominoBoardSide Side, FDominoUstaOption& Out)
	{
		const FDominoOfflineBotProfile Profile = DominoUsta::MasterProfile();
		const FDominoTile& Tile = Hand[TileIndex];
		FDominoBoard After = Board;
		const FDominoBoardPlacementResult Placement = Board.IsEmpty() ? After.PlaceFirstTile(Tile) : After.PlaceTile(Tile, Side);
		if (!Placement.IsSuccess()) return false;
		TArray<FDominoTile> Remaining = Hand;
		Remaining.RemoveAt(TileIndex);

		FDominoUstaScore& S = Out.Score;
		S = FDominoUstaScore();
		S.Pips = (Tile.Left + Tile.Right) * 4;
		for (const FDominoTile& Other : Remaining)
			if (Other.IsValid() && (After.CanPlace(Other, EDominoBoardSide::Left) || After.CanPlace(Other, EDominoBoardSide::Right))) ++S.PlayableLeft;
		S.Flex = S.PlayableLeft * 3;
		const int32 Partner = PartnerOf(Context);
		const bool bDistinctEnds = After.GetLeftOpenPip() != After.GetRightOpenPip();
		if (Partner != INDEX_NONE)
			S.Partner = (7 - FMath::Clamp(Context.PublicHandCounts[Partner], 0, 7)) * (bDistinctEnds ? 2 : -1);
		if (Tile.IsDouble()) S.Double = Profile.DoubleBonus;
		const int32 Ends[2] = { After.GetLeftOpenPip(), After.GetRightOpenPip() };
		const double Risk = EndRisk(Ends[0], After, Remaining, Context) + EndRisk(Ends[1], After, Remaining, Context);
		S.Risk = -FMath::RoundToInt(Risk * Profile.EndpointRiskWeight);
		if (Context.PublicPassedPipMasks.Num() == Context.PublicHandCounts.Num() && Context.ActingSeat >= 0)
		{
			const int32 EndCount = Ends[0] == Ends[1] ? 1 : 2;
			for (int32 EndIndex = 0; EndIndex < EndCount; ++EndIndex)
			{
				const int32 Bit = 1 << Ends[EndIndex];
				for (const int32 Seat : Opponents(Context)) if (Context.PublicPassedPipMasks[Seat] & Bit) S.PassMemory += Profile.PassMemoryWeight;
				if (Partner != INDEX_NONE && (Context.PublicPassedPipMasks[Partner] & Bit)) S.PartnerPass -= Profile.PassMemoryWeight / 2;
			}
		}
		if (Mode == EDominoUstaMode::Besler)
		{
			S.FivesPoints = DominoUsta::FivesPoints(After);
			S.Fives = S.FivesPoints * FivesWeight;
		}
		S.bDomino = Remaining.IsEmpty();
		S.Total = S.Pips + S.Flex + S.Partner + S.Double + S.Risk + S.PassMemory + S.PartnerPass + S.Fives;
		Out.HandIndex = TileIndex;
		Out.Side = Side;
		Out.Tile = Tile;
		Out.LeftAfter = Ends[0];
		Out.RightAfter = Ends[1];
		return true;
	}

	int32 PipTotal(const TArray<FDominoTile>& Hand)
	{
		int32 Total = 0;
		for (const FDominoTile& Tile : Hand) Total += Tile.Left + Tile.Right;
		return Total;
	}

	/** Highest score strictly below the master's, or the master's own when every option ties. */
	int32 RunnerUp(const FDominoUstaDecision& Decision)
	{
		const int32 Master = Decision.Options[Decision.MasterOption].Score.Total;
		int32 Best = INDEX_NONE, BestTotal = MIN_int32;
		for (int32 Index = 0; Index < Decision.Options.Num(); ++Index)
		{
			const int32 Total = Decision.Options[Index].Score.Total;
			if (Total < Master && Total > BestTotal) { Best = Index; BestTotal = Total; }
		}
		if (Best != INDEX_NONE) return Best;
		for (int32 Index = 0; Index < Decision.Options.Num(); ++Index) if (Index != Decision.MasterOption) return Index;
		return Decision.MasterOption;
	}

	FString Name(const TCHAR* Key) { return DominoText::String(Key); }

	const TCHAR* LessonTitles[DominoUsta::LessonCount] = {
		TEXT("Morning tea"), TEXT("Hunting fives"), TEXT("Boulevard evening"), TEXT("Fives at the market"),
		TEXT("The partner's silence"), TEXT("Twenty-five on the table"), TEXT("The heavy hand"), TEXT("Samovar fives"),
		TEXT("Closed ends"), TEXT("The last tile"), TEXT("Old City table"), TEXT("The master's final") };
}

FDominoOfflineBotProfile DominoUsta::MasterProfile()
{
	return FDominoOfflineBotProfile::ForLevel(DominoComputerLevels::Count);
}

int32 DominoUsta::FivesPoints(const FDominoBoard& Board)
{
	if (Board.IsEmpty()) return 0;
	const TArray<FDominoBoardTile>& Tiles = Board.GetPlayedTiles();
	int32 Ends = Board.GetLeftOpenPip() + Board.GetRightOpenPip();
	// A lone tile already counts both halves through the two open pips.
	if (Tiles.Num() > 1)
	{
		if (Tiles[0].PhysicalTile.IsDouble()) Ends += Board.GetLeftOpenPip();
		if (Tiles.Last().PhysicalTile.IsDouble()) Ends += Board.GetRightOpenPip();
	}
	return Ends > 0 && Ends % 5 == 0 ? Ends : 0;
}

TArray<FDominoUstaOption> DominoUsta::ScoreOptions(const FDominoBoard& Board, const TArray<FDominoTile>& Hand,
	const FDominoOfflineBotContext& Context, EDominoUstaMode Mode)
{
	TArray<FDominoUstaOption> Options;
	const bool bMandatory = Board.IsEmpty() && Context.RequiredOpeningDoubleId != INDEX_NONE;
	for (int32 Index = 0; Index < Hand.Num(); ++Index)
	{
		const FDominoTile& Tile = Hand[Index];
		if (!Tile.IsValid()) continue;
		if (bMandatory && TileId(Tile) != Context.RequiredOpeningDoubleId) continue;
		FDominoUstaOption Option;
		if (Board.IsEmpty())
		{
			if (Score(Board, Hand, Context, Mode, Index, EDominoBoardSide::Left, Option)) Options.Add(Option);
			continue;
		}
		const bool bSameEnds = Board.GetLeftOpenPip() == Board.GetRightOpenPip();
		for (const EDominoBoardSide Side : { EDominoBoardSide::Left, EDominoBoardSide::Right })
		{
			// Equal ends give the same table either way: offer the move once.
			if (Side == EDominoBoardSide::Right && bSameEnds && Board.CanPlace(Tile, EDominoBoardSide::Left)) continue;
			if (Board.CanPlace(Tile, Side) && Score(Board, Hand, Context, Mode, Index, Side, Option)) Options.Add(Option);
		}
	}
	return Options;
}

int32 DominoUsta::BestOption(const TArray<FDominoUstaOption>& Options)
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
		if (Best == INDEX_NONE || Options[Index].Score.Total > Options[Best].Score.Total) Best = Index;
	return Best;
}

int32 DominoUsta::FindOption(const FDominoUstaDecision& Decision, int32 HandIndex, EDominoBoardSide Side)
{
	int32 Fallback = INDEX_NONE;
	for (int32 Index = 0; Index < Decision.Options.Num(); ++Index)
	{
		if (Decision.Options[Index].HandIndex != HandIndex) continue;
		if (Decision.Options[Index].Side == Side) return Index;
		Fallback = Index;
	}
	// Equal ends: the move was offered once, so either side means the same option.
	const bool bSameEnds = !Decision.Board.IsEmpty() && Decision.Board.GetLeftOpenPip() == Decision.Board.GetRightOpenPip();
	return bSameEnds ? Fallback : INDEX_NONE;
}

FDominoUstaLesson DominoUsta::PlayHand(EDominoUstaMode Mode, int32 Seed)
{
	FDominoUstaLesson Lesson;
	Lesson.Mode = Mode;
	Lesson.Seed = Seed;
	FRandomStream Random(Seed);
	TArray<FDominoTile> Deck;
	for (int32 A = 0; A <= 6; ++A)
		for (int32 B = A; B <= 6; ++B) Deck.Add(FDominoTile(A, B));
	for (int32 Index = Deck.Num() - 1; Index > 0; --Index) Deck.Swap(Index, Random.RandRange(0, Index));

	const int32 Seats = SeatCount(Mode);
	TArray<TArray<FDominoTile>> Hands;
	Hands.SetNum(Seats);
	int32 Next = 0;
	for (int32 Seat = 0; Seat < Seats; ++Seat)
		for (int32 Count = 0; Count < 7; ++Count) Hands[Seat].Add(Deck[Next++]);
	TArray<FDominoTile> Market;
	for (; Next < Deck.Num(); ++Next) Market.Add(Deck[Next]);

	// Opening: Klassik starts from [6|6]; Beşlər from the highest double, else the heaviest tile.
	int32 Turn = 0, OpeningId = SixSixId;
	if (Mode == EDominoUstaMode::KlassikPairs)
	{
		for (int32 Seat = 0; Seat < Seats; ++Seat)
			if (Hands[Seat].ContainsByPredicate([](const FDominoTile& Tile) { return TileId(Tile) == SixSixId; })) Turn = Seat;
	}
	else
	{
		int32 BestRank = INDEX_NONE;
		for (int32 Seat = 0; Seat < Seats; ++Seat)
			for (const FDominoTile& Tile : Hands[Seat])
			{
				const int32 Rank = (Tile.IsDouble() ? 1000 : 0) + Tile.GetTotalPips() * 7 + FMath::Max(Tile.Left, Tile.Right);
				if (Rank > BestRank) { BestRank = Rank; Turn = Seat; OpeningId = TileId(Tile); }
			}
	}

	FDominoBoard Board;
	TArray<uint8> Masks;
	Masks.Init(0, Seats);
	int32 Scores[2] = { 0, 0 };
	TArray<FDominoUstaEvent> Log;
	int32 Passes = 0, WinnerTeam = INDEX_NONE;
	bool bFinished = false;
	for (int32 Step = 0; Step < 256 && !bFinished; ++Step)
	{
		const int32 Seat = Turn;
		TArray<FDominoTile>& Hand = Hands[Seat];
		FDominoUstaEvent Event;
		Event.Seat = Seat;
		if (!Board.IsEmpty() && !Board.HasAnyLegalMove(Hand))
		{
			while (Mode == EDominoUstaMode::Besler && !Market.IsEmpty() && !Board.HasAnyLegalMove(Hand))
			{
				Hand.Add(Market.Pop(EAllowShrinking::No));
				++Event.Drawn;
			}
			if (!Board.HasAnyLegalMove(Hand))
			{
				Masks[Seat] |= static_cast<uint8>((1 << Board.GetLeftOpenPip()) | (1 << Board.GetRightOpenPip()));
				Event.bPass = true;
				Log.Add(Event);
				if (++Passes >= Seats) bFinished = true;
				Turn = (Seat + 1) % Seats;
				continue;
			}
		}
		FDominoOfflineBotContext Context;
		Context.ActingSeat = Seat;
		for (int32 Other = 0; Other < Seats; ++Other) Context.PublicHandCounts.Add(Hands[Other].Num());
		Context.PublicPassedPipMasks = Masks;
		if (Board.IsEmpty()) Context.RequiredOpeningDoubleId = OpeningId;
		const TArray<FDominoUstaOption> Options = ScoreOptions(Board, Hand, Context, Mode);
		const int32 Best = BestOption(Options);
		if (Best == INDEX_NONE) break;

		bool bInstructive = false;
		for (const FDominoUstaOption& Option : Options) bInstructive |= Option.Score.Total < Options[Best].Score.Total;
		if (Seat == 0 && bInstructive && Hand.Num() <= 10)
		{
			FDominoUstaDecision& Decision = Lesson.Decisions.AddDefaulted_GetRef();
			Decision.Board = Board;
			Decision.Hand = Hand;
			Decision.Context = Context;
			Decision.MarketCount = Mode == EDominoUstaMode::Besler ? Market.Num() : 0;
			Decision.ScoreUs = Scores[0];
			Decision.ScoreThem = Scores[1];
			for (int32 Index = FMath::Max(0, Log.Num() - 4); Index < Log.Num(); ++Index) Decision.Recent.Add(Log[Index]);
			Decision.Options = Options;
			Decision.MasterOption = Best;
			Decision.Gap = Options[Best].Score.Total - Options[RunnerUp(Decision)].Score.Total;
		}

		const FDominoUstaOption& Move = Options[Best];
		Event.bOpening = Board.IsEmpty();
		if (Event.bOpening) Board.PlaceFirstTile(Move.Tile);
		else Board.PlaceTile(Move.Tile, Move.Side);
		Event.Tile = Move.Tile;
		Event.Side = Move.Side;
		if (Mode == EDominoUstaMode::Besler)
		{
			Event.Points = FivesPoints(Board);
			Scores[Team(Mode, Seat)] += Event.Points;
		}
		Log.Add(Event);
		Hand.RemoveAt(Move.HandIndex);
		Passes = 0;
		if (Hand.IsEmpty()) { WinnerTeam = Team(Mode, Seat); bFinished = true; }
		Turn = (Seat + 1) % Seats;
	}
	if (WinnerTeam == INDEX_NONE)
	{
		// Locked table: the side with fewer pips in hand wins.
		int32 Pips[2] = { 0, 0 };
		for (int32 Seat = 0; Seat < Seats; ++Seat) Pips[Team(Mode, Seat)] += PipTotal(Hands[Seat]);
		if (Pips[0] != Pips[1]) WinnerTeam = Pips[0] < Pips[1] ? 0 : 1;
	}
	Lesson.bMasterWon = WinnerTeam == 0;
	// Keep the most instructive decisions, in the order they were played.
	while (Lesson.Decisions.Num() > MaxDecisions)
	{
		int32 Weakest = 0;
		for (int32 Index = 1; Index < Lesson.Decisions.Num(); ++Index)
			if (Lesson.Decisions[Index].Gap < Lesson.Decisions[Weakest].Gap) Weakest = Index;
		Lesson.Decisions.RemoveAt(Weakest);
	}
	return Lesson;
}

EDominoUstaMode DominoUsta::LessonMode(int32 LessonId)
{
	return LessonId % 2 == 0 ? EDominoUstaMode::KlassikPairs : EDominoUstaMode::Besler;
}

const TCHAR* DominoUsta::LessonTitle(int32 LessonId)
{
	return LessonTitles[FMath::Clamp(LessonId, 0, LessonCount - 1)];
}

FString DominoUsta::LessonMaster(int32 LessonId)
{
	return DominoComputerLevels::OpponentName(DominoComputerLevels::Count, FMath::Abs(LessonId) % 2);
}

FString DominoUsta::SeatName(EDominoUstaMode Mode, int32 Seat)
{
	if (Seat == 0) return Name(TEXT("You"));
	if (Mode == EDominoUstaMode::KlassikPairs && Seat == 2) return DominoComputerLevels::OpponentName(5, 1);
	return DominoComputerLevels::OpponentName(6, Seat == 3 ? 1 : 0);
}

FDominoUstaLesson DominoUsta::BuildLesson(int32 LessonId)
{
	const int32 Id = FMath::Clamp(LessonId, 0, LessonCount - 1);
	const EDominoUstaMode Mode = LessonMode(Id);
	const int32 MinDecisions = Mode == EDominoUstaMode::KlassikPairs ? 3 : 4;
	const int32 BaseSeed = 7001 + Id * 7919;
	FDominoUstaLesson Fallback, Result;
	bool bFound = false;
	for (int32 Attempt = 0; Attempt < 96 && !bFound; ++Attempt)
	{
		FDominoUstaLesson Candidate = PlayHand(Mode, BaseSeed + Attempt * 104729);
		if (Candidate.Decisions.Num() < MinDecisions)
		{
			if (Candidate.Decisions.Num() > Fallback.Decisions.Num()) Fallback = MoveTemp(Candidate);
			continue;
		}
		// Prefer a hand the master's side wins; otherwise keep the first instructive one.
		if (Candidate.bMasterWon) { Result = MoveTemp(Candidate); bFound = true; }
		else if (Fallback.Decisions.Num() < MinDecisions) Fallback = MoveTemp(Candidate);
	}
	if (!bFound) Result = MoveTemp(Fallback);
	Result.Id = Id;
	Result.Master = LessonMaster(Id);
	return Result;
}

FDominoUstaJudgement DominoUsta::Judge(const FDominoUstaDecision& Decision, int32 ChosenOption)
{
	FDominoUstaJudgement Result;
	if (!Decision.Options.IsValidIndex(ChosenOption) || !Decision.Options.IsValidIndex(Decision.MasterOption)) return Result;
	const int32 Loss = Decision.Options[Decision.MasterOption].Score.Total - Decision.Options[ChosenOption].Score.Total;
	if (ChosenOption == Decision.MasterOption) { Result.Verdict = EDominoUstaVerdict::Exact; Result.Points = PointsExact; }
	else if (Loss <= 0) { Result.Verdict = EDominoUstaVerdict::Equal; Result.Points = PointsExact; }
	else if (Loss <= CloseMargin) { Result.Verdict = EDominoUstaVerdict::Close; Result.Points = PointsClose; }
	return Result;
}

EDominoUstaReason DominoUsta::Reason(const FDominoUstaDecision& Decision, int32 CompareOption)
{
	if (!Decision.Options.IsValidIndex(Decision.MasterOption)) return EDominoUstaReason::KeepOptions;
	const FDominoUstaScore& M = Decision.Options[Decision.MasterOption].Score;
	int32 Compare = CompareOption;
	if (!Decision.Options.IsValidIndex(Compare) || Decision.Options[Compare].Score.Total >= M.Total) Compare = RunnerUp(Decision);
	const FDominoUstaScore& C = Decision.Options[Compare].Score;
	if (M.bDomino && !C.bDomino) return EDominoUstaReason::Domino;
	const TPair<EDominoUstaReason, int32> Deltas[] = {
		{ EDominoUstaReason::FivesPoints, M.Fives - C.Fives },
		{ EDominoUstaReason::PassMemory, M.PassMemory - C.PassMemory },
		{ EDominoUstaReason::PartnerPass, M.PartnerPass - C.PartnerPass },
		{ EDominoUstaReason::PartnerEnds, M.Partner - C.Partner },
		{ EDominoUstaReason::CountedEnds, M.Risk - C.Risk },
		{ EDominoUstaReason::Double, M.Double - C.Double },
		{ EDominoUstaReason::HeavyPips, M.Pips - C.Pips },
		{ EDominoUstaReason::KeepOptions, M.Flex - C.Flex },
	};
	EDominoUstaReason Best = EDominoUstaReason::KeepOptions;
	int32 BestDelta = 0;
	for (const auto& Delta : Deltas)
		if (Delta.Value > BestDelta) { Best = Delta.Key; BestDelta = Delta.Value; }
	// A Beşlər move that scores is always worth naming, even when another part weighs more.
	if (M.FivesPoints > 0 && M.Fives > C.Fives && Best != EDominoUstaReason::Domino) Best = EDominoUstaReason::FivesPoints;
	return Best;
}

const TCHAR* DominoUsta::ReasonTemplate(EDominoUstaReason Reason)
{
	switch (Reason)
	{
	case EDominoUstaReason::Domino: return TEXT("Last tile: the master closes the hand!");
	case EDominoUstaReason::FivesPoints: return TEXT("The ends add up to %d: a multiple of 5, so the master writes it down.");
	case EDominoUstaReason::PassMemory: return TEXT("An opponent passed when an end showed %d. The master keeps %d open, so they must pass again.");
	case EDominoUstaReason::PartnerPass: return TEXT("Your partner passed on %d. The master does not leave that number open, so the partner can play.");
	case EDominoUstaReason::PartnerEnds: return TEXT("Your partner has only %d tiles left. The master opens two different numbers to give them more chances.");
	case EDominoUstaReason::CountedEnds: return TEXT("The master counted: of the 7 tiles with %d, %d are already in sight. The opponents can hardly follow that end.");
	case EDominoUstaReason::Double: return TEXT("Play the double while it still fits: a double follows only one number and can get stuck later.");
	case EDominoUstaReason::HeavyPips: return TEXT("Heavy tile first: [%d|%d] leaves the hand, so fewer points stay behind if the table locks.");
	default: return TEXT("After this move %d of the master's tiles can still be played, so the choice stays in the master's hands.");
	}
}

FString DominoUsta::Explain(const FDominoUstaDecision& Decision, int32 CompareOption)
{
	if (!Decision.Options.IsValidIndex(Decision.MasterOption)) return FString();
	const EDominoUstaReason Why = Reason(Decision, CompareOption);
	const FDominoUstaOption& Master = Decision.Options[Decision.MasterOption];
	const TCHAR* Template = ReasonTemplate(Why);
	const FDominoOfflineBotContext& Context = Decision.Context;
	const int32 Ends[2] = { Master.LeftAfter, Master.RightAfter };
	switch (Why)
	{
	case EDominoUstaReason::Domino:
	case EDominoUstaReason::Double:
		return DominoText::String(Template);
	case EDominoUstaReason::FivesPoints:
		return DominoText::Format(Template, Master.Score.FivesPoints);
	case EDominoUstaReason::PassMemory:
	{
		int32 Pip = Ends[0];
		for (const int32 End : Ends)
			for (const int32 Seat : Opponents(Context))
				if (Context.PublicPassedPipMasks.IsValidIndex(Seat) && (Context.PublicPassedPipMasks[Seat] & (1 << End))) Pip = End;
		return DominoText::Format(Template, Pip, Pip);
	}
	case EDominoUstaReason::PartnerPass:
	{
		const int32 Partner = PartnerOf(Context);
		int32 Pip = INDEX_NONE;
		const uint8 Mask = Context.PublicPassedPipMasks.IsValidIndex(Partner) ? Context.PublicPassedPipMasks[Partner] : 0;
		for (int32 Candidate = 0; Candidate <= 6 && Pip == INDEX_NONE; ++Candidate)
			if ((Mask & (1 << Candidate)) && Candidate != Ends[0] && Candidate != Ends[1]) Pip = Candidate;
		for (int32 Candidate = 0; Candidate <= 6 && Pip == INDEX_NONE; ++Candidate) if (Mask & (1 << Candidate)) Pip = Candidate;
		return DominoText::Format(Template, FMath::Max(0, Pip));
	}
	case EDominoUstaReason::PartnerEnds:
	{
		const int32 Partner = PartnerOf(Context);
		return DominoText::Format(Template, Context.PublicHandCounts.IsValidIndex(Partner) ? Context.PublicHandCounts[Partner] : 0);
	}
	case EDominoUstaReason::CountedEnds:
	{
		FDominoBoard After = Decision.Board;
		if (After.IsEmpty()) After.PlaceFirstTile(Master.Tile); else After.PlaceTile(Master.Tile, Master.Side);
		TArray<FDominoTile> Remaining = Decision.Hand;
		if (Remaining.IsValidIndex(Master.HandIndex)) Remaining.RemoveAt(Master.HandIndex);
		int32 BestPip = Ends[0], BestSeen = -1;
		for (const int32 End : Ends)
		{
			int32 Seen = 0;
			for (const FDominoBoardTile& Played : After.GetPlayedTiles()) Seen += HasPip(Played.PhysicalTile, End) ? 1 : 0;
			for (const FDominoTile& Tile : Remaining) Seen += HasPip(Tile, End) ? 1 : 0;
			if (Seen > BestSeen) { BestSeen = Seen; BestPip = End; }
		}
		return DominoText::Format(Template, BestPip, FMath::Clamp(BestSeen, 0, 7));
	}
	case EDominoUstaReason::HeavyPips:
		return DominoText::Format(Template, Master.Tile.Left, Master.Tile.Right);
	default:
		return DominoText::Format(Template, Master.Score.PlayableLeft);
	}
}

FString DominoUsta::VerdictText(const FDominoUstaJudgement& Judgement)
{
	switch (Judgement.Verdict)
	{
	case EDominoUstaVerdict::Exact: return DominoText::String(TEXT("Same as the master! +3"));
	case EDominoUstaVerdict::Equal: return DominoText::String(TEXT("Just as good as the master's move. +3"));
	case EDominoUstaVerdict::Close: return DominoText::String(TEXT("Close, not bad. +1"));
	default: return DominoText::String(TEXT("The master played differently. +0"));
	}
}

FString DominoUsta::MoveText(const FDominoUstaOption& Option, bool bMaster)
{
	const bool bLeft = Option.Side == EDominoBoardSide::Left;
	const TCHAR* Template = bMaster
		? (bLeft ? TEXT("Master: [%d|%d] on the left") : TEXT("Master: [%d|%d] on the right"))
		: (bLeft ? TEXT("You: [%d|%d] on the left") : TEXT("You: [%d|%d] on the right"));
	return DominoText::Format(Template, Option.Tile.Left, Option.Tile.Right);
}

FString DominoUsta::EventText(EDominoUstaMode Mode, const FDominoUstaEvent& Event)
{
	const FString Who = SeatName(Mode, Event.Seat);
	FString Result;
	if (Event.Drawn > 0) Result = DominoText::Format(TEXT("%s drew %d from the market"), *Who, Event.Drawn) + TEXT(", ");
	if (Event.bPass) return Result + DominoText::Format(TEXT("%s: pass"), *Who);
	const TCHAR* Template = Event.bOpening ? TEXT("%s: [%d|%d] opens")
		: Event.Side == EDominoBoardSide::Left ? TEXT("%s: [%d|%d] left") : TEXT("%s: [%d|%d] right");
	Result += DominoText::Format(Template, *Who, Event.Tile.Left, Event.Tile.Right);
	if (Event.Points > 0) Result += FString::Printf(TEXT(" (+%d)"), Event.Points);
	return Result;
}

int32 DominoUsta::Stars(int32 Points, int32 MaxPoints)
{
	if (MaxPoints <= 0 || Points <= 0) return 0;
	const double Ratio = static_cast<double>(Points) / MaxPoints;
	return Ratio >= .85 ? 3 : Ratio >= .6 ? 2 : Ratio >= .35 ? 1 : 0;
}

FString DominoUsta::StarText(int32 InStars)
{
	const int32 Count = FMath::Clamp(InStars, 0, 3);
	FString Result;
	for (int32 Index = 0; Index < 3; ++Index) Result += Index < Count ? TEXT("★") : TEXT("☆");
	return Result;
}

int32 DominoUsta::LoadBest(int32 LessonId, const FString& Path)
{
	int32 Value = 0;
	if (GConfig && !Path.IsEmpty()) GConfig->GetInt(UstaSection, *FString::Printf(TEXT("Best%d"), LessonId), Value, Path);
	return FMath::Max(0, Value);
}

bool DominoUsta::HasStamp(int32 LessonId, const FString& Path)
{
	int32 Stars = 0;
	if (GConfig && !Path.IsEmpty()) GConfig->GetInt(UstaSection, *FString::Printf(TEXT("Stars%d"), LessonId), Stars, Path);
	return Stars >= 3;
}

bool DominoUsta::RecordLesson(int32 LessonId, int32 Points, int32 MaxPoints, const FString& Path)
{
	if (!GConfig || Path.IsEmpty() || LessonId < 0 || LessonId >= LessonCount) return false;
	const bool bHadStamp = HasStamp(LessonId, Path);
	const int32 NewStars = Stars(Points, MaxPoints);
	int32 OldStars = 0;
	GConfig->GetInt(UstaSection, *FString::Printf(TEXT("Stars%d"), LessonId), OldStars, Path);
	if (Points > LoadBest(LessonId, Path)) GConfig->SetInt(UstaSection, *FString::Printf(TEXT("Best%d"), LessonId), Points, Path);
	if (NewStars > OldStars) GConfig->SetInt(UstaSection, *FString::Printf(TEXT("Stars%d"), LessonId), NewStars, Path);
	GConfig->Flush(false, Path);
	return !bHadStamp && NewStars >= 3;
}

int32 DominoUsta::StampCount(const FString& Path)
{
	int32 Count = 0;
	for (int32 Id = 0; Id < LessonCount; ++Id) Count += HasStamp(Id, Path) ? 1 : 0;
	return Count;
}

int32 DominoUsta::TotalStars(const FString& Path)
{
	int32 Total = 0;
	for (int32 Id = 0; Id < LessonCount; ++Id)
	{
		int32 Value = 0;
		if (GConfig && !Path.IsEmpty()) GConfig->GetInt(UstaSection, *FString::Printf(TEXT("Stars%d"), Id), Value, Path);
		Total += FMath::Clamp(Value, 0, 3);
	}
	return Total;
}

const TCHAR* DominoUsta::RankTitle(int32 Stamps)
{
	if (Stamps >= LessonCount) return TEXT("Grand master");
	if (Stamps >= 8) return TEXT("Master");
	if (Stamps >= 3) return TEXT("Journeyman");
	return TEXT("Apprentice");
}

FDominoUstaLesson DominoUsta::DailyQuestion(int32 Year, int32 Month, int32 Day)
{
	const int32 DateSeed = Year * 10000 + Month * 100 + Day;
	const EDominoUstaMode Mode = DateSeed % 2 == 0 ? EDominoUstaMode::KlassikPairs : EDominoUstaMode::Besler;
	FDominoUstaLesson Best;
	int32 BestGap = INDEX_NONE;
	for (int32 Attempt = 0; Attempt < 12; ++Attempt)
	{
		const FDominoUstaLesson Hand = PlayHand(Mode, DateSeed * 13 + Attempt * 7907);
		for (const FDominoUstaDecision& Decision : Hand.Decisions)
		{
			// The best daily question is a clear lesson with at least three moves to choose from.
			const int32 Gap = Decision.Gap + (Decision.Options.Num() >= 3 ? 100 : 0);
			if (Gap > BestGap)
			{
				BestGap = Gap;
				Best = Hand;
				Best.Decisions = { Decision };
			}
		}
	}
	Best.Id = INDEX_NONE;
	Best.Master = DominoComputerLevels::OpponentName(DominoComputerLevels::Count, DateSeed % 2);
	return Best;
}

int32 DominoUsta::DailyPoints(const FString& DayKey, const FString& Path)
{
	FString Last;
	int32 Points = INDEX_NONE;
	if (!GConfig || Path.IsEmpty() || !GConfig->GetString(UstaSection, TEXT("DailyDay"), Last, Path) || Last != DayKey) return INDEX_NONE;
	GConfig->GetInt(UstaSection, TEXT("DailyPoints"), Points, Path);
	return Points;
}

int32 DominoUsta::LoadDailyStreak(const FString& DayKey, const FString& PreviousDayKey, const FString& Path)
{
	FString Last;
	int32 Streak = 0;
	if (!GConfig || Path.IsEmpty() || !GConfig->GetString(UstaSection, TEXT("DailyDay"), Last, Path)) return 0;
	if (Last != DayKey && (PreviousDayKey.IsEmpty() || Last != PreviousDayKey)) return 0;
	GConfig->GetInt(UstaSection, TEXT("DailyStreak"), Streak, Path);
	return FMath::Max(0, Streak);
}

int32 DominoUsta::RecordDaily(const FString& DayKey, const FString& PreviousDayKey, int32 Points, const FString& Path)
{
	if (!GConfig || Path.IsEmpty() || DayKey.IsEmpty()) return 0;
	// One answer a day: replaying the question never changes the recorded result.
	if (DailyPoints(DayKey, Path) != INDEX_NONE) return LoadDailyStreak(DayKey, PreviousDayKey, Path);
	const int32 Streak = LoadDailyStreak(PreviousDayKey, FString(), Path) + 1;
	GConfig->SetString(UstaSection, TEXT("DailyDay"), *DayKey, Path);
	GConfig->SetInt(UstaSection, TEXT("DailyPoints"), FMath::Max(0, Points), Path);
	GConfig->SetInt(UstaSection, TEXT("DailyStreak"), Streak, Path);
	GConfig->Flush(false, Path);
	return Streak;
}

FString DominoUsta::ShareLessonText(int32 LessonId, int32 Points, int32 MaxPoints)
{
	const int32 Id = FMath::Clamp(LessonId, 0, LessonCount - 1);
	return DominoText::Format(TEXT("Master's table \"%s\" in Dominonline: I matched the master %d / %d %s Can you beat it?"),
		*DominoText::String(LessonTitle(Id)), Points, MaxPoints, *StarText(Stars(Points, MaxPoints)));
}

FString DominoUsta::ShareDailyText(const FString& DayKey, int32 Points, int32 Streak)
{
	const TCHAR* Template = Points >= PointsExact
		? TEXT("Master's question %s in Dominonline: I played like the master! Streak: %d days. Try it yourself.")
		: TEXT("Master's question %s in Dominonline: the master surprised me today. Streak: %d days. Try it yourself.");
	return DominoText::Format(Template, *DayKey, Streak);
}
