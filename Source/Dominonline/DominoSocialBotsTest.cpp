#if WITH_DEV_AUTOMATION_TESTS
#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

struct FDominoSocialBotsTestAccessor
{
    static void Setup(ADominoGameMode& Mode, ADominoGameState& State)
    {
        Mode.TestGameStateOverride = &State;
        Mode.bSeatSelectionTestOverride = true;
        Mode.RefreshPublicGameState();
    }
    static void Join(ADominoGameMode& Mode, ADominoGameState& State, ADominoPlayerController& PC, ADominoPlayerState& PS)
    {
        PC.SetPlayerState(&PS);
        State.AddPlayerState(&PS);
        Mode.HandleControllerJoined(&PC);
    }
    static void Host(ADominoGameMode& Mode, ADominoPlayerController& PC, ADominoPlayerState& PS)
    {
        Mode.LobbyHost = &PC;
        PS.bLobbyHost = true;
        Mode.RefreshPublicGameState();
    }
    static void Leave(ADominoGameMode& Mode, ADominoGameState& State, ADominoPlayerController& PC, ADominoPlayerState& PS)
    {
        Mode.HandleControllerLeaving(&PC);
        State.RemovePlayerState(&PS);
    }
    static bool Intentional(const ADominoGameMode& Mode, int32 Seat) { return Mode.bIntentionalBotSeats[Seat]; }
    static void Turn(ADominoGameMode& Mode, int32 Seat) { Mode.TurnState.Initialize(Seat); }
    static void ListenFixture(ADominoGameMode& Mode, bool Enable) { Mode.bSeatSelectionTestOverride = Enable; }
};

namespace DominoSocialBotsTestPrivate
{
    struct FWorldFixture
    {
        UWorld* World;
        ADominoGameMode* Mode;
        ADominoGameState* State;
        TArray<ADominoPlayerController*> Controllers;
        TArray<ADominoPlayerState*> Players;
        FWorldFixture()
        {
            World = NewObject<UWorld>(GetTransientPackage());
            World->WorldType = EWorldType::GamePreview;
            GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
            World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
                .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
            Mode = World->SpawnActor<ADominoGameMode>();
            State = World->SpawnActor<ADominoGameState>();
            FDominoSocialBotsTestAccessor::Setup(*Mode, *State);
        }
        ~FWorldFixture()
        {
            World->CleanupWorld();
            GEngine->DestroyWorldContext(World);
            World->ReleasePhysicsScene();
        }
        void AddHuman(int32 Seat)
        {
            auto* PC = World->SpawnActor<ADominoPlayerController>();
            auto* PS = World->SpawnActor<ADominoPlayerState>();
            FDominoSocialBotsTestAccessor::Join(*Mode, *State, *PC, *PS);
            Controllers.Add(PC);
            Players.Add(PS);
            if (Controllers.Num() == 1) FDominoSocialBotsTestAccessor::Host(*Mode, *PC, *PS);
            if (Seat != INDEX_NONE) Mode->RequestLobbySeat(PC, Seat);
        }
    };
}

// Catches trusting a mirrored host flag, filling an unseated connected human's
// chosen place, starting a Cloudflare room, and modifying ordinary four-human starts.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialBotsAuthority,
    "Dominonline.Social.Bots.HostAuthorization",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialBotsAuthority::RunTest(const FString&)
{
    using namespace DominoSocialBotsTestPrivate;
    FWorldFixture F;
    TestFalse(TEXT("No human cannot start with bots"), F.Mode->TryStartLobbyWithBots(nullptr).IsSuccess());
    F.AddHuman(INDEX_NONE);
    TestFalse(TEXT("An unseated host cannot fill all four seats"), F.Mode->TryStartLobbyWithBots(F.Controllers[0]).IsSuccess());
    F.Mode->RequestLobbySeat(F.Controllers[0], 0);
    F.AddHuman(2);
    F.Players[1]->bLobbyHost = true;
    TestFalse(TEXT("Mirroring a host flag does not authorize a guest"), F.Mode->TryStartLobbyWithBots(F.Controllers[1]).IsSuccess());
    TestEqual(TEXT("Unauthorized start preserves the lobby"), F.Mode->GetGameplayPhase(), EDominoGameplayPhase::WaitingForPlayers);
    FDominoSocialBotsTestAccessor::ListenFixture(*F.Mode, false);
    TestFalse(TEXT("A world without a listen seat lobby cannot fill Cloudflare seats"), F.Mode->TryStartLobbyWithBots(F.Controllers[0]).IsSuccess());
    FDominoSocialBotsTestAccessor::ListenFixture(*F.Mode, true);
    F.AddHuman(INDEX_NONE);
    TestFalse(TEXT("A connected unseated human is never stranded by fill"), F.Mode->TryStartLobbyWithBots(F.Controllers[0]).IsSuccess());
    F.Mode->RequestLobbySeat(F.Controllers[2], 1);
    F.AddHuman(3);
    TestFalse(TEXT("Four humans use the existing ready/start flow"), F.Mode->TryStartLobbyWithBots(F.Controllers[0]).IsSuccess());
    for (int32 Seat = 0; Seat < 4; ++Seat)
        TestFalse(TEXT("Rejected fills do not mark any human as intentional bot"), FDominoSocialBotsTestAccessor::Intentional(*F.Mode, Seat));
    TestEqual(TEXT("Rejected fills preserve the previous bot level"), F.Mode->GetOfflineBotLevel(), 0);
    return true;
}

