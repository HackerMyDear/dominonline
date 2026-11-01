#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
#include "DominonlineAccountSubsystem.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominoMainMenuWidget.h"
#include "DominoPlayerController.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "DominonlineTournamentTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GenericPlatform/GenericApplication.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"

struct FDominoFriendRoomVisualTestAccessor
{
    static UScrollBox* Scroll(UDominoMainMenuWidget& Menu) { return Menu.PanelScroll; }
    static UBorder* Panel(UDominoMainMenuWidget& Menu) { return Menu.PanelBorder; }
    static UTextBlock* Message(UDominoMainMenuWidget& Menu) { return Menu.PanelBodyText; }
    static UTextBlock* Selection(UDominoMainMenuWidget& Menu) { return Menu.SelectedRoomText; }
    static UTextBlock* JoinFeedback(UDominoMainMenuWidget& Menu) { return Menu.JoinRoomFeedbackText; }
    static UButton* Back(UDominoMainMenuWidget& Menu) { return Menu.PanelBackButton; }
    static UDominoFriendRoomButton* RoomButton(UDominoMainMenuWidget& Menu, int32 Index)
    { return Menu.RoomSelectionButtons.IsValidIndex(Index) ? Menu.RoomSelectionButtons[Index].Get() : nullptr; }
    static void KeyboardShown(UDominoMainMenuWidget& Menu, const FPlatformRect& Rect) { Menu.HandleMenuKeyboardShown(Rect); }
    static void KeyboardHidden(UDominoMainMenuWidget& Menu) { Menu.HandleMenuKeyboardHidden(); }
};

namespace DominonlineFriendRoomVisual
{
    class FMemoryStore final : public IDominonlineSessionStore
    {
    public:
        bool Load(FString&) override { return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return true; }
    };

    class FTransport final : public IDominonlineAccountTransport
    {
        struct FPending { EDominonlineAccountRequest Kind; FString Body; FDominonlineHttpCompletion Complete; };
        TArray<FPending> Pending;
    public:
        int32 JoinRequests = 0;
        int32 CreateRequests = 0;
        FString LastJoinBody;
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,
            const FString& Body, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
        {
            if (Kind == EDominonlineAccountRequest::FriendRoomJoin) { ++JoinRequests; LastJoinBody = Body; }
            if (Kind == EDominonlineAccountRequest::FriendRoomCreate) ++CreateRequests;
            Pending.Add({Kind, Body, MoveTemp(Complete)});
            return nullptr;
        }
        bool Reply(EDominonlineAccountRequest Kind, const FString& Json)
        {
            const int32 Index = Pending.IndexOfByPredicate([&](const FPending& Request) { return Request.Kind == Kind; });
            if (Index == INDEX_NONE) return false;
            auto Request = MoveTemp(Pending[Index]);
            Pending.RemoveAt(Index);
            Request.Complete({true, 200, Json});
            return true;
        }
    };

    FString RoomsJson()
    {
        return FString::Printf(TEXT("{\"rooms\":["
            "{\"id\":\"22222222-2222-4222-8222-222222222222\",\"name\":\"Dostların masası\",\"code\":\"ABC234\","
            "\"host_display_name\":\"Rəşad\",\"player_count\":2,\"status\":\"open\",\"expires_at\":\"%s\"},"
            "{\"id\":\"33333333-3333-4333-8333-333333333333\",\"name\":\"Çay evi\",\"code\":\"DEF567\","
            "\"host_display_name\":\"Elnur\",\"player_count\":4,\"status\":\"playing\",\"expires_at\":\"%s\"}]}"),
            *(FDateTime::UtcNow() + FTimespan::FromMinutes(1)).ToIso8601(),
            *(FDateTime::UtcNow() + FTimespan::FromMinutes(1)).ToIso8601());
    }

