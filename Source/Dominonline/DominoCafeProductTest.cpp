#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoPlayerState.h"
#include "DominoPlayerController.h"
#include "DominoCafeEnvironmentV2.h"
#include "Domino3DPrototype.h"
#include "Kismet/GameplayStatics.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/PostProcessComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "DominoText.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCafeHUDStateTest, "Dominonline.CafeV2.ProductHUD",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCafeHUDStateTest::RunTest(const FString& Parameters)
{
    const FString PreviousLanguage = DominoText::GetLanguage();
    ON_SCOPE_EXIT { DominoText::SetLanguage(PreviousLanguage, FString()); };
    DominoText::SetLanguage(TEXT("en"), FString());
    UPackage* Package = CreatePackage(TEXT("/Engine/Transient/CafeGameplay_V2_ProductTest"));
    Package->SetFlags(RF_Transient);
    UWorld* World = NewObject<UWorld>(Package, TEXT("CafeGameplay_V2_ProductTest"));
    World->WorldType = EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
    ADominoGameState* State = World->SpawnActor<ADominoGameState>();
    ADominoPlayerState* Player = World->SpawnActor<ADominoPlayerState>();
    Player->SeatIndex = 1; // Ensure the product UI works beyond the default seat.
    Player->PrivateHand = { FDominoTile(6, 4), FDominoTile(2, 1) };
    State->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
    State->CurrentPlayerIndex = 1;
    State->LeftOpenPip = 6; State->RightOpenPip = 3;
    State->TeamASetScore = 20; State->TeamBSetScore = 40;
    State->PublicSeatHandCounts = { 7, 2, 6, 5 };
    State->PublicSeatBotControlled = { true, false, true, true };
    State->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
    UDominoPrototypeHUDWidget* Widget = NewObject<UDominoPrototypeHUDWidget>(World);
    Widget->Initialize(); Widget->InitializeWithState(nullptr, State, Player); Widget->TakeWidget();
    UButton* Left = Cast<UButton>(Widget->GetWidgetFromName(TEXT("PlayLeft")));
    UButton* Right = Cast<UButton>(Widget->GetWidgetFromName(TEXT("PlayRight")));
    UTextBlock* Score = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("ScorePanel")));
    UBorder* Result = Cast<UBorder>(Widget->GetWidgetFromName(TEXT("CafeResult")));
    UTextBlock* Message = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("ResultMessage")));
    if (TestNotNull(TEXT("Cafe result banner constructs"), Result) && TestNotNull(TEXT("Cafe score constructs"), Score)
        && TestNotNull(TEXT("Left action constructs"), Left) && TestNotNull(TEXT("Right action constructs"), Right))
    {
        TestTrue(TEXT("Odd local seat sees Team B as its own score"), Score->GetText().ToString().Contains(TEXT("YOUR TEAM   40")));
        TestTrue(TEXT("Local seat card stays hidden"), Widget->GetWidgetFromName(TEXT("SeatPanel1"))->GetVisibility() == ESlateVisibility::Collapsed);
        Widget->TrySelectHandIndex(0);
        TestTrue(TEXT("Legal left direction remains enabled in the redesigned UI"), Left->GetIsEnabled());
        TestFalse(TEXT("Illegal right direction stays disabled"), Right->GetIsEnabled());
        UButton* Pass = Cast<UButton>(Widget->GetWidgetFromName(TEXT("Pass")));
        TestTrue(TEXT("Cafe hides the unusable Pass button during a normal move"), Pass && Pass->GetVisibility() == ESlateVisibility::Collapsed);
        State->CurrentTimerMode = EDominoPublicTimerMode::Pass; Widget->RefreshFromReplicatedState();
        TestFalse(TEXT("Auto-pass disables placement"), Left->GetIsEnabled());
        TestTrue(TEXT("Cafe Pass button appears, enabled, when passing is possible"), Pass && Pass->GetVisibility() == ESlateVisibility::Visible && Pass->GetIsEnabled());
        State->TeamBSetScore = 55; State->PlayedTileCount = 0; // Immediate redeal.
        Widget->RefreshFromReplicatedState();
        TestTrue(TEXT("Score delta remains visible after immediate redeal"), Result->GetVisibility() == ESlateVisibility::HitTestInvisible);
        TestTrue(TEXT("Result shows actual gained points for the local team"), Message && Message->GetText().ToString().Contains(TEXT("Your team  +15")));
        TestEqual(TEXT("Presentation never writes the score"), State->TeamBSetScore, 55);
        TestEqual(TEXT("Presentation never writes owner hand"), Player->PrivateHand.Num(), 2);
        State->RequiredStartingDoublePip = INDEX_NONE;
        Widget->RefreshFromReplicatedState();
        UTextBlock* BoardHint = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("BoardState")));
        TestTrue(TEXT("Free opening explains the rule without showing an internal -1 sentinel"), BoardHint && BoardHint->GetText().ToString() == TEXT("Open with any tile"));
        State->bMatchComplete = true; State->WinningTeamIndex = 0;
        State->GameplayPhase = EDominoGameplayPhase::MatchComplete;
        Widget->RefreshFromReplicatedState();
        TestTrue(TEXT("Result names the opposing winning team for an odd local seat"), Message && Message->GetText().ToString() == TEXT("OPPONENTS WIN"));
        UTextBlock* Turn = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("TurnIndicator")));
        UTextBlock* Timer = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("TimerStatus")));
        TestTrue(TEXT("Completed match replaces stale playing turn"), Turn && Turn->GetText().ToString() == TEXT("MATCH FINISHED"));
        TestTrue(TEXT("Completed match explains replay without a stale timer"), Timer && Timer->GetText().ToString() == TEXT("Menu to play again"));
        DominoText::SetLanguage(TEXT("az"), FString());
        State->bMatchComplete = false; State->bHandActive = true; State->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
        State->PlayedTileCount = 1; State->MatchTarget = 3;
        State->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
        for (int32 Relative = 0; Relative < 4; ++Relative)
        {
            State->CurrentPlayerIndex = (Player->SeatIndex + Relative) % 4;
            Widget->RefreshFromReplicatedState();
            const TCHAR* Expected[] = {TEXT("SİZİN NÖVBƏNİZ"), TEXT("SOL OYNAYIR"), TEXT("ORTAQ OYNAYIR"), TEXT("SAĞ OYNAYIR")};
            TestEqual(TEXT("All four relative turns dynamically localize"), Turn->GetText().ToString(), FString(Expected[Relative]));
        }
        TestTrue(TEXT("Azerbaijani team labels refresh on an existing HUD"), Score->GetText().ToString().Contains(TEXT("KOMANDAN")) && Score->GetText().ToString().Contains(TEXT("RƏQİBLƏR")));
        TestTrue(TEXT("Timer uses localized punctuation and units"), Timer->GetText().ToString().StartsWith(TEXT("Qalan vaxt: ")) && Timer->GetText().ToString().EndsWith(TEXT(" san")));
        auto TextAt = [&](const TCHAR* Name) { return CastChecked<UTextBlock>(Widget->GetWidgetFromName(Name))->GetText().ToString(); };
        TestEqual(TEXT("Own-hand plural uses DAŞ"), TextAt(TEXT("HandStatus")), FString(TEXT("ƏLİNİZDƏ / 2 DAŞ")));
        TestEqual(TEXT("Open-ends caption localizes"), TextAt(TEXT("BoardState")), FString(TEXT("Açıq uclar: 6 / 3")));
        TestTrue(TEXT("Set and target caption localizes"), TextAt(TEXT("PhaseStatus")).Contains(TEXT("3-ə qədər")));
        TestEqual(TEXT("Waiting helper localizes"), TextAt(TEXT("LegalMoveHint")), FString(TEXT("Növbənizi gözləyərkən növbəti daşı seçin")));
        Player->PrivateHand.SetNum(1); Widget->RefreshFromReplicatedState();
        TestEqual(TEXT("Own-hand singular also uses DAŞ"), TextAt(TEXT("HandStatus")), FString(TEXT("ƏLİNİZDƏ / 1 DAŞ")));
        DominoText::SetLanguage(TEXT("en"), FString()); Widget->RefreshFromReplicatedState();
        TestTrue(TEXT("Same HUD returns to English without rebuilding"), Score->GetText().ToString().Contains(TEXT("YOUR TEAM")));
    }
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCafeLightingContractTest, "Dominonline.CafeV2.LightingContract",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCafeLightingContractTest::RunTest(const FString& Parameters)
{
    ADominoCafeEnvironmentV2* Env = NewObject<ADominoCafeEnvironmentV2>();
    UPostProcessComponent* PP = Env->FindComponentByClass<UPostProcessComponent>();
    if (!TestNotNull(TEXT("V2 exposure component exists"), PP)) return false;
    TestTrue(TEXT("V2 permits mobile auto-exposure adaptation instead of a fixed manual clamp"),
        PP->Settings.bOverride_AutoExposureMethod && PP->Settings.AutoExposureMethod == EAutoExposureMethod::AEM_Histogram
        && PP->Settings.bOverride_AutoExposureMinBrightness && PP->Settings.bOverride_AutoExposureMaxBrightness
        && PP->Settings.AutoExposureMinBrightness < PP->Settings.AutoExposureMaxBrightness);
    TestTrue(TEXT("Gameplay motion blur is disabled"), PP->Settings.bOverride_MotionBlurAmount && PP->Settings.MotionBlurAmount == 0.f);
    TestTrue(TEXT("Gameplay depth of field is disabled"), PP->Settings.bOverride_DepthOfFieldFocalDistance && PP->Settings.DepthOfFieldFocalDistance == 0.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCafeResultBoardTest, "Dominonline.CafeV2.ResultBoardSnapshot",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCafeResultBoardTest::RunTest(const FString& Parameters)
{
    UPackage* Package = CreatePackage(TEXT("/Engine/Transient/CafeGameplay_V2_ResultBoardTest"));
    Package->SetFlags(RF_Transient);
    UWorld* World = NewObject<UWorld>(Package, TEXT("CafeGameplay_V2_ResultBoardTest"));
    World->WorldType = EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
    ADominoGameState* State = World->SpawnActor<ADominoGameState>();
    World->SetGameState(State);
    // Board presentation now reads the same controller projection as online/UDP.
    // Build that production-facing adapter instead of relying on the old direct GS lookup.
    auto* Controller = World->SpawnActor<ADominoPlayerController>();
    if (World->GetFirstPlayerController() != Controller) World->AddController(Controller);
    TestTrue(TEXT("Result fixture registers its controller projection"), World->GetFirstPlayerController() == Controller);
    ADominoBoardVisualizer* Board = World->SpawnActor<ADominoBoardVisualizer>();
    State->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
    State->PublicPlayedTiles = {{5,5,5,5,0,INDEX_NONE},{5,3,5,3,1,1}};
    Board->Tick(.1f);
    State->PublicPlayedTiles.Add({3,2,3,2,2,1}); // Winning public move arrives with completion.
    State->GameplayPhase = EDominoGameplayPhase::MatchComplete;
    State->bMatchComplete = true;
    State->TeamASetScore = 101;
    const TArray<FDominoPublicBoardTile> Confirmed = State->PublicPlayedTiles;
    Board->Tick(.1f);
    TArray<AActor*> Tiles;
    UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), Tiles);
    TestEqual(TEXT("V2 result retains every confirmed tile including the winning move"), Tiles.Num(), 3);
    Board->Tick(.1f);
    UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), Tiles);
    TestEqual(TEXT("Repeated completed-state updates create no duplicates"), Tiles.Num(), 3);
    TestTrue(TEXT("Result presentation does not modify public board history"), State->PublicPlayedTiles == Confirmed);
    TestEqual(TEXT("Result presentation does not modify the score"), State->TeamASetScore, 101);
    State->GameplayPhase = EDominoGameplayPhase::WaitingForOpeningMove;
    State->bMatchComplete = false;
    State->PublicPlayedTiles.Reset();
    Board->Tick(.1f);
    UGameplayStatics::GetAllActorsOfClass(World, ADominoTileActor::StaticClass(), Tiles);
    TestEqual(TEXT("Next game clears the retained result chain"), Tiles.Num(), 0);
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCafeOpponentAssetTest, "Dominonline.CafeV2.DetailedOpponentAsset",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCafeOpponentAssetTest::RunTest(const FString& Parameters)
{
    USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr,
        TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Detailed.SK_V2_Seated_Detailed"));
    if (!TestNotNull(TEXT("Detailed opponent loads"), Mesh)) return false;
    TestEqual(TEXT("Existing animation rig remains intact"), Mesh->GetRefSkeleton().GetNum(), 101);
    const TMap<FName, FName> ExpectedMaterials = {
        { TEXT("M_Stage5_Skin"), TEXT("M_V2_Detailed_Skin") },
        { TEXT("M_Stage5_Hair"), TEXT("M_V2_Detailed_Hair") },
        { TEXT("M_Stage5_Eyes"), TEXT("M_V2_Detailed_Eyes") },
        { TEXT("M_Stage5_Lower"), TEXT("M_V2_Detailed_Lower") },
        { TEXT("M_Stage5_Upper"), TEXT("M_V2_Detailed_Upper") }
    };
    TestEqual(TEXT("Opponent stays within five material slots"), Mesh->GetMaterials().Num(), 5);
    for (const auto& Entry : ExpectedMaterials)
    {
        const int32 Index = Mesh->GetMaterials().IndexOfByPredicate([&](const FSkeletalMaterial& Slot)
            { return Slot.MaterialSlotName == Entry.Key; });
        if (!TestTrue(*FString::Printf(TEXT("Named slot %s survives reimport"), *Entry.Key.ToString()), Mesh->GetMaterials().IsValidIndex(Index))) continue;
        UMaterialInterface* Material = Mesh->GetMaterials()[Index].MaterialInterface;
        if (TestNotNull(TEXT("Slot has its authored material"), Material))
        {
            TestEqual(TEXT("Slot resolves by name rather than import order"), Material->GetFName(), Entry.Value);
            TestEqual(TEXT("No translucent eyelash/material cost"), Material->GetBlendMode(), BLEND_Opaque);
        }
    }
    const FSkeletalMeshRenderData* Data = Mesh->GetResourceForRendering();
    if (!TestNotNull(TEXT("Opponent render data exists"), Data)) return false;
    TestEqual(TEXT("Practical second LOD is present"), Data->LODRenderData.Num(), 2);
    int32 BaseTriangles = 0;
    for (int32 LOD = 0; LOD < Data->LODRenderData.Num(); ++LOD)
    {
        int32 Triangles = 0;
        for (const FSkelMeshRenderSection& Section : Data->LODRenderData[LOD].RenderSections) Triangles += Section.NumTriangles;
        AddInfo(FString::Printf(TEXT("Detailed opponent LOD%d: %d rendered triangles, %d vertices, %d sections"),
            LOD, Triangles, Data->LODRenderData[LOD].GetNumVertices(), Data->LODRenderData[LOD].RenderSections.Num()));
        if (LOD == 0)
        {
            BaseTriangles = Triangles;
            TestEqual(TEXT("Base LOD retains the 50,279-triangle authored derivative"), Triangles, 50279);
        }
        else TestTrue(TEXT("LOD1 actually reduces geometry"), Triangles > 0 && Triangles < BaseTriangles);
    }
    return true;
}
#endif
