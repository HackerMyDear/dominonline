#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
#include "DominoMainMenuWidget.h"
#include "DominoPlayerController.h"
#include "DominoViewRig.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineGiftSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineSocialSubsystem.h"
#include "DominonlineSocialWidget.h"
#include "UObject/UObjectIterator.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Rendered screenshots of the code-free friends-vs-bots flow on the real main menu.
// Every account/social request is answered from memory; no HTTP, no match transport.
namespace DominoFvbVisual
{
    class FMemorySession final : public IDominonlineSessionStore
    {
    public:
        bool Load(FString&) override { return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return true; }
    };
    class FMemoryGiftIntent final : public IDominonlineGiftIntentStore
    {
    public:
        bool Load(const FString&, FDominonlineGiftIntent& Out, bool& Exists) override { Out = {}; Exists = false; return true; }
        bool Save(const FDominonlineGiftIntent&) override { return true; }
        bool Clear(const FString&) override { return true; }
    };
    class FTransport final : public IDominonlineAccountTransport
    {
        struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Complete; };
        TArray<FPending> Pending;
    public:
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,
            const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
        { Pending.Add({Kind, MoveTemp(Complete)}); return nullptr; }
        bool Reply(EDominonlineAccountRequest Kind, const FString& Json)
        {
            const int32 Index = Pending.IndexOfByPredicate([&](const auto& P) { return P.Kind == Kind; });
            if (Index == INDEX_NONE) return false;
            auto P = MoveTemp(Pending[Index]); Pending.RemoveAt(Index);
            P.Complete({true, 200, Json}); return true;
        }
        // Stale requests from before sign-in are ignored by their owners; answer all of them.
        bool ReplyAll(EDominonlineAccountRequest Kind, const FString& Json)
        {
            bool bAny = false;
            while (Reply(Kind, Json)) bAny = true;
            return bAny;
        }
    };

    FString FriendsJson()
    {
        return TEXT("{\"friends\":["
            "{\"id\":\"11111111-1111-4111-8111-111111111111\",\"friend_id\":\"22222222-2222-4222-8222-222222222222\",\"display_name\":\"Leyla\",\"player_number\":30517744,\"level\":4,\"online\":false,\"status\":\"accepted\",\"direction\":\"accepted\"},"
            "{\"id\":\"33333333-3333-4333-8333-333333333333\",\"friend_id\":\"44444444-4444-4444-8444-444444444444\",\"display_name\":\"Sənan\",\"player_number\":71902368,\"level\":7,\"online\":true,\"status\":\"accepted\",\"direction\":\"accepted\"},"
            "{\"id\":\"55555555-5555-4555-8555-555555555555\",\"friend_id\":\"66666666-6666-4666-8666-666666666666\",\"display_name\":\"Rəşad\",\"player_number\":56640219,\"level\":5,\"online\":true,\"status\":\"accepted\",\"direction\":\"accepted\"}]}");
    }
    FString InvitesJson()
    {
        const FString Expires = (FDateTime::UtcNow() + FTimespan::FromMinutes(9)).ToIso8601();
        return TEXT("{\"invites\":[{\"id\":\"77777777-7777-4777-8777-777777777777\",\"kind\":\"friends_vs_bots\",\"from_user\":\"44444444-4444-4444-8444-444444444444\",\"from_display_name\":\"Sənan\",\"expires_at\":\"")
            + Expires + TEXT("\"}]}");
    }

    class FPreview final : public IAutomationLatentCommand
    {
        FAutomationTestBase* Test;
        TSharedRef<FTransport> Transport = MakeShared<FTransport>();
        TWeakObjectPtr<ADominoPlayerController> Controller;
        TWeakObjectPtr<UDominoMainMenuWidget> Menu;
        TWeakObjectPtr<UDominonlineSocialSubsystem> Social;
        TWeakObjectPtr<UDominonlineAccountSubsystem> Account;
        TWeakObjectPtr<UDominonlineSocialWidget> Sheet;
        FDelegateHandle ScreenshotHandle;
        const double Deadline = FPlatformTime::Seconds() + 150.;
        double Next = 0.;
        int32 Step = 0;
        int32 Saved = 0;
        bool bWaiting = false;
        bool bSaved = false;
        FString CapturePath;
        const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("FvbInvite/Screens"));

        void Received(int32 Width, int32 Height, const TArray<FColor>& Pixels)
        {
            if (!bWaiting) return;
            TArray64<uint8> Png;
            FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
            if (Test->TestTrue(*FString::Printf(TEXT("Saved %s"), *CapturePath), !Png.IsEmpty() && FFileHelper::SaveArrayToFile(Png, *CapturePath))) ++Saved;
            bSaved = true;
        }
        void Capture(const TCHAR* Name)
        {
            CapturePath = Output / (FString(Name) + TEXT(".png"));
            bWaiting = true; bSaved = false;
            FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
        }
        void Call(UObject* Target, const TCHAR* Function)
        {
            if (auto* Fn = Target ? Target->FindFunction(Function) : nullptr) Target->ProcessEvent(Fn, nullptr);
            else Test->AddError(FString::Printf(TEXT("Missing function %s"), Function));
        }
        bool Finish()
        {
            if (ScreenshotHandle.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(ScreenshotHandle); ScreenshotHandle.Reset(); }
            if (Account.IsValid()) Account->Logout();
            return true;
        }
    public:
        explicit FPreview(FAutomationTestBase* InTest) : Test(InTest) {}
        ~FPreview() { Finish(); }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline) { Test->AddError(TEXT("FvB preview timed out.")); return Finish(); }
            if (bWaiting) { if (!bSaved) return false; bWaiting = false; ++Step; Next = Now + .8; return false; }
            if (Now < Next) return false;
            if (Step == 0)
            {
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.WorldType == EWorldType::Game && Context.World())
                        if (auto* PC = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController())) Controller = PC;
                if (!Controller.IsValid() || !Controller->GetMainMenuWidget() || !Controller->GetViewRig()) return false;
                auto* Instance = Controller->GetGameInstance();
                Account = Instance->GetSubsystem<UDominonlineAccountSubsystem>();
                Account->InstallTestServices(Transport, MakeShared<FMemorySession>());
                Instance->GetSubsystem<UDominonlineGiftSubsystem>()->InstallForTest(Account.Get(),
                    Instance->GetSubsystem<UDominonlineInventorySubsystem>(), MakeShared<FMemoryGiftIntent>());
                const FString User = TEXT("88888888-8888-4888-8888-888888888888");
                Account->Login(TEXT("fvb@example.invalid"), TEXT("fixture-password"));
                Transport->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"fvb.fixture.token\",\"refresh_token\":\"fvb-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *User));
                Transport->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"aysel\",\"display_name\":\"Aysel\",\"level\":6,\"xp\":520,\"coins\":1500,\"player_number\":48213907}]"), *User));
                Transport->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
                Transport->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":6,\"total_xp\":520,\"level_start_xp\":500,\"next_level\":7,\"next_level_xp\":650}]"));
                Social = Instance->GetSubsystem<UDominonlineSocialSubsystem>();
                if (!Test->TestTrue(TEXT("Fixture account makes the friends system available"), Social.IsValid() && Social->IsAvailable())) return Finish();
                Menu = Controller->GetMainMenuWidget();
                Controller->GetViewRig()->SkipMenuIntro();
                IFileManager::Get().MakeDirectory(*Output, true);
                ScreenshotHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FPreview::Received);
                Step = 1; Next = Now + 5.; return false;
            }
            if (!Menu.IsValid() || !Social.IsValid()) { Test->AddError(TEXT("Menu disappeared.")); return Finish(); }
            switch (Step)
            {
            case 1: // Open "Dostla botlara qarşı" and answer its friends-list request.
                Call(Menu.Get(), TEXT("HandleFriendsVsBotsClicked"));
                Next = Now + .3; ++Step; return false;
            case 2:
                Test->TestTrue(TEXT("Friends list answered"), Transport->ReplyAll(EDominonlineAccountRequest::FriendsList, FriendsJson()));
                Test->AddInfo(FString::Printf(TEXT("Social message after friends reply: '%s', busy=%d"), *Social->GetMessage(), Account->IsBusy() ? 1 : 0));
                Test->TestEqual(TEXT("Three friends loaded"), Social->GetFriends().Num(), 3);
                Next = Now + 1.; ++Step; return false;
            case 3: Capture(TEXT("01_DostlaBotlaraQarsi")); return false;
            case 4: // Code fallback, expanded.
                Call(Menu.Get(), TEXT("HandleToggleFriendsVsBotsCode"));
                Next = Now + .8; ++Step; return false;
            case 5: Capture(TEXT("02_KodlaQosul")); return false;
            case 6: // Back to the home screen; an invite arrives.
                Call(Menu.Get(), TEXT("HandleToggleFriendsVsBotsCode"));
                Menu->ClosePanelForTest();
                // The social ticker polls invites on the main menu; answer that pending request.
                Next = Now + .3; ++Step; return false;
            case 7:
                Test->TestTrue(TEXT("Invite list answered"), Transport->ReplyAll(EDominonlineAccountRequest::RoomInviteList, InvitesJson()));
                Test->TestEqual(TEXT("One invite loaded"), Social->GetInvites().Num(), 1);
                Next = Now + 1.5; ++Step; return false;
            case 8: Capture(TEXT("03_DevetBanneri")); return false;
            case 9: // Friends sheet with the player's own ID and the number field.
                Test->TestEqual(TEXT("Profile carries the player ID"), Account->GetProfile().PlayerNumber, int64(48213907));
                Social->ShowFriends();
                Next = Now + .3; ++Step; return false;
            case 10:
                Transport->ReplyAll(EDominonlineAccountRequest::FriendsList, FriendsJson());
                Test->TestTrue(TEXT("Friend rows carry player IDs"), Social->GetFriends().Num() == 3 && Social->GetFriends()[0].PlayerNumber > 0);
                Next = Now + 1.; ++Step; return false;
            case 11: Capture(TEXT("04_DostlarID")); return false;
            case 12: // Safety menu for a friend ("..."): block / report.
                for (TObjectIterator<UDominonlineSocialWidget> It; It; ++It)
                    if (It->IsInViewport()) Sheet = *It;
                if (!Test->TestTrue(TEXT("Friends sheet is open"), Sheet.IsValid())) return Finish();
                Sheet->Act(TEXT("more"), TEXT("22222222-2222-4222-8222-222222222222"));
                Next = Now + .8; ++Step; return false;
            case 13: Capture(TEXT("05_BloklaSikayet")); return false;
            case 14:
                Sheet->Act(TEXT("open_report"), FString());
                Next = Now + .8; ++Step; return false;
            case 15: Capture(TEXT("06_SikayetSebebi")); return false;
            case 16: // Computer ladder: every level open, owner-chosen names and per-level rewards.
                Social->HideFriends();
                Menu->ShowComputerLevelsForTest();
                Next = Now + 1.; ++Step; return false;
            case 17: Capture(TEXT("07_KompyuterMerheleleri")); return false;
            default:
                Social->HideFriends();
                Test->TestEqual(TEXT("Seven screenshots saved"), Saved, 7);
                return Finish();
            }
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFvbInviteVisualPreview, "Dominonline.Social.FriendsVsBots.VisualPreview",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FDominoFvbInviteVisualPreview::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(DominoFvbVisual::FPreview(this));
    return true;
}
#endif
