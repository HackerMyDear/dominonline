// Copyright Epic Games, Inc. All Rights Reserved.

#include "Domino3DPrototype.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameMode.h"
#include "DominoGameState.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDomino3DPrototypeTest,
	"Dominonline.Domino3DPrototype",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

struct FDomino3DPrototypeTestAccessor
{
	static void RefreshLocalHand(ADominoPlayerController* PC)
	{
		PC->RefreshLocalHandVisuals();
	}
};

bool FDomino3DPrototypeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("Domino3DPrototypeTestWorld"));
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(World);

	FURL URL;
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();

	ADominoGameMode* Mode = World->SpawnActor<ADominoGameMode>();
	ADominoGameState* GameState = World->SpawnActor<ADominoGameState>();
	Mode->GameState = GameState;
	World->SetGameState(GameState);

	ADominoPlayerController* PC = World->SpawnActor<ADominoPlayerController>();
	ADominoPlayerState* PS = World->SpawnActor<ADominoPlayerState>();
	PC->PlayerState = PS;

	// Create table visualizer
	ADominoBoardVisualizer* BoardVis = World->SpawnActor<ADominoBoardVisualizer>();

	// Validate Tile Actor
	ADominoTileActor* TileActor = World->SpawnActor<ADominoTileActor>();
	TileActor->SetPips(5, 3);
	TestTrue(TEXT("Tile Actor spawns correctly"), TileActor != nullptr);

	// Test local hand updates
	PS->PrivateHand.Add(FDominoTile(6, 6));
	PS->PrivateHand.Add(FDominoTile(6, 5));

	// Manually trigger controller tick to spawn visuals
	FDomino3DPrototypeTestAccessor::RefreshLocalHand(PC);

	// Note: LocalHandVisuals is private/protected, but we can verify world actors
	TArray<AActor*> FoundTiles;
	UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), FoundTiles);

	// Should be 1 (manual tile) + 2 (hand tiles) = 3
	TestEqual(TEXT("Local hand spawns visual tiles"), FoundTiles.Num(), 3);

	// Remove one
	PS->PrivateHand.RemoveAt(1);
	FDomino3DPrototypeTestAccessor::RefreshLocalHand(PC);

	UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), FoundTiles);
	TestEqual(TEXT("Hand update 7 -> 6 removes exactly one visual tile"), FoundTiles.Num(), 2);

	// Board Visualizer tests
	GameState->PublicPlayedTiles.Add({5, 5, 5, 5});
	BoardVis->Tick(0.1f);

	UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), FoundTiles);
	// 1 manual + 1 hand + 1 board = 3
	TestEqual(TEXT("Board visualizer creates played tile actors"), FoundTiles.Num(), 3);

	GameState->PublicPlayedTiles.Add({5, 3, 5, 3});
	BoardVis->Tick(0.1f);

	UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), FoundTiles);
	// 1 manual + 1 hand + 2 board = 4
	TestEqual(TEXT("Board refresh does not duplicate actors"), FoundTiles.Num(), 4);

	GameState->GameplayPhase = EDominoGameplayPhase::MatchComplete;
	BoardVis->Tick(0.1f);

	UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), FoundTiles);
	// 1 manual + 1 hand = 2
	TestEqual(TEXT("New hand clears old board visuals"), FoundTiles.Num(), 2);

	TestNull(TEXT("GameState still exposes no unplayed full hands"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("PrivateHand")));
	TestNull(TEXT("GameState still exposes no hidden hand identities"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("Hands")));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
