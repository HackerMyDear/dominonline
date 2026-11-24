#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
#include "DominonlineAccountSubsystem.h"
#include "DominonlineSocialSubsystem.h"
#include "DominonlineSocialWidget.h"
#include "DominoPlayerController.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoQuickReactionWidget.h"
#include "DominoShufflePresentation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/EditableTextBox.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"

namespace DominoSocialVisual
{
    /** Real CafeGameplay_V2 rendering with local presentation-only social data.
     * The explicit fixture launch prevents restoring the owner's account. */
    class FPreview final : public IAutomationLatentCommand
    {
        FAutomationTestBase* Test;
        TWeakObjectPtr<ADominoPlayerController> Controller;
        TWeakObjectPtr<UDominoPrototypeHUDWidget> Hud;
        TWeakObjectPtr<UDominoQuickReactionWidget> Reactions;
        TWeakObjectPtr<UDominonlineSocialSubsystem> Social;
        TStrongObjectPtr<UDominonlineSocialWidget> Friends;
        TArray<FDominonlineSocialFriend> OriginalFriends;
        FDelegateHandle ScreenshotHandle;
        const double Deadline = FPlatformTime::Seconds() + 115.;
        double Next = 0.;
        FIntPoint OriginalViewport = FIntPoint::ZeroValue;
        FIntPoint ExpectedViewport = FIntPoint::ZeroValue;
        int32 Step = 0;
        int32 Orientation = 0;
        int32 ScreensSaved = 0;
        int32 BubbleSeat = INDEX_NONE;
        bool bSeededFriends = false;
        bool bWaitingScreenshot = false;
        bool bScreenshotSaved = false;
        bool bFinished = false;
        FString CapturePath;
        const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Social/Screens"));

        UWidget* ReactionWidget(const TCHAR* Name) const
        {
            return Reactions.IsValid() ? Reactions->GetWidgetFromName(Name) : nullptr;
        }

        void CollapsePanels()
        {
            if (auto* Panel = ReactionWidget(TEXT("SocialReactionPanel"))) Panel->SetVisibility(ESlateVisibility::Collapsed);
            if (auto* Panel = ReactionWidget(TEXT("SocialGiftPanel"))) Panel->SetVisibility(ESlateVisibility::Collapsed);
        }

        void CloseFriends()
        {
            if (Friends.IsValid()) { Friends->RemoveFromParent(); Friends.Reset(); }
            if (bSeededFriends && Social.IsValid())
                const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends()) = OriginalFriends;
            bSeededFriends = false;
            OriginalFriends.Reset();
        }

        bool Finish()
        {
            if (bFinished) return true;
            bFinished = true;
            CloseFriends();
            CollapsePanels();
            if (ScreenshotHandle.IsValid())
            {
                UGameViewportClient::OnScreenshotCaptured().Remove(ScreenshotHandle);
                ScreenshotHandle.Reset();
            }
            if (Controller.IsValid() && OriginalViewport.X > 0 && OriginalViewport.Y > 0)
            {
                Controller->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"), OriginalViewport.X, OriginalViewport.Y), false);
                Controller->ApplyPresentationViewport(OriginalViewport);
            }
            return true;
        }

        bool IsPlaying() const
        {
            if (!Controller.IsValid() || Controller->IsShowingMainMenu()) return false;
            const auto* State = Controller->GetPresentationState();
            const auto* Player = Controller->GetPresentationPlayer();
            const auto* Shuffle = Controller->GetShufflePresentation();
            return State && Player && Player->HasValidSeat() && State->bHandActive && !State->bMatchComplete &&
                (!Shuffle || !Shuffle->IsPresenting()) &&
                (State->GameplayPhase == EDominoGameplayPhase::WaitingForOpeningMove || State->GameplayPhase == EDominoGameplayPhase::TurnInProgress);
        }

        void Resize(FIntPoint Size)
        {
            ExpectedViewport = Size;
            Controller->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"), Size.X, Size.Y), false);
            Controller->ApplyPresentationViewport(Size);
            Next = FPlatformTime::Seconds() + 1.5;
        }

        bool ViewportMatches() const
        {
            int32 Width = 0, Height = 0;
            Controller->GetViewportSize(Width, Height);
            return Width == ExpectedViewport.X && Height == ExpectedViewport.Y;
        }

        bool CheckBounds(UWidget* Widget, UWidget* Container, const TCHAR* Label)
        {
            if (!Test->TestNotNull(Label, Widget) || !Test->TestNotNull(TEXT("Rendered container exists"), Container)) return false;
            const auto Rect = Widget->GetCachedGeometry().GetLayoutBoundingRect();
            const auto Clip = Container->GetCachedGeometry().GetLayoutBoundingRect();
            return Test->TestTrue(*FString::Printf(TEXT("%s is laid out fully within the viewport"), Label),
                Rect.Right > Rect.Left && Rect.Bottom > Rect.Top && Rect.Left >= Clip.Left - 2.f &&
                Rect.Right <= Clip.Right + 2.f && Rect.Top >= Clip.Top - 2.f && Rect.Bottom <= Clip.Bottom + 2.f);
        }