    class FRenderedCommand final : public IAutomationLatentCommand
    {
        FAutomationTestBase* Test;
        TWeakObjectPtr<ADominoPlayerController> Controller;
        TWeakObjectPtr<UDominonlineAccountSubsystem> Account;
        TWeakObjectPtr<UDominoMainMenuWidget> Menu;
        TWeakObjectPtr<UDominonlineFriendRoomSubsystem> Rooms;
        TSharedPtr<FTransport> Transport;
        double Deadline = FPlatformTime::Seconds() + 120;
        double Next = 0;
        int32 Step = 0;
        int32 Orientation = 0;
        bool bMockInstalled = false;
        FIntPoint ExpectedViewport;
        FIntPoint OriginalViewport;

        template<class T> T* Widget(const TCHAR* Name) const
        {
            return Menu.IsValid() ? Cast<T>(Menu->GetWidgetFromName(FName(Name))) : nullptr;
        }

        bool Click(const TCHAR* Name)
        {
            UButton* Button = Widget<UButton>(Name);
            if (!Test->TestNotNull(*FString::Printf(TEXT("Rendered button exists: %s"), Name), Button)) return false;
            Button->OnClicked.Broadcast();
            return true;
        }

        bool Fill(const TCHAR* Name, const FString& Text)
        {
            auto* Input = Widget<UEditableTextBox>(Name);
            if (!Test->TestNotNull(*FString::Printf(TEXT("Rendered input exists: %s"), Name), Input)) return false;
            Input->SetText(FText::FromString(Text));
            // SetText is a programmatic assignment and does not consistently
            // invoke the UMG change delegate.  Dispatch the same notification
            // that a player typing in the field produces.
            Input->OnTextChanged.Broadcast(Input->GetText());
            return true;
        }

        void Resize(FIntPoint Size)
        {
            ExpectedViewport = Size;
            Controller->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"), Size.X, Size.Y), false);
            Controller->ApplyPresentationViewport(Size);
            Next = FPlatformTime::Seconds() + 2;
        }

