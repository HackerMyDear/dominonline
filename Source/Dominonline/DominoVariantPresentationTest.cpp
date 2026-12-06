#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Domino3DPrototype.h"
#include "DominoTelemetry.h"
#include "DominoVariantWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Widgets/Text/STextBlock.h"

struct FDominoVariantWidgetTestAccess
{
	static const FDominoVariantRules& Rules(const UDominoVariantWidget& Widget) { return Widget.Match.GetValue(); }
	static FText MarketLabel(const UDominoVariantWidget& Widget) { return Widget.MarketLabel->GetText(); }
	static FText PointsLabel(const UDominoVariantWidget& Widget) { return Widget.PointsLabel->GetText(); }
	static FTimerHandle Timer(const UDominoVariantWidget& Widget) { return Widget.OpponentTimer; }
	static void Tick(UDominoVariantWidget& Widget, float Seconds) { Widget.NativeTick(FGeometry(), Seconds); }
	static FString Status(const UDominoVariantWidget& Widget) { return Widget.StatusLabel->GetText().ToString(); }
	static FString Commentary(const UDominoVariantWidget& Widget) { return Widget.CommentaryLabel->GetText().ToString(); }
	static FString Action(const UDominoVariantWidget& Widget) { return Widget.ActionMessage.ToString(); }
	static void PlayOpening(UDominoVariantWidget& Widget)
	{
		const auto Move = Widget.Match->ChooseMove(0);
		if (Move.IsSet()) Widget.PickTile(Move->HandIndex);
	}

	static bool PlayToMatchEnd(UDominoVariantWidget& Widget)
	{
		FDominoVariantRules& Match = Widget.Match.GetValue();
		for (int32 Turn = 0; Turn < 3000 && Match.GetMatchWinner() == INDEX_NONE; ++Turn)
		{
			if (Match.IsHandOver())
			{
				if (!Match.StartNextHand()) return false;
				continue;
			}
			const int32 Seat = Match.GetTurn();
			Match.DrawUntilPlayable(Seat);
			const auto Move = Match.ChooseMove(Seat);
			if (!(Move.IsSet() ? Match.Play(Seat, Move->HandIndex, Move->Side) : Match.Pass(Seat))) return false;
		}
		Widget.PublishPosition();
		return Match.GetMatchWinner() != INDEX_NONE;
	}
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantHudTest, "Dominonline.Variants.Presentation.HudAndLifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantHudTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false);
	if (!TestNotNull(TEXT("Variant preview world"), World)) return false;
	GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	auto* Widget = NewObject<UDominoVariantWidget>(World);
	if (!TestTrue(TEXT("Variant HUD initializes"), Widget->Initialize())) return false;
	const auto Slate = Widget->TakeWidget();
	using FAccess = FDominoVariantWidgetTestAccess;

	int32 SeedWithDoubleFive = INDEX_NONE;
	for (int32 Seed = 0; Seed < 256; ++Seed)
	{
		FDominoVariantRules Deal(EDominoVariant::AllFives, Seed);
		Deal.StartNextHand();
		const auto Opening = Deal.ChooseMove(0);
		if (Opening.IsSet() && Deal.GetHand(0)[Opening->HandIndex] == FDominoTile(5, 5))
		{
			SeedWithDoubleFive = Seed;
			break;
		}
	}
	if (!TestTrue(TEXT("Find a known opening for HUD scoring"), SeedWithDoubleFive != INDEX_NONE)) return false;

	const int32 FirstEvent = DominoTelemetry::GetSnapshotForTest().Events.Num();
	Widget->BeginMatch(EDominoVariant::AllFives, SeedWithDoubleFive);
	TestTrue(TEXT("HUD displays the market count"), FAccess::MarketLabel(*Widget).ToString().Contains(TEXT("Bazarda 14 daş")));
	FAccess::PlayOpening(*Widget);
	TestEqual(TEXT("Opening play moves turn to the bot"), FAccess::Rules(*Widget).GetTurn(), 1);
	TestTrue(TEXT("Fives shows a +10 placement award"), FAccess::PointsLabel(*Widget).ToString().Contains(TEXT("+10")));
	const FTimerHandle Timer = FAccess::Timer(*Widget);
	const float Delay = World->GetTimerManager().GetTimerRemaining(Timer);
	TestTrue(TEXT("Bot is scheduled between 0.6 and 1.2 seconds"), Delay >= .6f && Delay <= 1.2f);
	Widget->StopMatch();
	Widget->StopMatch();
	TestFalse(TEXT("Leaving cancels the bot callback"), World->GetTimerManager().TimerExists(Timer));