// Catches filling the wrong seats, silently waiting on four ready humans, or
// leaving bot scheduling disabled by the old seat-selection-only guard.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialBotsFill,
    "Dominonline.Social.Bots.OneTwoThreeHumans",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialBotsFill::RunTest(const FString&)
{
    using namespace DominoSocialBotsTestPrivate;
    const int32 Seats[] = {2, 0, 3};
    for (int32 Humans = 1; Humans <= 3; ++Humans)
    {
        FWorldFixture F;
        for (int32 I = 0; I < Humans; ++I) F.AddHuman(Seats[I]);
        F.Mode->SetLobbyReady(F.Controllers[0], true);
        TestTrue(TEXT("Eligible partial lobby advertises bot-fill"), F.State->bCanStartVsComputer);
        TestTrue(TEXT("Host starts immediately with the remaining seats as bots"), F.Mode->TryStartLobbyWithBots(F.Controllers[0]).IsSuccess());
        TestEqual(TEXT("Mixed room uses difficulty four"), F.Mode->GetOfflineBotLevel(), 4);
        TestEqual(TEXT("Existing deal still gives all seats 28 tiles"), F.Mode->GetTotalServerTileCount(), 28);
        TestEqual(TEXT("Bot seats do not inflate connected human count"), F.Mode->GetLobbyPlayerCount(), Humans);
        TestTrue(TEXT("Starting does not rewrite an existing human Ready flag"), F.Players[0]->bLobbyReady);
        if (Humans > 1) TestFalse(TEXT("Starting does not mark other humans Ready"), F.Players[1]->bLobbyReady);
        for (int32 Seat = 0; Seat < 4; ++Seat)
        {
            bool bHuman = false;
            for (int32 I = 0; I < Humans; ++I) bHuman |= Seats[I] == Seat;
            TestEqual(TEXT("Only empty seats are intentional bots"), FDominoSocialBotsTestAccessor::Intentional(*F.Mode, Seat), !bHuman);
            TestEqual(TEXT("Public bot control agrees with the actual seat owner"), F.State->PublicSeatBotControlled[Seat], !bHuman);
            if (!bHuman)
            {
                FDominoSocialBotsTestAccessor::Turn(*F.Mode, Seat);
                TestTrue(TEXT("Intentional bot can act in the mixed room"), F.Mode->ShouldBotActForCurrentTurn(Seat));
            }
        }
        TestFalse(TEXT("Repeated bot-fill cannot restart a live match"), F.Mode->TryStartLobbyWithBots(F.Controllers[0]).IsSuccess());
    }
    return true;
}

// Exercises the existing trusted restore hook: a human's exact seat and hand
// survive disconnect while the original intentional bot seats remain bots.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialBotsReconnect,
    "Dominonline.Social.Bots.HumanSeatReconnect",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialBotsReconnect::RunTest(const FString&)
{
    using namespace DominoSocialBotsTestPrivate;
    FWorldFixture F;
    F.AddHuman(2);
    F.AddHuman(0);
    if (!TestTrue(TEXT("Mixed fixture starts"), F.Mode->TryStartLobbyWithBots(F.Controllers[0]).IsSuccess())) return false;
    TArray<FDominoTile> OriginalHand;
    F.Mode->GetServerHandForSeat(0, OriginalHand);
    FDominoSocialBotsTestAccessor::Leave(*F.Mode, *F.State, *F.Controllers[1], *F.Players[1]);
    TestTrue(TEXT("A disconnected human uses existing temporary bot control"), F.State->PublicSeatBotControlled[0]);
    TestFalse(TEXT("Disconnect never converts the human to an intentional bot"), FDominoSocialBotsTestAccessor::Intentional(*F.Mode, 0));
    auto* PC = F.World->SpawnActor<ADominoPlayerController>();
    auto* PS = F.World->SpawnActor<ADominoPlayerState>();
    PC->SetPlayerState(PS);
    F.State->AddPlayerState(PS);
    TestFalse(TEXT("A reconnect cannot steal an intentional bot seat"), F.Mode->TryRestoreDisconnectedSeat(PC, 1));
    TestTrue(TEXT("Trusted restore returns the human to the exact original seat"), F.Mode->TryRestoreDisconnectedSeat(PC, 0));
    TestEqual(TEXT("Restored player owns seat zero"), PS->SeatIndex, 0);
    TestFalse(TEXT("Restored human no longer has bot control"), F.State->PublicSeatBotControlled[0]);
    TestTrue(TEXT("Original empty seat stays an intentional bot"), F.State->PublicSeatBotControlled[1]);
    TestEqual(TEXT("Private hand is restored without redealing"), PS->PrivateHand.Num(), OriginalHand.Num());
    for (int32 I = 0; I < OriginalHand.Num() && I < PS->PrivateHand.Num(); ++I)
        TestTrue(TEXT("Each restored tile matches the original hand"), PS->PrivateHand[I] == OriginalHand[I]);
    return true;
}
#endif