        void Capture(const TCHAR* State)
        {
            int32 Width = 0, Height = 0;
            Controller->GetViewportSize(Width, Height);
            Test->TestEqual(TEXT("Actual rendered viewport width matches the fixture"), Width, ExpectedViewport.X);
            Test->TestEqual(TEXT("Actual rendered viewport height matches the fixture"), Height, ExpectedViewport.Y);
            const FString Name = FString::Printf(TEXT("%02d_%s_%s_%dx%d.png"), Orientation * 3 +
                (FString(State) == TEXT("CreateRoom") ? 1 : FString(State) == TEXT("JoinList") ? 2 : 3),
                State, Orientation == 0 ? TEXT("Portrait") : TEXT("Landscape"), Width, Height);
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(
                FPaths::ProjectSavedDir(), TEXT("FriendRoomsValidation/Screens"), Name)), true, false);
            Next = FPlatformTime::Seconds() + 1.5;
        }

        void CheckGeometry(UWidget* Child, bool bCheckVertical, const TCHAR* Label)
        {
            auto* Scroll = FDominoFriendRoomVisualTestAccessor::Scroll(*Menu);
            if (!Test->TestNotNull(TEXT("Room panel has a scrolling viewport"), Scroll)
                || !Test->TestNotNull(Label, Child)) return;
            const FGeometry& Clip = Scroll->GetCachedGeometry();
            const FGeometry& Geometry = Child->GetCachedGeometry();
            const FVector2D ClipMin = Clip.GetAbsolutePosition(), ClipMax = ClipMin + Clip.GetAbsoluteSize();
            const FVector2D Min = Geometry.GetAbsolutePosition(), Max = Min + Geometry.GetAbsoluteSize();
            const bool HasSize = Geometry.GetLocalSize().X > 0 && Geometry.GetLocalSize().Y > 0;
            Test->TestTrue(*FString::Printf(TEXT("%s is laid out and fits the room panel horizontally"), Label),
                HasSize && Min.X >= ClipMin.X - 2 && Max.X <= ClipMax.X + 2);
            if (bCheckVertical)
                Test->TestTrue(*FString::Printf(TEXT("%s is reachable without clipping above/below the scroll viewport"), Label),
                    HasSize && Min.Y >= ClipMin.Y - 2 && Max.Y <= ClipMax.Y + 2);
        }

        void ScrollTo(UWidget* Child)
        {
            if (auto* Scroll = FDominoFriendRoomVisualTestAccessor::Scroll(*Menu))
                Scroll->ScrollWidgetIntoView(Child, false, EDescendantScrollDestination::IntoView, 4.f);
            Next = FPlatformTime::Seconds() + 0.6;
        }

        void LoginFixture()
        {
            const FString Id = TEXT("11111111-1111-4111-8111-111111111111");
            Account->Login(TEXT("friend-room-visual@example.invalid"), TEXT("visual-fixture-password"));
            Transport->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"visual.fixture.token\",\"refresh_token\":\"visual-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *Id));
            Transport->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"friend_fixture\",\"display_name\":\"Sənan\",\"level\":5,\"xp\":425,\"coins\":2000}]"), *Id));
            Transport->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
            Transport->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
            Test->TestTrue(TEXT("Rendered menu authentication is an isolated memory fixture"), Account->IsReady());
        }

        bool Finish()
        {
            if (Menu.IsValid()) FDominoFriendRoomVisualTestAccessor::KeyboardHidden(*Menu);
            if (bMockInstalled && Rooms.IsValid()) Rooms->LeaveRoom();
            if (bMockInstalled && Account.IsValid()) Account->Logout();
            if (Controller.IsValid() && OriginalViewport.X > 0 && OriginalViewport.Y > 0)
                Controller->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"), OriginalViewport.X, OriginalViewport.Y), false);
            return true;
        }
    public:
        explicit FRenderedCommand(FAutomationTestBase* InTest) : Test(InTest) {}
        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline) { Test->AddError(TEXT("Friend room rendered fixture timed out.")); return Finish(); }
            if (Now < Next) return false;
            if (Step == 0)
            {
                if (!GEngine) return false;
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.World() && Context.WorldType == EWorldType::Game)
                        Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
                Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
                Rooms = Controller->GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>();
                for (TObjectIterator<UDominoMainMenuWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->GetGameInstance() == Controller->GetGameInstance() && It->IsInViewport()) Menu = *It;
                if (!Account.IsValid() || !Rooms.IsValid() || !Menu.IsValid()) return false;
                if (!Test->TestEqual(TEXT("Visual fixture runs the real cafe map"), Controller->GetWorld()->GetOutermost()->GetName(), FString(TEXT("/Game/Maps/CafeGameplay_V2")))) return Finish();
                if (!Test->TestEqual(TEXT("Visual fixture starts in the standalone frontend"), Controller->GetNetMode(), NM_Standalone)) return Finish();
                Controller->GetViewportSize(OriginalViewport.X, OriginalViewport.Y);
                IFileManager::Get().MakeDirectory(*FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("FriendRoomsValidation/Screens")), true);
                Transport = MakeShared<FTransport>();
                Account->InstallTestServices(Transport.ToSharedRef(), MakeShared<FMemoryStore>());
                bMockInstalled = true;
                LoginFixture();
                Resize(FIntPoint(540, 960));
            }
            else if (Step == 1)
            {
                if (!Click(TEXT("HostGame")) || !Fill(TEXT("RoomNameInput"), TEXT("Dostların masası"))
                    || !Fill(TEXT("HostRoomPasswordInput"), TEXT("1234"))) return Finish();
                Test->TestEqual(TEXT("Host button opens the named room form"), Menu->GetLastPanelName(), FString(TEXT("CREATE ROOM")));
                auto* Password = Widget<UEditableTextBox>(TEXT("HostRoomPasswordInput"));
                Test->TestTrue(TEXT("Host password is masked by default"), Password->GetIsPassword());
                Click(TEXT("HostPasswordVisibility"));
                Test->TestFalse(TEXT("Host can reveal the password deliberately"), Password->GetIsPassword());
                Click(TEXT("HostPasswordVisibility"));
                if (auto* Scroll = FDominoFriendRoomVisualTestAccessor::Scroll(*Menu)) Scroll->ScrollToStart();
                Next = Now + 0.8;
            }
            else if (Step == 2)
            {
                CheckGeometry(Widget<UEditableTextBox>(TEXT("RoomNameInput")), true, TEXT("Room name input"));
                CheckGeometry(Widget<UEditableTextBox>(TEXT("HostRoomPasswordInput")), true, TEXT("Host password input"));
                CheckGeometry(Widget<UButton>(TEXT("CreateFriendRoom")), true, TEXT("Create room action visible without scrolling"));
                Capture(TEXT("CreateRoom"));
            }
            else if (Step == 3) { ScrollTo(Widget<UButton>(TEXT("CreateFriendRoom"))); }
            else if (Step == 4)
            {
                CheckGeometry(Widget<UButton>(TEXT("CreateFriendRoom")), true, TEXT("Create room action"));
                auto* Back = FDominoFriendRoomVisualTestAccessor::Back(*Menu);
                if (!Test->TestNotNull(TEXT("Host form has a back action"), Back)) return Finish();
                Back->OnClicked.Broadcast();
                Test->TestTrue(TEXT("Leaving host form clears the typed password"), Widget<UEditableTextBox>(TEXT("HostRoomPasswordInput"))->GetText().IsEmpty());
                if (!Click(TEXT("JoinGame"))) return Finish();
                Test->TestTrue(TEXT("Room search enters a pending mocked request"), Rooms->IsBusy());
                auto* RoomListBack = FDominoFriendRoomVisualTestAccessor::Back(*Menu);
				Test->TestTrue(TEXT("Back can cancel a pending room-list request"), RoomListBack->GetIsEnabled());
                RoomListBack->OnClicked.Broadcast();
                Test->TestFalse(TEXT("Cancelling the room list clears the busy state"), Rooms->IsBusy());
                Test->TestFalse(TEXT("Cancelling the room list returns to the main menu"), Menu->IsShowingSubPanel());
                if (!Click(TEXT("JoinGame"))) return Finish();
                Test->TestTrue(TEXT("A fresh room-list request starts after cancellation"), Rooms->IsBusy());
                // The first response belongs to the cancelled request. Generation
                // checking must ignore it while the new request remains pending.
                if (!Test->TestTrue(TEXT("Cancelled room-list response is accepted by the mock transport"), Transport->Reply(EDominonlineAccountRequest::FriendRoomList, RoomsJson()))) return Finish();
                Test->TestTrue(TEXT("Cancelled room-list response cannot finish the new request"), Rooms->IsBusy());
                if (!Test->TestTrue(TEXT("Fresh public room list request uses only the mock transport"), Transport->Reply(EDominonlineAccountRequest::FriendRoomList, RoomsJson()))) return Finish();
                Test->TestEqual(TEXT("The rendered list uses two real parsed public summaries"), Rooms->GetRooms().Num(), 2);
                if (auto* Scroll = FDominoFriendRoomVisualTestAccessor::Scroll(*Menu)) Scroll->ScrollToStart();
                Next = Now + 0.8;
            }
            else if (Step == 5)
            {
				if (!Fill(TEXT("RoomCodeInput"), TEXT("ABC")) || !Fill(TEXT("JoinRoomPasswordInput"), TEXT("1234"))
					|| !Click(TEXT("ConnectRoom"))) return Finish();
				Test->TestTrue(TEXT("Correcting an incomplete invite code keeps the typed password"),
					Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->GetText().ToString() == TEXT("1234")
					&& Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->GetIsPassword());
				if (!Fill(TEXT("RoomCodeInput"), TEXT(""))) return Finish();
				Test->TestTrue(TEXT("Changing the invite code clears stale local feedback"),
					FDominoFriendRoomVisualTestAccessor::JoinFeedback(*Menu)->GetVisibility() == ESlateVisibility::Collapsed);
				if (auto* Scroll = FDominoFriendRoomVisualTestAccessor::Scroll(*Menu)) Scroll->ScrollToStart();
                CheckGeometry(Widget<UEditableTextBox>(TEXT("RoomSearchInput")), true, TEXT("Room search input"));
                CheckGeometry(Widget<UButton>(TEXT("ConnectRoom")), true, TEXT("Join action visible before browsing rooms"));
				Test->TestNotNull(TEXT("Public room list exists"), Widget<UScrollBox>(TEXT("FriendRoomList")));
                auto* Open = FDominoFriendRoomVisualTestAccessor::RoomButton(*Menu, 0);
                auto* Playing = FDominoFriendRoomVisualTestAccessor::RoomButton(*Menu, 1);
                Test->TestTrue(TEXT("Open room can be selected"), Open && Open->GetIsEnabled());
                Test->TestTrue(TEXT("Playing room prevents selection"), Playing && !Playing->GetIsEnabled());
                Capture(TEXT("JoinList"));
            }
            else if (Step == 6)
            {
                auto* Open = FDominoFriendRoomVisualTestAccessor::RoomButton(*Menu, 0);
                if (!Test->TestNotNull(TEXT("Public room selection action exists"), Open)) return Finish();
                Open->OnClicked.Broadcast();
                Test->TestEqual(TEXT("Choosing a public room fills its short code"), Widget<UEditableTextBox>(TEXT("RoomCodeInput"))->GetText().ToString(), FString(TEXT("ABC234")));
                Test->TestTrue(TEXT("Selected room name is displayed"), FDominoFriendRoomVisualTestAccessor::Selection(*Menu)->GetText().ToString().Contains(TEXT("Dostların masası")));
                if (!Fill(TEXT("JoinRoomPasswordInput"), TEXT("1235"))) return Finish();
                Test->TestTrue(TEXT("Guest password is masked"), Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->GetIsPassword());
                Click(TEXT("JoinPasswordVisibility"));
                Test->TestFalse(TEXT("Guest password visibility can be toggled"), Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->GetIsPassword());
                Click(TEXT("JoinPasswordVisibility"));
                if (!Click(TEXT("ConnectRoom"))) return Finish();
                Test->TestTrue(TEXT("Submitting clears and re-masks the guest password"),
                    Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->GetText().IsEmpty()
                    && Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->GetIsPassword());
				Test->TestTrue(TEXT("Duplicate submissions are blocked while checking the password"), Rooms->IsBusy()
					&& !FDominoFriendRoomVisualTestAccessor::Back(*Menu)->GetIsEnabled());
                auto Submitted = DominonlineTournamentProtocol::Object(Transport->LastJoinBody);
                FString SubmittedCode;
                Test->TestTrue(TEXT("Join request sends the selected short code"), Submitted && Submitted->TryGetStringField(TEXT("p_code"), SubmittedCode) && SubmittedCode == TEXT("ABC234"));
                if (!Test->TestTrue(TEXT("Wrong-password result uses the mock RPC"),
                    Transport->Reply(EDominonlineAccountRequest::FriendRoomJoin, TEXT("{\"error\":\"friend_room_wrong_password\"}")))) return Finish();
                Test->TestFalse(TEXT("Wrong password releases the form for retry"), Rooms->IsBusy());
                Test->TestTrue(TEXT("Wrong password remains in the frontend without travel"), Controller->GetNetMode() == NM_Standalone && Menu->IsShowingSubPanel());
                Next = Now + 0.8;
            }
            else if (Step == 7)
            {
                auto* Message = FDominoFriendRoomVisualTestAccessor::JoinFeedback(*Menu);
                Test->TestTrue(TEXT("Wrong-password feedback is friendly and visible in the actual form"),
                    Message && Message->GetText().ToString().Contains(TEXT("parolu yanlışdır")));
                CheckGeometry(Message, true, TEXT("Wrong-password message"));
                CheckGeometry(Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput")), true, TEXT("Guest password retry input beside feedback"));
                CheckGeometry(Widget<UButton>(TEXT("ConnectRoom")), true, TEXT("Join room action beside feedback"));
                Capture(TEXT("WrongPassword"));
            }
            else if (Step == 8) { ScrollTo(Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))); }
            else if (Step == 9)
            {
                CheckGeometry(Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput")), true, TEXT("Guest password retry input"));
                ScrollTo(Widget<UButton>(TEXT("ConnectRoom")));
            }
            else if (Step == 10)
            {
                CheckGeometry(Widget<UButton>(TEXT("ConnectRoom")), true, TEXT("Join room action"));
                if (Orientation == 0)
                {
                    Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->SetKeyboardFocus();
                    FDominoFriendRoomVisualTestAccessor::KeyboardShown(*Menu, FPlatformRect(0, 576, 540, 960));
                    ScrollTo(Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput")));
                }
                else Next = Now + 0.2;
            }
            else if (Step == 11)
            {
                if (Orientation == 0)
                {
                    CheckGeometry(Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput")), true, TEXT("Guest password above simulated keyboard"));
                    const auto* Panel = FDominoFriendRoomVisualTestAccessor::Panel(*Menu);
                    const FGeometry& Geometry = Panel->GetCachedGeometry();
                    const float Bottom = Geometry.GetAbsolutePosition().Y + Geometry.GetAbsoluteSize().Y;
                    const float Top = Menu->GetCachedGeometry().GetAbsolutePosition().Y;
                    Test->TestTrue(TEXT("Room panel remains above the simulated keyboard"), Bottom <= Top + 576.f + 2.f);
                    FDominoFriendRoomVisualTestAccessor::KeyboardHidden(*Menu);
                    Next = Now + 0.8;
                }
            }
            else if (Step == 12)
            {
                Fill(TEXT("JoinRoomPasswordInput"), TEXT("1234"));
                FDominoFriendRoomVisualTestAccessor::Back(*Menu)->OnClicked.Broadcast();
                Test->TestTrue(TEXT("Back clears guest passwords and restores the main menu"),
                    Widget<UEditableTextBox>(TEXT("JoinRoomPasswordInput"))->GetText().IsEmpty() && !Menu->IsShowingSubPanel());
				Test->TestTrue(TEXT("Back clears the selected invite for a fresh join form"),
					Widget<UEditableTextBox>(TEXT("RoomCodeInput"))->GetText().IsEmpty()
					&& FDominoFriendRoomVisualTestAccessor::Selection(*Menu)->GetVisibility() == ESlateVisibility::Collapsed);
                Test->TestEqual(TEXT("Visual host form never creates a server or performs travel"), Transport->CreateRequests, 0);
                Test->TestEqual(TEXT("Each viewport performs one mocked wrong-password request"), Transport->JoinRequests, Orientation + 1);
                if (Orientation == 0)
                {
                    Orientation = 1;
                    Resize(FIntPoint(1280, 720));
                    Step = 1;
                    return false;
                }
                Test->AddInfo(TEXT("Six actual rendered desktop cafe screenshots cover portrait and landscape friend-room forms. Password RPCs are mocked; keyboard geometry is simulated. No host travel, live backend request or persistent authentication/preference write is performed."));
                return Finish();
            }
            ++Step;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineFriendRoomVisualTest, "Dominonline.FriendRooms.Visual.Menu",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominonlineFriendRoomVisualTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(DominonlineFriendRoomVisual::FRenderedCommand(this));
    return true;
}
#endif
