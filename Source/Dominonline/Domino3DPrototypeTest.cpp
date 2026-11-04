// Test-only accessors reach private members, so the whole file is excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "Domino3DPrototype.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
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
	int32 VisiblePips = 0;
	for (UStaticMeshComponent* Pip : TileActor->PipMeshes)
	{
		VisiblePips += Pip && Pip->IsVisible() ? 1 : 0;
	}
	TestEqual(TEXT("Procedural pip faces represent both halves"), VisiblePips, 8);
	TestNotNull(TEXT("Domino center divider initializes"), TileActor->CenterDivider.Get());
	TestNotNull(TEXT("Classic table wooden base initializes"), BoardVis->TableBase.Get());
	TestEqual(TEXT("Classic table initializes four boundary rails"), BoardVis->TableRails.Num(), 4);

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
	GameState->PublicPlayedTiles.Add({5, 5, 5, 5, 0, INDEX_NONE});
	BoardVis->Tick(0.1f);

	UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), FoundTiles);
	// 1 manual + 1 hand + 1 board = 3
	TestEqual(TEXT("Board visualizer creates played tile actors"), FoundTiles.Num(), 3);

	GameState->PublicPlayedTiles.Add({5, 3, 5, 3, 1, 1});
	BoardVis->Tick(0.1f);

	UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), FoundTiles);
	// 1 manual + 1 hand + 2 board = 4
	TestEqual(TEXT("Board refresh does not duplicate actors"), FoundTiles.Num(), 4);

	// Board rebuilds must never change hand identity, transform, or selection highlight.
	ADominoTileActor* HandTile = nullptr;
	for (AActor* Actor : FoundTiles)
	{
		auto* Tile = Cast<ADominoTileActor>(Actor);
		if (Tile && Tile->HandIndex == 0) HandTile = Tile;
	}
	if (TestNotNull(TEXT("Own hand actor remains independently identifiable"), HandTile))
	{
		const FVector HandSize = HandTile->TileMesh->GetComponentScale() * 100.f;
		TestTrue(TEXT("Private hand body is enlarged for Classic readability"),
			HandSize.Equals(FVector(70.f, 35.f, 8.f), .01f));
		HandTile->SetSelected(true);
		const FTransform Before = HandTile->GetActorTransform();
		// Same-count replacement catches resets that the old count-only cache missed.
		GameState->PublicPlayedTiles = {{2, 2, 2, 2, 0, INDEX_NONE}, {2, 4, 2, 4, 1, 1}};
		BoardVis->Tick(.1f);
		TestTrue(TEXT("Public layout preserves private hand actor and highlight"),
			IsValid(HandTile) && HandTile->bIsSelected && HandTile->GetActorTransform().Equals(Before));
		TestEqual(TEXT("Private tile index preserved"), HandTile->HandIndex, 0);
		TArray<AActor*> RefreshedTiles;
		UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), RefreshedTiles);
		int32 PublicActors = 0;
		for (AActor* Actor : RefreshedTiles)
		{
			auto* Tile = Cast<ADominoTileActor>(Actor);
			if (Tile == TileActor || Tile->HandIndex != INDEX_NONE) continue;
			++PublicActors;
			TestEqual(TEXT("Same-count replacement updates rendered pips"), Tile->LeftText->Text.ToString(), FString(TEXT("2")));
			const FVector PublicSize = Tile->TileMesh->GetComponentScale() * 100.f;
			TestTrue(TEXT("Public body matches layout footprint 80 x 40 x 10"),
				PublicSize.Equals(FVector(80.f, 40.f, 10.f), .01f));
			TestTrue(TEXT("Public text retains undistorted world scale"),
				Tile->LeftText->GetComponentScale().Equals(FVector::OneVector, .01f) &&
				Tile->RightText->GetComponentScale().Equals(FVector::OneVector, .01f));
			TestTrue(TEXT("Played mesh bottom rests on actual table top"), FMath::IsNearlyEqual(
				Tile->TileMesh->Bounds.Origin.Z - Tile->TileMesh->Bounds.BoxExtent.Z,
				BoardVis->TableMesh->Bounds.Origin.Z + BoardVis->TableMesh->Bounds.BoxExtent.Z, .01));
		}
		TestEqual(TEXT("Same-count replacement has exactly two public actors"), PublicActors, 2);

		GameState->PublicPlayedTiles.Empty();
		BoardVis->Tick(.1f);
		TestTrue(TEXT("Board reset preserves local hand"), IsValid(HandTile));
		GameState->PublicPlayedTiles = {{2, 2, 2, 2, 0, INDEX_NONE}};
		BoardVis->Tick(.1f);
	}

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
#endif