	const auto& Events = DominoTelemetry::GetSnapshotForTest().Events;
	if (TestEqual(TEXT("Exactly one start and end are logged"), Events.Num() - FirstEvent, 2))
	{
		TestTrue(TEXT("Start reports the selected mode"), Events[FirstEvent].StartsWith(TEXT("variant_start:mode=all_fives;")));
		TestTrue(TEXT("End reports the selected mode"), Events[FirstEvent + 1].StartsWith(TEXT("variant_end:mode=all_fives;")));
	}

	const int32 NextEvent = Events.Num();
	Widget->BeginMatch(EDominoVariant::Block, 19);
	TestTrue(TEXT("Second match reaches its target"), FAccess::PlayToMatchEnd(*Widget));
	if (TestEqual(TEXT("Match end logs before leaving"), Events.Num() - NextEvent, 2))
		TestTrue(TEXT("Completed match reports its mode"), Events[NextEvent + 1].StartsWith(TEXT("variant_end:mode=block;")));
	Widget->StopMatch();
	TestEqual(TEXT("Leaving a completed match does not log another end"), Events.Num() - NextEvent, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantBoardPresentationTest, "Dominonline.Variants.Presentation.IndependentBoard",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantBoardPresentationTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false);
	if (!TestNotNull(TEXT("Standalone board preview world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Board = World->SpawnActor<ADominoBoardVisualizer>();
	if (!TestNotNull(TEXT("Existing visualizer spawns"), Board)) return false;

	TArray<FDominoPublicBoardTile> History;
	auto& Opening = History.AddDefaulted_GetRef();
	Opening.LeftPip = Opening.OrientedLeft = 5;
	Opening.RightPip = Opening.OrientedRight = 5;
	Opening.PlacementSequence = 0;
	Board->SetPresentationHistory(&History, false, true);
	Board->Tick(0.f);
	const TActorIterator<ADominoTileActor> Tile(World);
	if (TestTrue(TEXT("Renderer spawns a 3D tile without a legacy match"), !!Tile))
		TestTrue(TEXT("Rendered tile uses the selected domino face"), Tile->GetDisplayedTile() == FDominoTile(5, 5));

	Board->SetPresentationHistory(nullptr, false);
	TestFalse(TEXT("Leaving the variant removes its physical tiles"), !!TActorIterator<ADominoTileActor>(World));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantBlitzTest, "Dominonline.Variants.Presentation.ChaosBlitzAndCommentary",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantBlitzTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false);
	if (!TestNotNull(TEXT("Variant preview world"), World)) return false;
	GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	auto* Widget = NewObject<UDominoVariantWidget>(World);
	if (!TestTrue(TEXT("Variant HUD initializes"), Widget->Initialize())) return false;
	const auto Slate = Widget->TakeWidget();
	using FAccess = FDominoVariantWidgetTestAccess;

	// Find a seed whose first chaos hand is Blitz and opens on the player's turn.
	int32 Seed = INDEX_NONE;
	for (int32 Candidate = 1; Candidate < 400 && Seed == INDEX_NONE; ++Candidate)
	{
		FDominoVariantRules Probe(EDominoVariant::Chaos, Candidate);
		Probe.StartNextHand();
		if (Probe.GetChaosRule() == EDominoChaosRule::Blitz && Probe.GetTurn() == 0) Seed = Candidate;
	}
	if (!TestTrue(TEXT("a blitz opening exists"), Seed != INDEX_NONE)) return false;
	Widget->BeginMatch(EDominoVariant::Chaos, Seed);
	TestEqual(TEXT("blitz hand"), FAccess::Rules(*Widget).GetChaosRule(), EDominoChaosRule::Blitz);
	TestTrue(TEXT("match start is commented"), !FAccess::Commentary(*Widget).IsEmpty());
	FAccess::Tick(*Widget, .1f);
	TestTrue(TEXT("countdown shows"), FAccess::Status(*Widget).StartsWith(TEXT("Blits: 5 san")));
	FAccess::Tick(*Widget, 2.f);
	TestTrue(TEXT("countdown runs"), FAccess::Status(*Widget).StartsWith(TEXT("Blits: 3 san")));
	const int32 TilesBefore = FAccess::Rules(*Widget).GetBoard().GetPlayedTiles().Num();
	FAccess::Tick(*Widget, 3.f);
	TestTrue(TEXT("time out moves for the player"), FAccess::Rules(*Widget).GetTurn() != 0);
	TestEqual(TEXT("the opening tile was placed automatically"), FAccess::Rules(*Widget).GetBoard().GetPlayedTiles().Num(), TilesBefore + 1);
	TestEqual(TEXT("player is told"), FAccess::Action(*Widget), FString(TEXT("Vaxt bitdi, avtomatik gediş edildi.")));
	FAccess::Tick(*Widget, 10.f);
	TestFalse(TEXT("no clock on the computer's turn"), FAccess::Status(*Widget).StartsWith(TEXT("Blits")));
	Widget->StopMatch();
	return true;
}
#endif