        void CheckText(UWidget* Panel, const TCHAR* Label)
        {
            if (!Panel) return;
            int32 TextCount = 0;
            UWidgetTree::ForWidgetAndChildren(Panel, [&](UWidget* Widget)
            {
                auto* Text = Cast<UTextBlock>(Widget);
                if (!Text || Text->GetText().IsEmpty()) return;
                ++TextCount;
                Test->TestTrue(*FString::Printf(TEXT("%s captions wrap or use a bounded secondary line"), Label),
                    Text->GetAutoWrapText() || Text->GetTextOverflowPolicy() == ETextOverflowPolicy::Ellipsis);
                if (auto* Parent = Text->GetParent())
                {
                    const auto R = Text->GetCachedGeometry().GetLayoutBoundingRect();
                    const auto P = Parent->GetCachedGeometry().GetLayoutBoundingRect();
                    if (R.Right > R.Left && R.Bottom > R.Top)
                        Test->TestTrue(*FString::Printf(TEXT("%s caption fits its rendered parent"), Label),
                            R.Left >= P.Left - 2.f && R.Right <= P.Right + 2.f && R.Top >= P.Top - 2.f && R.Bottom <= P.Bottom + 2.f);
                }
            });
            Test->TestTrue(*FString::Printf(TEXT("%s contains authored captions"), Label), TextCount > 0);
        }

        void CheckReactionGeometry()
        {
            auto* Entry = ReactionWidget(TEXT("SocialReactionEntry"));
            auto* Hand = Hud->GetWidgetFromName(TEXT("CafeHand"));
            if (CheckBounds(Entry, Hud.Get(), TEXT("Reaction entry")) && Test->TestNotNull(TEXT("Rendered hand exists"), Hand))
            {
                const auto EntryRect = Entry->GetCachedGeometry().GetLayoutBoundingRect();
                const auto HandRect = Hand->GetCachedGeometry().GetLayoutBoundingRect();
                Test->TestTrue(TEXT("Reaction entry stays above the hand tiles"), EntryRect.Bottom <= HandRect.Top + 2.f);
                Test->TestTrue(TEXT("Reaction entry retains a touch-sized rendered target"), EntryRect.Right - EntryRect.Left >= 44.f && EntryRect.Bottom - EntryRect.Top >= 44.f);
            }
            Test->TestEqual(TEXT("Reaction overlay does not capture input across its full area"),
                Reactions->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
            Test->TestEqual(TEXT("Reaction root leaves unrelated HUD touches available"),
                Reactions->GetRootWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
        }

        UWidget* VisibleBubble() const
        {
            const auto* Bubble = Social.IsValid() ? Social->GetBubble(BubbleSeat) : nullptr;
            auto* Root = Reactions.IsValid() ? Cast<UCanvasPanel>(Reactions->GetRootWidget()) : nullptr;
            if (!Bubble || !Root) return nullptr;
            for (auto* Child : Root->GetAllChildren())
                if (auto* Button = Cast<UButton>(Child); Button && Button->GetVisibility() == ESlateVisibility::Visible)
                    if (auto* Text = Cast<UTextBlock>(Button->GetContent()); Text && Text->GetText().ToString() == Bubble->Caption) return Button;
            return nullptr;
        }

        void ReceivedScreenshot(int32 Width, int32 Height, const TArray<FColor>& Pixels)
        {
            if (!bWaitingScreenshot) return;
            Test->TestEqual(TEXT("Screenshot is the requested rendered width"), Width, ExpectedViewport.X);
            Test->TestEqual(TEXT("Screenshot is the requested rendered height"), Height, ExpectedViewport.Y);
            Test->TestEqual(TEXT("Screenshot contains the complete viewport"), Pixels.Num(), Width * Height);
            TArray64<uint8> Png;
            FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
            if (Test->TestTrue(*FString::Printf(TEXT("Rendered PNG saved: %s"), *CapturePath), !Png.IsEmpty() && FFileHelper::SaveArrayToFile(Png, *CapturePath))) ++ScreensSaved;
            bScreenshotSaved = true;
        }

        void Capture(const TCHAR* Kind)
        {
            Test->TestTrue(TEXT("Actual game viewport has the requested orientation and size"), ViewportMatches());
            CapturePath = Output / FString::Printf(TEXT("%s_%s.png"), Kind, Orientation == 0 ? TEXT("Portrait") : TEXT("Landscape"));
            bWaitingScreenshot = true;
            bScreenshotSaved = false;
            FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
        }

        bool OpenFriends()
        {
            OriginalFriends = Social->GetFriends();
            auto& Snapshot = const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
            Snapshot.Reset();
            Snapshot.Add({TEXT("11111111-1111-4111-8111-111111111111"), TEXT("22222222-2222-4222-8222-222222222222"), TEXT("Sənan"), TEXT("accepted"), TEXT("outgoing"), 7, true});
            Snapshot.Add({TEXT("33333333-3333-4333-8333-333333333333"), TEXT("44444444-4444-4444-8444-444444444444"), TEXT("Leyla · Dost masası"), TEXT("accepted"), TEXT("incoming"), 4, false});
            bSeededFriends = true;
            Friends.Reset(CreateWidget<UDominonlineSocialWidget>(Controller.Get(), UDominonlineSocialWidget::StaticClass()));
            if (!Test->TestNotNull(TEXT("Presentation-only friends sheet created"), Friends.Get())) return false;
            Friends->Configure(Social.Get());
            Friends->AddToViewport(180);
            return true;
        }

    public:
        explicit FPreview(FAutomationTestBase* InTest) : Test(InTest) {}
        ~FPreview() { Finish(); }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now >= Deadline) { Test->AddError(TEXT("Social rendered preview timed out within its 115-second bound.")); return Finish(); }
            if (bWaitingScreenshot)
            {
                if (!bScreenshotSaved) return false;
                bWaitingScreenshot = false;
            }
            if (Now < Next) return false;
            if (Step == 0)
            {
                if (!GEngine) return false;
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.World() && Context.WorldType == EWorldType::Game)
                        if (auto* PC = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController()); PC && PC->IsLocalController()) Controller = PC;
                if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
                if (!Test->TestEqual(TEXT("Social preview uses the real cafe map"), Controller->GetWorld()->GetOutermost()->GetName(), FString(TEXT("/Game/Maps/CafeGameplay_V2"))) ||
                    !Test->TestEqual(TEXT("Social preview is an isolated standalone game"), Controller->GetNetMode(), NM_Standalone)) return Finish();
                auto* Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
                if (!Test->TestNotNull(TEXT("Fixture account subsystem exists"), Account) ||
                    !Test->TestFalse(TEXT("Fixture never installs or restores authenticated credentials"), Account->IsReady() || Account->HasSession())) return Finish();
                Social = Controller->GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>();
                if (!Test->TestNotNull(TEXT("Local social subsystem exists"), Social.Get()) ||
                    !Test->TestFalse(TEXT("Visible-reaction fixture requires no hidden-reaction preference change"), Social->AreReactionsHidden())) return Finish();
                Controller->GetViewportSize(OriginalViewport.X, OriginalViewport.Y);
                IFileManager::Get().MakeDirectory(*Output, true);
                ScreenshotHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FPreview::ReceivedScreenshot);
                Controller->StartVsComputerFromMainMenu();
                ++Step;
                return false;
            }
            if (!Controller.IsValid() || !Social.IsValid()) { Test->AddError(TEXT("Social preview world disappeared.")); return Finish(); }
            if (Step == 1)
            {
                if (!IsPlaying()) return false;
                Hud = Controller->GetPrototypeHUDWidget();
                if (!Hud.IsValid()) return false;
                Reactions = Cast<UDominoQuickReactionWidget>(Hud->GetWidgetFromName(TEXT("QuickReactions")));
                if (!Test->TestNotNull(TEXT("Real cafe reaction widget exists"), Reactions.Get())) return Finish();
                Resize(FIntPoint(540, 960));
                ++Step;
                return false;
            }
            if (!Hud.IsValid() || !Reactions.IsValid()) { Test->AddError(TEXT("Rendered social HUD disappeared.")); return Finish(); }
            if (Step == 2)
            {
                if (!ViewportMatches() || !IsPlaying()) return false;
                CollapsePanels();
                Reactions->Act(0, 0); // Open only; no reaction send or preference action.
                Next = Now + .4;
            }
            else if (Step == 3)
            {
                CheckReactionGeometry();
                auto* Panel = ReactionWidget(TEXT("SocialReactionPanel"));
                if (!CheckBounds(Panel, Hud.Get(), TEXT("Reaction choices panel"))) return Finish();
                Test->TestEqual(TEXT("Reaction chooser is visibly open"), Panel->GetVisibility(), ESlateVisibility::Visible);
                CheckText(Panel, TEXT("Reaction choices"));
                Capture(TEXT("ReactionPanel"));
            }
            else if (Step == 4)
            {
                CollapsePanels();
                const auto* Player = Controller->GetPresentationPlayer();
                BubbleSeat = Player ? (Player->SeatIndex + 2) % 4 : 2;
                Social->ReceiveReaction(BubbleSeat, 0); // Presentation only, no network send.
                Next = Now + .15;
            }
            else if (Step == 5)
            {
                CheckReactionGeometry();
                if (!Test->TestNotNull(TEXT("Received reaction remains within its 2.5-second lifetime"), Social->GetBubble(BubbleSeat)) ||
                    !CheckBounds(VisibleBubble(), Hud.Get(), TEXT("Opposite-seat reaction bubble"))) return Finish();
                CheckText(VisibleBubble(), TEXT("Reaction bubble"));
                Capture(TEXT("Bubble"));
            }
            else if (Step == 6)
            {
                if (!OpenFriends()) return Finish();
                Next = Now + .6;
            }
            else if (Step == 7)
            {
                auto* Scroll = Cast<UScrollBox>(Friends->GetWidgetFromName(TEXT("SocialScroll")));
                auto* Rows = Cast<UVerticalBox>(Friends->GetWidgetFromName(TEXT("SocialRows")));
                if (!CheckBounds(Scroll, Friends.Get(), TEXT("Friends sheet page viewport")) ||
                    !CheckBounds(Friends->GetWidgetFromName(TEXT("SocialBack")), Friends.Get(), TEXT("Fixed friends Back action")) ||
                    !CheckBounds(Friends->GetWidgetFromName(TEXT("SocialDisplayName")), Friends.Get(), TEXT("Exact-display-name field"))) return Finish();
                Test->TestTrue(TEXT("Both fixture friends render without an account request"), Rows && Rows->GetChildrenCount() == 2);
                Test->TestTrue(TEXT("Friends page fits without scrolling"), Scroll && Scroll->GetScrollOffsetOfEnd() < 1.f);
                auto* Add = Cast<UButton>(Friends->GetWidgetFromName(TEXT("SocialAdd")));
                Test->TestTrue(TEXT("Empty friend name cannot submit a request"), Add && !Add->GetIsEnabled());
                CheckText(Friends->GetRootWidget(), TEXT("Friends sheet"));
                Capture(TEXT("Friends"));
            }
            else if (Step == 8)
            {
                CloseFriends();
                CollapsePanels();
                auto* Gifts = ReactionWidget(TEXT("SocialGiftPanel"));
                if (!Test->TestNotNull(TEXT("Gift preview panel exists"), Gifts)) return Finish();
                Gifts->SetVisibility(ESlateVisibility::Visible); // Rendering only; purchase/account guards remain active.
                Next = Now + .4;
            }
            else if (Step == 9)
            {
                CheckReactionGeometry();
                auto* Gifts = ReactionWidget(TEXT("SocialGiftPanel"));
                if (!CheckBounds(Gifts, Hud.Get(), TEXT("Offline gift menu preview"))) return Finish();
                Test->TestEqual(TEXT("Gift menu preview is visibly open"), Gifts->GetVisibility(), ESlateVisibility::Visible);
                auto* Border = Cast<UBorder>(Gifts);
                auto* Choices = Border ? Cast<UVerticalBox>(Border->GetContent()) : nullptr;
                if (!Test->TestNotNull(TEXT("Gift menu contains its real choices"), Choices)) return Finish();
                for (int32 I = 0; I < 3; ++I)
                {
                    auto* Choice = Choices->GetChildrenCount() > I ? Cast<UButton>(Choices->GetChildAt(I)) : nullptr;
                    Test->TestTrue(TEXT("Offline gift purchase remains disabled"), Choice && !Choice->GetIsEnabled());
                }
                CheckText(Gifts, TEXT("Gift menu"));
                Capture(TEXT("GiftMenu"));
            }
            else if (Step == 10)
            {
                CollapsePanels();
                if (Orientation == 0)
                {
                    Orientation = 1;
                    Resize(FIntPoint(1280, 720));
                    Step = 2;
                    return false;
                }
                Test->TestEqual(TEXT("All four social UI states were saved in both orientations"), ScreensSaved, 8);
                Test->AddInfo(TEXT("Eight actual rendered CafeGameplay_V2 screenshots under Saved/Social/Screens. Friend rows and received reaction are local presentation fixtures; the offline gift menu has disabled purchase controls. No authenticated account, HTTP request, reaction send, gift purchase, preference toggle or phone-touch validation is claimed."));
                return Finish();
            }
            ++Step;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialVisualPreview, "Dominonline.Social.Visual.Preview",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FDominoSocialVisualPreview::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("DominoNetworkFixture")) ||
        !FParse::Param(FCommandLine::Get(), TEXT("game")) || IsRunningDedicatedServer())
    {
        AddError(TEXT("Launch an Editor game with -game -DominoNetworkFixture and a real RHI; this disables real account restore."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(DominoSocialVisual::FPreview(this));
    return true;
}
#endif
