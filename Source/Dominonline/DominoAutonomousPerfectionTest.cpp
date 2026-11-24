#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DominoCafeEnvironmentV2.h"
#include "DominoGuestFeature.h"
#include "DominoHandEndWidget.h"
#include "DominoMainMenuWidget.h"
#include "DominoOnlineEndpoint.h"
#include "DominoPremiumTablePresentation.h"
#include "DominoPresentationStyle.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoStitchBackdrop.h"
#include "DominoText.h"
#include "DominoTransportSubsystem.h"
#include "DominoViewRig.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineInventoryWidget.h"
#include "DominonlineQASafety.h"
#include "DominonlineTournamentOperationsSubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Camera/CameraComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Dom/JsonObject.h"
#include "Engine/FontFace.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "HttpModule.h"
#include "IWebSocket.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"

struct FDominoAutonomousPerfectionAccessor
{
	// Transport accessors
	static void BindTransport(UDominoTransportSubsystem& Transport, UDominonlineAccountSubsystem* Account)
	{
		Transport.BindAccount(Account);
	}
	static double Backoff(int32 Attempt)
	{
		return UDominoTransportSubsystem::OnlineBackoffSeconds(Attempt);
	}
	static void PrimeAutoRecoverSession(UDominoTransportSubsystem& Transport, bool bEstablished)
	{
		Transport.Mode = EDominoTransportMode::CloudflareWebSocket;
		Transport.bOnlineFlow = true;
		Transport.bOnlineSessionAutoRecover = true;
		Transport.bOnlineRoomCreate = true;
		Transport.ConnectionOwner = Transport.Account ? Transport.Account->GetProfile().UserId : FString();
		Transport.BaseUrl = DominoOnlineEndpoint::CompiledStagingBaseUrl;
		Transport.AccessToken = TEXT("fixture.token.value");
		Transport.bHasConnected = bEstablished;
		Transport.bRetryRoomAdmission = !bEstablished;
		Transport.OnlineRecoveryAttempts = 0;
		Transport.RecoveryStarted = 0.;
		Transport.NextRecoveryAttempt = 0.;
	}
	static void ExpireInitialSessionRequest(UDominoTransportSubsystem& Transport)
	{
		PrimeAutoRecoverSession(Transport, false);
		Transport.TicketRequest = FHttpModule::Get().CreateRequest(); // Never ProcessRequest.
		Transport.SetState(EDominoTransportState::Connecting);
		Transport.OnlineConnectionDeadline = FPlatformTime::Seconds() - 1.;
		Transport.OnlineConnectionTimeoutCode = TEXT("room_request_timeout");
	}
	static void InstallSocket(UDominoTransportSubsystem& Transport, const TSharedPtr<IWebSocket>& InSocket)
	{
		Transport.WebSocket = InSocket;
		Transport.OnlineConnectionDeadline = FPlatformTime::Seconds() + 12.;
		Transport.OnlineConnectionTimeoutCode = TEXT("socket_handshake_timeout");
		Transport.SetState(EDominoTransportState::Connecting);
	}
	static bool HasSocket(const UDominoTransportSubsystem& Transport)
	{
		return Transport.WebSocket.IsValid();
	}
	static double Deadline(const UDominoTransportSubsystem& Transport)
	{
		return Transport.OnlineConnectionDeadline;
	}
	static double NextRecovery(const UDominoTransportSubsystem& Transport)
	{
		return Transport.NextRecoveryAttempt;
	}
	static double RetryNotBefore(const UDominoTransportSubsystem& Transport)
	{
		return Transport.OnlineRetryNotBefore;
	}
	static bool IsOnlineFlow(const UDominoTransportSubsystem& Transport)
	{
		return Transport.bOnlineFlow;
	}
	static void TriggerSocketError(UDominoTransportSubsystem& Transport, const FString& Error)
	{
		Transport.HandleWebSocketConnectionError(Error);
	}
	static void TriggerSocketClosed(UDominoTransportSubsystem& Transport, int32 Code, const FString& Reason, bool bClean)
	{
		Transport.HandleWebSocketClosed(Code, Reason, bClean);
	}

	// Friend room subsystem accessor
	static void BindFriendRooms(UDominonlineFriendRoomSubsystem& Rooms, UDominonlineAccountSubsystem* Account)
	{
		Rooms.Account = Account;
	}

	// Main menu accessors
	static void BuildMenu(UDominoMainMenuWidget& Menu, UDominonlineAccountSubsystem* Account)
	{
		Menu.Initialize();
		Menu.AccountSubsystem = Account;
		Menu.BuildCafeWidgetTree();
		Menu.MainMenuSurface = Menu.WidgetTree->RootWidget;
		Menu.HandleAccountState(Account->GetAuthState());
	}
	static void TriggerMenuFriends(UDominoMainMenuWidget& Menu) { Menu.HandleFriendsClicked(); }
	static void TriggerMenuOnlineCreate(UDominoMainMenuWidget& Menu)
	{
		Menu.HandleOnlineCreate();
	}
	static void TriggerMenuOnlineJoin(UDominoMainMenuWidget& Menu)
	{
		Menu.HandleOnlineJoin();
	}
	static FString MenuPanelTitle(const UDominoMainMenuWidget& Menu)
	{
		return Menu.PanelTitleText ? Menu.PanelTitleText->GetText().ToString() : FString();
	}
	static FString MenuPanelBody(const UDominoMainMenuWidget& Menu)
	{
		return Menu.PanelBodyText ? Menu.PanelBodyText->GetText().ToString() : FString();
	}
	static void LayoutMenu(UDominoMainMenuWidget& Menu, FIntPoint Viewport)
	{
		Menu.UpdateResponsiveLayout(Viewport);
	}

	// Account widget accessors
	static void BuildAccount(UDominonlineAccountWidget& Widget, UDominonlineAccountSubsystem* Account)
	{
		Widget.Initialize();
		Widget.Account = Account;
		Widget.Build();
		Widget.Refresh();
	}
	static void LayoutAccount(UDominonlineAccountWidget& Widget, FVector2D Viewport)
	{
		Widget.UpdateResponsiveLayout(Viewport);
	}
	static FVector2D ProfileSettingsSize(const UDominonlineAccountWidget& Widget)
	{
		if (!Widget.ProfileSettingsFrame) return FVector2D::ZeroVector;
		if (const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Widget.ProfileSettingsFrame->Slot))
		{
			return CanvasSlot->GetSize();
		}
		return FVector2D(Widget.ProfileSettingsFrame->GetWidthOverride(), Widget.ProfileSettingsFrame->GetHeightOverride());
	}

	// Inventory widget accessors
	static void BuildInventory(UDominonlineInventoryWidget& Widget, UDominonlineAccountSubsystem* Account, UDominonlineInventorySubsystem* Inventory)
	{
		Widget.Initialize();
		Widget.AccountSession = Account;
		Widget.Inventory = Inventory;
		Widget.Build();
		Widget.Refresh();
	}
	static void LayoutInventory(UDominonlineInventoryWidget& Widget, FIntPoint Viewport)
	{
		Widget.UpdateResponsiveLayout(Viewport);
	}
	static int32 InventoryCategoryRowCount(const UDominonlineInventoryWidget& Widget)
	{
		return Widget.CategoryFilters ? Widget.CategoryFilters->GetChildrenCount() : 0;
	}
	static int32 InventoryFirstTextFontSize(const UDominonlineInventoryWidget& Widget)
	{
		if (!Widget.WidgetTree) return 0;
		TArray<UWidget*> All;
		Widget.WidgetTree->GetAllWidgets(All);
		for (UWidget* Child : All)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(Child))
			{
				return FMath::RoundToInt(Text->GetFont().Size);
			}
		}
		return 0;
	}

	// Tournament widget accessors
	static void BuildTournaments(
		UDominonlineTournamentWidget& Widget,
		UDominonlineAccountSubsystem* Account,
		UDominonlineTournamentSubsystem* Tournaments,
		UDominonlineTournamentOperationsSubsystem* Operations)
	{
		Widget.Initialize();
		Widget.AccountSession = Account;
		Widget.Tournaments = Tournaments;
		Widget.Operations = Operations;
		Widget.Build();
		Widget.Refresh();
	}
	static void LayoutTournaments(UDominonlineTournamentWidget& Widget, FIntPoint Viewport)
	{
		Widget.UpdateResponsiveLayout(Viewport);
	}
	static int32 TournamentHeadingFontSize(const UDominonlineTournamentWidget& Widget)
	{
		return Widget.Heading ? FMath::RoundToInt(Widget.Heading->GetFont().Size) : 0;
	}

	// HUD & HandEnd accessors
	static void BuildCafeHUD(UDominoPrototypeHUDWidget& HUD)
	{
		HUD.Initialize();
		HUD.BuildCafeWidgetTree();
	}
	static void LayoutCafeHUD(UDominoPrototypeHUDWidget& HUD, FIntPoint Viewport)
	{
		HUD.UpdateResponsiveLayout(Viewport);
	}
	static void LayoutHandEnd(UDominoHandEndWidget& HandEnd, FIntPoint Viewport)
	{
		HandEnd.UpdateResponsiveLayout(Viewport);
	}
	static USizeBox* HandEndContinueBox(const UDominoHandEndWidget& HandEnd)
	{
		return HandEnd.ContinueButton ? Cast<USizeBox>(HandEnd.ContinueButton->GetParent()) : nullptr;
	}
};

namespace DominoAutonomousPerfectionFixtures
{
	class FMemorySessionStore final : public IDominonlineSessionStore
	{
	public:
		bool Load(FString& Out) override { Out.Empty(); return false; }
		bool Save(const FString&) override { return true; }
		bool Clear() override { return true; }
	};

	class FCountingAccountHttp final : public IDominonlineAccountTransport
	{
	public:
		int32 Requests = 0;
		TArray<FDominonlineHttpCompletion> Pending;
		TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(
			EDominonlineAccountRequest,
			const FString&,
			const FString&,
			const FString&,
			FDominonlineHttpCompletion Completion) override
		{
			++Requests;
			Pending.Add(MoveTemp(Completion));
			return nullptr;
		}
		void Reply(const FString& Json)
		{
			auto Next = MoveTemp(Pending[0]);
			Pending.RemoveAt(0);
			Next({ true, 200, Json });
		}
	};

	class FMockWebSocket final : public IWebSocket
	{
	public:
		int32 CloseCount = 0;
		int32 LastCloseCode = 0;
		void Connect() override {}
		void Close(int32 Code, const FString&) override
		{
			++CloseCount;
			LastCloseCode = Code;
		}
		bool IsConnected() override { return false; }
		void Send(const FString&) override {}
		void Send(const void*, SIZE_T, bool) override {}
		void SetTextMessageMemoryLimit(uint64) override {}
		FWebSocketConnectedEvent& OnConnected() override { return Connected; }
		FWebSocketConnectionErrorEvent& OnConnectionError() override { return Error; }
		FWebSocketClosedEvent& OnClosed() override { return Closed; }
		FWebSocketMessageEvent& OnMessage() override { return Message; }
		FWebSocketBinaryMessageEvent& OnBinaryMessage() override { return Binary; }
		FWebSocketRawMessageEvent& OnRawMessage() override { return Raw; }
		FWebSocketMessageSentEvent& OnMessageSent() override { return Sent; }
	private:
		FWebSocketConnectedEvent Connected;
		FWebSocketConnectionErrorEvent Error;
		FWebSocketClosedEvent Closed;
		FWebSocketMessageEvent Message;
		FWebSocketBinaryMessageEvent Binary;
		FWebSocketRawMessageEvent Raw;
		FWebSocketMessageSentEvent Sent;
	};

	static void AuthenticateFixture(UDominonlineAccountSubsystem& Account, FCountingAccountHttp& Http)
	{
		Account.Login(TEXT("perfection@example.invalid"), TEXT("fixture-password"));
		Http.Reply(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"11111111-1111-4111-8111-111111111111\"}}"));
		Http.Reply(TEXT("[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"username\":\"perfection_qa\",\"display_name\":\"PerfectionQA\",\"level\":5,\"xp\":420,\"coins\":250}]"));
		Http.Reply(TEXT("\"player\""));
		Http.Reply(TEXT("[{\"level\":5,\"total_xp\":420,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":600}]"));
	}

	static bool ContainsBackdrop(const UUserWidget& Widget)
	{
		if (!Widget.WidgetTree) return false;
		TArray<UWidget*> All;
		Widget.WidgetTree->GetAllWidgets(All);
		for (const UWidget* Child : All)
		{
			if (Child && Child->IsA<UDominoStitchBackdrop>()) return true;
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoAutonomousPerfectionPhase1TransportTest,
	"Dominonline.AutonomousPerfection.Phase1.TransportAndNetworkConfig",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAutonomousPerfectionPhase1TransportTest::RunTest(const FString&)
{
	using namespace DominoAutonomousPerfectionFixtures;

	FString ManifestUpl;
	const FString UplPath = FPaths::ProjectDir() / TEXT("Source/Dominonline/DominonlineNetwork_Android.xml");
	TestTrue(TEXT("Android UPL manifest file exists"), FFileHelper::LoadFileToString(ManifestUpl, *UplPath));
	TestTrue(TEXT("Android UPL declares INTERNET permission"), ManifestUpl.Contains(TEXT("android.permission.INTERNET")));
	TestTrue(TEXT("Android UPL declares ACCESS_NETWORK_STATE permission"), ManifestUpl.Contains(TEXT("android.permission.ACCESS_NETWORK_STATE")));
	TestTrue(TEXT("Android UPL binds dominonline_network_security_config"), ManifestUpl.Contains(TEXT("@xml/dominonline_network_security_config")));

	FString NetSecXml;
	const FString NetSecPath = FPaths::ProjectDir() / TEXT("Source/Dominonline/Android/res/xml/dominonline_network_security_config.xml");
	TestTrue(TEXT("Android network security config XML exists"), FFileHelper::LoadFileToString(NetSecXml, *NetSecPath));
	TestFalse(TEXT("Android network security config forbids cleartext traffic"), NetSecXml.Contains(TEXT("cleartextTrafficPermitted=\"true\"")));
	TestTrue(TEXT("Android network security config permits Cloudflare Workers subdomains"), NetSecXml.Contains(TEXT("<domain includeSubdomains=\"true\">workers.dev</domain>")));
	TestTrue(TEXT("Android network security config permits Supabase subdomains"), NetSecXml.Contains(TEXT("<domain includeSubdomains=\"true\">supabase.co</domain>")));
	TestTrue(TEXT("Android network security config pins exact production Worker domain"), NetSecXml.Contains(TEXT("dominonline-secure-pilot.poslandika.workers.dev")));
	TestTrue(TEXT("Android network security config pins exact production Supabase domain"), NetSecXml.Contains(TEXT("cgrwidizrbruqaturueb.supabase.co")));

	TestTrue(TEXT("Exponential backoff schedule step 1 = 1s"), FMath::IsNearlyEqual(FDominoAutonomousPerfectionAccessor::Backoff(1), 1.0, 0.01));
	TestTrue(TEXT("Exponential backoff schedule step 2 = 2s"), FMath::IsNearlyEqual(FDominoAutonomousPerfectionAccessor::Backoff(2), 2.0, 0.01));
	TestTrue(TEXT("Exponential backoff schedule step 3 = 4s"), FMath::IsNearlyEqual(FDominoAutonomousPerfectionAccessor::Backoff(3), 4.0, 0.01));
	TestTrue(TEXT("Exponential backoff schedule step 4 = 8s"), FMath::IsNearlyEqual(FDominoAutonomousPerfectionAccessor::Backoff(4), 8.0, 0.01));
	TestTrue(TEXT("Exponential backoff schedule step 5 = 15s"), FMath::IsNearlyEqual(FDominoAutonomousPerfectionAccessor::Backoff(5), 15.0, 0.01));
	TestTrue(TEXT("Exponential backoff schedule caps at 15s"), FMath::IsNearlyEqual(FDominoAutonomousPerfectionAccessor::Backoff(6), 15.0, 0.01));

	TStrongObjectPtr<UGameInstance> GI(NewObject<UGameInstance>());
	TStrongObjectPtr<UDominonlineAccountSubsystem> Account(NewObject<UDominonlineAccountSubsystem>(GI.Get()));
	TStrongObjectPtr<UDominoTransportSubsystem> Transport(NewObject<UDominoTransportSubsystem>(GI.Get()));
	auto Http = MakeShared<FCountingAccountHttp>();
	Account->InstallTestServices(Http, MakeShared<FMemorySessionStore>());
	FDominoAutonomousPerfectionAccessor::BindTransport(*Transport, Account.Get());
	AuthenticateFixture(*Account, *Http);
	TestTrue(TEXT("Authenticated account ready for transport recovery test"), Account->IsReady());

	// 1. Initial BeginOnlineRoom session request timeout enters autonomous MatchRecoveryPending with 1s backoff
	FDominoAutonomousPerfectionAccessor::ExpireInitialSessionRequest(*Transport);
	const double BeforeRecovery = FPlatformTime::Seconds();
	Transport->TickOnlineRecovery();
	TestEqual(TEXT("Session auto-recovery enters MatchRecoveryPending on initial admission timeout"),
		Transport->GetTransportState(), EDominoTransportState::MatchRecoveryPending);
	TestEqual(TEXT("Scheduled recovery has not yet consumed a dispatch attempt"), Transport->GetOnlineRecoveryAttempts(), 0);
	TestTrue(TEXT("Next recovery scheduled ~1s ahead"),
		FDominoAutonomousPerfectionAccessor::NextRecovery(*Transport) >= BeforeRecovery + 0.9);

	// 2. Dead-socket error cleanup detaches WebSocket and schedules recovery
	FDominoAutonomousPerfectionAccessor::PrimeAutoRecoverSession(*Transport, true);
	auto ErrorSocket = MakeShared<FMockWebSocket>();
	FDominoAutonomousPerfectionAccessor::InstallSocket(*Transport, ErrorSocket);
	FDominoAutonomousPerfectionAccessor::TriggerSocketError(*Transport, TEXT("tls_handshake_dropped"));
	TestEqual(TEXT("Failed WebSocket explicitly closed once"), ErrorSocket->CloseCount, 1);
	TestFalse(TEXT("Failed WebSocket pointer detached so TickOnlineRecovery is never blocked"),
		FDominoAutonomousPerfectionAccessor::HasSocket(*Transport));
	TestTrue(TEXT("Connection deadline cleared on socket error"),
		FMath::IsNearlyZero(FDominoAutonomousPerfectionAccessor::Deadline(*Transport)));
	TestEqual(TEXT("Socket error enters MatchRecoveryPending"),
		Transport->GetTransportState(), EDominoTransportState::MatchRecoveryPending);

	// 3. Close 4008 (rate_limited) preserves bOnlineFlow, detaches socket, and sets >=5s cooldown
	FDominoAutonomousPerfectionAccessor::PrimeAutoRecoverSession(*Transport, false);
	auto RateSocket = MakeShared<FMockWebSocket>();
	FDominoAutonomousPerfectionAccessor::InstallSocket(*Transport, RateSocket);
	const double BeforeRateClose = FPlatformTime::Seconds();
	FDominoAutonomousPerfectionAccessor::TriggerSocketClosed(*Transport, 4008, TEXT("rate_limited"), false);
	TestEqual(TEXT("Rate-limited WebSocket explicitly closed once"), RateSocket->CloseCount, 1);
	TestFalse(TEXT("Rate-limited WebSocket detached"), FDominoAutonomousPerfectionAccessor::HasSocket(*Transport));
	TestTrue(TEXT("Close 4008 preserves bOnlineFlow for retry/auto-recovery"), FDominoAutonomousPerfectionAccessor::IsOnlineFlow(*Transport));
	TestTrue(TEXT("Close 4008 enforces >=5s cooldown"),
		FDominoAutonomousPerfectionAccessor::RetryNotBefore(*Transport) >= BeforeRateClose + 4.9);
	TestEqual(TEXT("Close 4008 enters MatchRecoveryPending when session auto-recover is active"),
		Transport->GetTransportState(), EDominoTransportState::MatchRecoveryPending);

	Transport->DisconnectTransport();
	Account->Logout();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoAutonomousPerfectionPhase1GuestSafetyTest,
	"Dominonline.AutonomousPerfection.Phase1.GuestModeSafety",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAutonomousPerfectionPhase1GuestSafetyTest::RunTest(const FString&)
{
	using namespace DominoAutonomousPerfectionFixtures;
	const FString SavedLanguage = DominoText::GetLanguage();

	DominoText::SetLanguage(TEXT("az"), FString());
	TestEqual(TEXT("Canonical Azerbaijani Guest notice matches directive"),
		FString(DominoGuestFeature::Message()), FString(TEXT("Qonaq rejimində aktiv deyil")));
	TestEqual(TEXT("DominoText resolves Azerbaijani Guest notice"),
		DominoText::String(DominoGuestFeature::Message()), FString(TEXT("Qonaq rejimində aktiv deyil")));

	DominoText::SetLanguage(TEXT("en"), FString());
	TestEqual(TEXT("DominoText resolves English Guest notice"),
		DominoText::String(DominoGuestFeature::Message()), FString(TEXT("Not available in Guest mode")));

	TStrongObjectPtr<UGameInstance> GI(NewObject<UGameInstance>());
	TStrongObjectPtr<UDominonlineAccountSubsystem> Account(NewObject<UDominonlineAccountSubsystem>(GI.Get()));
	TStrongObjectPtr<UDominonlineFriendRoomSubsystem> FriendRooms(NewObject<UDominonlineFriendRoomSubsystem>(GI.Get()));
	TStrongObjectPtr<UDominoMainMenuWidget> Menu(NewObject<UDominoMainMenuWidget>(GI.Get()));
	auto Http = MakeShared<FCountingAccountHttp>();
	Account->InstallTestServices(Http, MakeShared<FMemorySessionStore>());
	Account->SignInAsGuest();
	FDominoAutonomousPerfectionAccessor::BindFriendRooms(*FriendRooms, Account.Get());
	FDominoAutonomousPerfectionAccessor::BuildMenu(*Menu, Account.Get());

	DominoText::SetLanguage(TEXT("az"), FString());

	// Friend room subsystem guards offline Guest with zero HTTP calls
	FriendRooms->CreateRoom(TEXT("Kafe Otaq"), TEXT("1234"));
	TestEqual(TEXT("FriendRoom CreateRoom blocked in Guest mode"),
		FriendRooms->GetStatusMessage(), FString(TEXT("Qonaq rejimində aktiv deyil")));
	FriendRooms->FetchRooms();
	TestEqual(TEXT("FriendRoom FetchRooms blocked in Guest mode"),
		FriendRooms->GetStatusMessage(), FString(TEXT("Qonaq rejimində aktiv deyil")));
	FriendRooms->JoinRoom(TEXT("ABCDEF"), TEXT("1234"));
	TestEqual(TEXT("FriendRoom JoinRoom blocked in Guest mode"),
		FriendRooms->GetStatusMessage(), FString(TEXT("Qonaq rejimində aktiv deyil")));
	TestEqual(TEXT("FriendRoom Guest operations issued zero HTTP requests"), Http->Requests, 0);

	// Direct OnlineCreate / OnlineJoin handlers on MainMenuWidget also shield Guest sessions
	FDominoAutonomousPerfectionAccessor::TriggerMenuOnlineCreate(*Menu);
	TestEqual(TEXT("MainMenu OnlineCreate shows localized Guest notice"),
		FDominoAutonomousPerfectionAccessor::MenuPanelBody(*Menu), FString(TEXT("Qonaq rejimində aktiv deyil")));
	FDominoAutonomousPerfectionAccessor::TriggerMenuOnlineJoin(*Menu);
	TestEqual(TEXT("MainMenu OnlineJoin shows localized Guest notice"),
		FDominoAutonomousPerfectionAccessor::MenuPanelBody(*Menu), FString(TEXT("Qonaq rejimində aktiv deyil")));

	// Dynamic AZ <-> EN re-localization while Guest modal is open
	FDominoAutonomousPerfectionAccessor::TriggerMenuFriends(*Menu);
	TestEqual(TEXT("Open Guest modal starts in Azerbaijani"),
		FDominoAutonomousPerfectionAccessor::MenuPanelBody(*Menu), FString(TEXT("Qonaq rejimində aktiv deyil")));
	DominoText::SetLanguage(TEXT("en"), FString());
	TestEqual(TEXT("Open Guest modal dynamically updates body to English without reopening"),
		FDominoAutonomousPerfectionAccessor::MenuPanelBody(*Menu), FString(TEXT("Not available in Guest mode")));
	TestEqual(TEXT("Open Guest modal dynamically updates title to English"),
		FDominoAutonomousPerfectionAccessor::MenuPanelTitle(*Menu), FString(TEXT("Friends")));
	DominoText::SetLanguage(TEXT("az"), FString());
	TestEqual(TEXT("Open Guest modal dynamically restores Azerbaijani body"),
		FDominoAutonomousPerfectionAccessor::MenuPanelBody(*Menu), FString(TEXT("Qonaq rejimində aktiv deyil")));
	TestEqual(TEXT("Open Guest modal dynamically restores Azerbaijani title"),
		FDominoAutonomousPerfectionAccessor::MenuPanelTitle(*Menu), FString(TEXT("Dostlar")));

	TestEqual(TEXT("Zero network calls emitted across entire Guest safety test"), Http->Requests, 0);
	Account->ExitOfflineGuest();
	DominoText::SetLanguage(SavedLanguage, FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoAutonomousPerfectionPhase2StitchResponsiveTest,
	"Dominonline.AutonomousPerfection.Phase2.StitchLocalizationAndResponsiveTouch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAutonomousPerfectionPhase2StitchResponsiveTest::RunTest(const FString&)
{
	using namespace DominoAutonomousPerfectionFixtures;
	const FString SavedLanguage = DominoText::GetLanguage();

	// 1. Verify Stitch OFL font faces exist in Content
	UFontFace* HeadingFace = LoadObject<UFontFace>(nullptr, TEXT("/Game/UI/V2/Fonts/Stitch/FF_Stitch_Heading.FF_Stitch_Heading"));
	UFontFace* BodyFace = LoadObject<UFontFace>(nullptr, TEXT("/Game/UI/V2/Fonts/Stitch/FF_Stitch_Body.FF_Stitch_Body"));
	TestNotNull(TEXT("Stitch Heading OFL FontFace (Epilogue Bold) loads"), HeadingFace);
	TestNotNull(TEXT("Stitch Body OFL FontFace (Plus Jakarta Sans) loads"), BodyFace);

	TStrongObjectPtr<UGameInstance> GI(NewObject<UGameInstance>());
	TStrongObjectPtr<UDominonlineAccountSubsystem> Account(NewObject<UDominonlineAccountSubsystem>(GI.Get()));
	TStrongObjectPtr<UDominonlineInventorySubsystem> InventorySub(NewObject<UDominonlineInventorySubsystem>(GI.Get()));
	TStrongObjectPtr<UDominonlineTournamentSubsystem> TournamentSub(NewObject<UDominonlineTournamentSubsystem>(GI.Get()));
	TStrongObjectPtr<UDominonlineTournamentOperationsSubsystem> OpsSub(NewObject<UDominonlineTournamentOperationsSubsystem>(GI.Get()));
	auto Http = MakeShared<FCountingAccountHttp>();
	Account->InstallTestServices(Http, MakeShared<FMemorySessionStore>());
	Account->SignInAsGuest();
	InventorySub->InstallAccountForTest(Account.Get());
	TournamentSub->InstallAccountForTest(Account.Get());
	OpsSub->InstallAccountForTest(Account.Get());

	TStrongObjectPtr<UDominoMainMenuWidget> Menu(NewObject<UDominoMainMenuWidget>(GI.Get()));
	TStrongObjectPtr<UDominonlineAccountWidget> AccountWidget(NewObject<UDominonlineAccountWidget>(GI.Get()));
	TStrongObjectPtr<UDominonlineInventoryWidget> ShopWidget(NewObject<UDominonlineInventoryWidget>(GI.Get()));
	TStrongObjectPtr<UDominonlineTournamentWidget> TournamentWidget(NewObject<UDominonlineTournamentWidget>(GI.Get()));
	TStrongObjectPtr<UDominoPrototypeHUDWidget> HUDWidget(NewObject<UDominoPrototypeHUDWidget>(GI.Get()));
	TStrongObjectPtr<UDominoHandEndWidget> HandEndWidget(NewObject<UDominoHandEndWidget>(GI.Get()));

	FDominoAutonomousPerfectionAccessor::BuildMenu(*Menu, Account.Get());
	FDominoAutonomousPerfectionAccessor::BuildAccount(*AccountWidget, Account.Get());
	FDominoAutonomousPerfectionAccessor::BuildInventory(*ShopWidget, Account.Get(), InventorySub.Get());
	FDominoAutonomousPerfectionAccessor::BuildTournaments(*TournamentWidget, Account.Get(), TournamentSub.Get(), OpsSub.Get());
	FDominoAutonomousPerfectionAccessor::BuildCafeHUD(*HUDWidget);
	HandEndWidget->Initialize();
	TSharedRef<SWidget> HandEndSlate = HandEndWidget->TakeWidget();
	(void)HandEndSlate;
	FDominoPublicHandResult SampleResult;
	SampleResult.Serial = 1;
	SampleResult.WinningTeam = 0;
	SampleResult.Points = 25;
	SampleResult.bAwaitingContinue = true;
	SampleResult.Summary.WinningTeam = 0;
	SampleResult.Summary.BaseAward = 25;
	SampleResult.Summary.AwardedPoints = 25;
	HandEndWidget->Present(SampleResult, 0, 10.f, nullptr);

	TestTrue(TEXT("Shop/Inventory surface embeds UDominoStitchBackdrop"), ContainsBackdrop(*ShopWidget));
	TestTrue(TEXT("Tournaments surface embeds UDominoStitchBackdrop"), ContainsBackdrop(*TournamentWidget));

	// 2. Responsive viewports & >=44px physical touch target verification
	const TArray<FIntPoint> Viewports = {
		FIntPoint(1280, 720),
		FIntPoint(854, 480),
		FIntPoint(540, 960),
		FIntPoint(540, 1070),
		FIntPoint(720, 1070)
	};

	const int32 InitialShopFont = FDominoAutonomousPerfectionAccessor::InventoryFirstTextFontSize(*ShopWidget);
	const int32 InitialTournamentFont = FDominoAutonomousPerfectionAccessor::TournamentHeadingFontSize(*TournamentWidget);

	for (const FIntPoint& VP : Viewports)
	{
		const bool bPortrait = VP.Y > VP.X;
		FDominoAutonomousPerfectionAccessor::LayoutMenu(*Menu, VP);
		FDominoAutonomousPerfectionAccessor::LayoutAccount(*AccountWidget, FVector2D(VP.X, VP.Y));
		FDominoAutonomousPerfectionAccessor::LayoutInventory(*ShopWidget, VP);
		FDominoAutonomousPerfectionAccessor::LayoutTournaments(*TournamentWidget, VP);
		FDominoAutonomousPerfectionAccessor::LayoutCafeHUD(*HUDWidget, VP);
		FDominoAutonomousPerfectionAccessor::LayoutHandEnd(*HandEndWidget, VP);

		TestEqual(TEXT("Shop orientation tracks viewport"), ShopWidget->IsPortraitPresentation(), bPortrait);
		TestEqual(TEXT("Tournaments orientation tracks viewport"), TournamentWidget->IsPortraitPresentation(), bPortrait);
		// UI pass 2 (2026-11-24): categories are one horizontally scrolling chip row in both orientations.
		TestEqual(TEXT("Shop category filters stay one scrollable row"),
			FDominoAutonomousPerfectionAccessor::InventoryCategoryRowCount(*ShopWidget), 1);

		if (!bPortrait)
		{
			const FVector2D SettingsSize = FDominoAutonomousPerfectionAccessor::ProfileSettingsSize(*AccountWidget);
			const float Scale = FMath::Min(static_cast<float>(VP.X) / 1280.f, static_cast<float>(VP.Y) / 720.f);
			TestTrue(TEXT("Account ProfileSettingsFrame >= 44px physical in landscape (including 854x480)"),
				SettingsSize.X * Scale >= 44.f && SettingsSize.Y * Scale >= 44.f);
		}
	}

	// Return to landscape and verify zero cumulative font-size drift after repeated orientation flips
	for (int32 Flip = 0; Flip < 6; ++Flip)
	{
		const FIntPoint VP = (Flip % 2 == 0) ? FIntPoint(540, 1070) : FIntPoint(1280, 720);
		FDominoAutonomousPerfectionAccessor::LayoutInventory(*ShopWidget, VP);
		FDominoAutonomousPerfectionAccessor::LayoutTournaments(*TournamentWidget, VP);
	}
	TestEqual(TEXT("Shop font sizes exhibit zero cumulative drift after 6 orientation flips"),
		FDominoAutonomousPerfectionAccessor::InventoryFirstTextFontSize(*ShopWidget), InitialShopFont);
	TestEqual(TEXT("Tournament heading font size exhibits zero cumulative drift after 6 orientation flips"),
		FDominoAutonomousPerfectionAccessor::TournamentHeadingFontSize(*TournamentWidget), InitialTournamentFont);

	// Verify InGameSettings & HandEndContinue >= 68 design units (45.3px at 854x480)
	for (const TCHAR* Name : { TEXT("ResumeGame"), TEXT("SettingsReturnToMainMenu"), TEXT("LanguageAz"), TEXT("LanguageEn") })
	{
		UWidget* Btn = HUDWidget->GetWidgetFromName(Name);
		TestNotNull(FString::Printf(TEXT("InGameSettings button %s exists"), Name), Btn);
		if (Btn)
		{
			const USizeBox* Box = Cast<USizeBox>(Btn->GetParent());
			TestNotNull(FString::Printf(TEXT("InGameSettings button %s wrapped in USizeBox"), Name), Box);
			if (Box)
			{
				TestTrue(FString::Printf(TEXT("InGameSettings button %s >= 68 design units (45.3px at 854x480)"), Name),
					Box->GetHeightOverride() >= 68.f);
			}
		}
	}
	if (const USizeBox* ContinueBox = FDominoAutonomousPerfectionAccessor::HandEndContinueBox(*HandEndWidget))
	{
		TestTrue(TEXT("HandEndContinue >= 68 design units (45.3px at 854x480)"), ContinueBox->GetHeightOverride() >= 68.f);
	}
	else
	{
		AddError(TEXT("HandEndContinue parent USizeBox missing"));
	}

	// Dynamic AZ <-> EN switching on HandEndWidget
	DominoText::SetLanguage(TEXT("en"), FString());
	HandEndWidget->Present(SampleResult, 0, 10.f, nullptr);
	const FString EnExplanation = HandEndWidget->GetExplanationText();
	DominoText::SetLanguage(TEXT("az"), FString());
	HandEndWidget->Present(SampleResult, 0, 10.f, nullptr);
	const FString AzExplanation = HandEndWidget->GetExplanationText();
	TestNotEqual(TEXT("HandEndWidget explanation localizes distinctly between AZ and EN"), AzExplanation, EnExplanation);

	InventorySub->Deinitialize();
	TournamentSub->Deinitialize();
	OpsSub->Deinitialize();
	Account->ExitOfflineGuest();
	DominoText::SetLanguage(SavedLanguage, FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoAutonomousPerfectionPhase3CameraAndLightingTest,
	"Dominonline.AutonomousPerfection.Phase3.CameraRigsAndMobileLightingLock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAutonomousPerfectionPhase3CameraAndLightingTest::RunTest(const FString&)
{
	// Verify virtual joysticks are disabled across DefaultInput.ini and DefaultEngine.ini
	bool bShowVirtualJoystick = true;
	FString DefaultTouchInterface = TEXT("Invalid");
	GConfig->GetBool(TEXT("/Script/Engine.InputSettings"), TEXT("bShowVirtualJoystick"), bShowVirtualJoystick, GInputIni);
	GConfig->GetString(TEXT("/Script/Engine.InputSettings"), TEXT("DefaultTouchInterface"), DefaultTouchInterface, GInputIni);
	TestFalse(TEXT("DefaultInput.ini disables bShowVirtualJoystick"), bShowVirtualJoystick);
	TestEqual(TEXT("DefaultInput.ini sets DefaultTouchInterface=None"), DefaultTouchInterface, FString(TEXT("None")));

	IConsoleVariable* QualityCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("domino.PremiumLightingQuality"));
	TestNotNull(TEXT("domino.PremiumLightingQuality CVar registered"), QualityCVar);
	const int32 SavedQuality = QualityCVar ? QualityCVar->GetInt() : 1;
	if (QualityCVar)
	{
		QualityCVar->Set(0, ECVF_SetByCode);
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false, TEXT("AutonomousPerfectionPhase3World"));
	TestNotNull(TEXT("Transient GamePreview world created"), World);
	if (!World)
	{
		if (QualityCVar) QualityCVar->Set(SavedQuality, ECVF_SetByCode);
		return false;
	}

	ADominoCafeEnvironmentV2* Env = World->SpawnActor<ADominoCafeEnvironmentV2>();
	ADominoViewRig* Rig = World->SpawnActor<ADominoViewRig>();
	TestNotNull(TEXT("ADominoCafeEnvironmentV2 spawned"), Env);
	TestNotNull(TEXT("ADominoViewRig spawned"), Rig);

	if (Env && Rig)
	{
		Rig->SetPresentationViewport(FIntPoint(1280, 720));

		auto VerifySceneExposureAndLights = [&](const TCHAR* StateLabel)
		{
			TestEqual(FString::Printf(TEXT("[%s] Mobile lighting quality active"), StateLabel), Env->GetPremiumLightingQuality(), 0);
			TestNotNull(FString::Printf(TEXT("[%s] CafeExposure post-process component exists"), StateLabel), Env->CafeExposure.Get());
			if (Env->CafeExposure)
			{
				const FPostProcessSettings& PP = Env->CafeExposure->Settings;
				TestEqual(FString::Printf(TEXT("[%s] Histogram Auto Exposure locked"), StateLabel),
					static_cast<int32>(PP.AutoExposureMethod), static_cast<int32>(EAutoExposureMethod::AEM_Histogram));
				TestTrue(FString::Printf(TEXT("[%s] Mobile exposure bias locked to -0.30 EV"), StateLabel),
					FMath::IsNearlyEqual(PP.AutoExposureBias, -0.30f, 0.01f));
				TestTrue(FString::Printf(TEXT("[%s] Histogram low percent = 55%%"), StateLabel),
					FMath::IsNearlyEqual(PP.AutoExposureLowPercent, 55.f, 0.01f));
				TestTrue(FString::Printf(TEXT("[%s] Histogram high percent = 94%%"), StateLabel),
					FMath::IsNearlyEqual(PP.AutoExposureHighPercent, 94.f, 0.01f));
				TestFalse(FString::Printf(TEXT("[%s] Physical camera exposure disabled"), StateLabel),
					PP.AutoExposureApplyPhysicalCameraExposure != 0);
			}

			TArray<UPointLightComponent*> Points;
			Env->GetComponents(Points);
			bool bFoundTable = false, bFoundSeated = false, bFoundLeftWrap = false, bFoundRightWrap = false;
			for (const UPointLightComponent* Light : Points)
			{
				if (!Light) continue;
				const FString Name = Light->GetName();
				if (Name == TEXT("MobileTableFill"))
				{
					bFoundTable = true;
					TestTrue(TEXT("MobileTableFill = 680 lm"), FMath::IsNearlyEqual(Light->Intensity, 680.f, 0.5f));
					TestTrue(TEXT("MobileTableFill = 4250 K"), FMath::IsNearlyEqual(Light->Temperature, 4250.f, 1.f));
					TestTrue(TEXT("MobileTableFill visible"), Light->IsVisible());
				}
				else if (Name == TEXT("MobileSeatedFill"))
				{
					bFoundSeated = true;
					TestTrue(TEXT("MobileSeatedFill = 250 lm"), FMath::IsNearlyEqual(Light->Intensity, 250.f, 0.5f));
					TestTrue(TEXT("MobileSeatedFill visible"), Light->IsVisible());
				}
				else if (Name == TEXT("MobileLeftWrapFill"))
				{
					bFoundLeftWrap = true;
					TestTrue(TEXT("MobileLeftWrapFill = 210 lm"), FMath::IsNearlyEqual(Light->Intensity, 210.f, 0.5f));
					TestTrue(TEXT("MobileLeftWrapFill visible"), Light->IsVisible());
				}
				else if (Name == TEXT("MobileRightWrapFill"))
				{
					bFoundRightWrap = true;
					TestTrue(TEXT("MobileRightWrapFill = 210 lm"), FMath::IsNearlyEqual(Light->Intensity, 210.f, 0.5f));
					TestTrue(TEXT("MobileRightWrapFill visible"), Light->IsVisible());
				}
			}
			TestTrue(FString::Printf(TEXT("[%s] All 4 mobile hero/facial wrap lights active"), StateLabel),
				bFoundTable && bFoundSeated && bFoundLeftWrap && bFoundRightWrap);
		};

		auto EvaluateCameraState = [&](const TCHAR* StateLabel, FMinimalViewInfo& OutView)
		{
			Rig->CompleteCameraBlendForTest();
			Rig->CalcCamera(0.016f, OutView);
			TestFalse(FString::Printf(TEXT("[%s] Camera location contains no NaN"), StateLabel), OutView.Location.ContainsNaN());
			TestFalse(FString::Printf(TEXT("[%s] Camera rotation contains no NaN"), StateLabel), OutView.Rotation.ContainsNaN());
			TestTrue(FString::Printf(TEXT("[%s] Camera FOV valid"), StateLabel), OutView.FOV >= 35.f && OutView.FOV <= 110.f);
			TestFalse(FString::Printf(TEXT("[%s] Camera does not override scene AutoExposureMethod"), StateLabel),
				OutView.PostProcessSettings.bOverride_AutoExposureMethod != 0);
			TestFalse(FString::Printf(TEXT("[%s] Camera does not override scene AutoExposureBias"), StateLabel),
				OutView.PostProcessSettings.bOverride_AutoExposureBias != 0);
			VerifySceneExposureAndLights(StateLabel);
		};

		FMinimalViewInfo LoungeView, OverheadView, HeroSeatedView, LeftSeatView, RightSeatView;

		// 1. Lounge (front-end menu)
		Env->SetFrontEndPresentation(true);
		Rig->SetFrontEndComposition(true);
		Rig->SkipMenuIntro();
		EvaluateCameraState(TEXT("Lounge"), LoungeView);

		// 2. Overhead (ClassicTable)
		Env->SetFrontEndPresentation(false);
		Rig->SetFrontEndComposition(false);
		Rig->ApplyViewMode(EDominoViewMode::ClassicTable);
		Rig->SetCameraOrbitYaw(0.f);
		EvaluateCameraState(TEXT("Overhead_ClassicTable"), OverheadView);

		// 3. Hero Table (ImmersiveSeated center yaw 0)
		Rig->ApplyViewMode(EDominoViewMode::ImmersiveSeated);
		if (Rig->ImmersiveLookPivot) Rig->ImmersiveLookPivot->SetRelativeRotation(FRotator::ZeroRotator);
		EvaluateCameraState(TEXT("HeroTable_ImmersiveSeated"), HeroSeatedView);

		// 4. LeftSeat (ImmersiveSeated look -24 deg)
		if (Rig->ImmersiveLookPivot) Rig->ImmersiveLookPivot->SetRelativeRotation(FRotator(0.f, -24.f, 0.f));
		EvaluateCameraState(TEXT("LeftSeat"), LeftSeatView);

		// 5. RightSeat (ImmersiveSeated look +24 deg)
		if (Rig->ImmersiveLookPivot) Rig->ImmersiveLookPivot->SetRelativeRotation(FRotator(0.f, 24.f, 0.f));
		EvaluateCameraState(TEXT("RightSeat"), RightSeatView);

		const float LeftDelta = FMath::FindDeltaAngleDegrees(HeroSeatedView.Rotation.Yaw, LeftSeatView.Rotation.Yaw);
		const float RightDelta = FMath::FindDeltaAngleDegrees(HeroSeatedView.Rotation.Yaw, RightSeatView.Rotation.Yaw);
		TestTrue(TEXT("LeftSeat camera yaws left relative to HeroTable"), LeftDelta < -10.f);
		TestTrue(TEXT("RightSeat camera yaws right relative to HeroTable"), RightDelta > 10.f);
		TestTrue(TEXT("Overhead camera sits higher than ImmersiveSeated camera"), OverheadView.Location.Z > HeroSeatedView.Location.Z + 30.f);
	}

	World->DestroyWorld(false);
	if (QualityCVar)
	{
		QualityCVar->Set(SavedQuality, ECVF_SetByCode);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoAutonomousPerfectionPhase4ShippingIsolationTest,
	"Dominonline.AutonomousPerfection.Phase4.ShippingIsolation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAutonomousPerfectionPhase4ShippingIsolationTest::RunTest(const FString&)
{
	FString QaHeader;
	const FString QaHeaderPath = FPaths::ProjectDir() / TEXT("Source/Dominonline/DominonlineQASafety.h");
	TestTrue(TEXT("DominonlineQASafety.h exists"), FFileHelper::LoadFileToString(QaHeader, *QaHeaderPath));
	TestTrue(TEXT("DominonlineQASafety.h is guarded by #if !UE_BUILD_SHIPPING"),
		QaHeader.Contains(TEXT("#if !UE_BUILD_SHIPPING")));

	TestFalse(TEXT("DominonlineQASafety::CanOpen fails closed when bShippingBuild=true"),
		DominonlineQASafety::CanOpen(true, NM_Standalone, true, true));

	FString UpluginJson;
	const FString UpluginPath = FPaths::ProjectDir() / TEXT("Plugins/DominoDevQA/DominoDevQA.uplugin");
	TestTrue(TEXT("DominoDevQA.uplugin exists"), FFileHelper::LoadFileToString(UpluginJson, *UpluginPath));
	TSharedPtr<FJsonObject> PluginObj;
	TSharedRef<TJsonReader<>> PluginReader = TJsonReaderFactory<>::Create(UpluginJson);
	TestTrue(TEXT("DominoDevQA.uplugin parses cleanly"), FJsonSerializer::Deserialize(PluginReader, PluginObj) && PluginObj.IsValid());
	if (PluginObj.IsValid())
	{
		bool bCanContainContent = true;
		PluginObj->TryGetBoolField(TEXT("CanContainContent"), bCanContainContent);
		TestFalse(TEXT("DominoDevQA cannot contain content"), bCanContainContent);
		const TArray<TSharedPtr<FJsonValue>>* Modules = nullptr;
		if (PluginObj->TryGetArrayField(TEXT("Modules"), Modules) && Modules && Modules->Num() == 1)
		{
			const TArray<TSharedPtr<FJsonValue>>* AllowList = nullptr;
			if ((*Modules)[0]->AsObject()->TryGetArrayField(TEXT("TargetConfigurationAllowList"), AllowList) && AllowList)
			{
				TestEqual(TEXT("DominoDevQA module allowlist has exactly 1 configuration"), AllowList->Num(), 1);
				if (AllowList->Num() == 1)
				{
					TestEqual(TEXT("DominoDevQA module allowlist is Development only"), (*AllowList)[0]->AsString(), FString(TEXT("Development")));
				}
			}
		}
	}

	FString UprojectJson;
	const FString UprojectPath = FPaths::ProjectDir() / TEXT("Dominonline.uproject");
	TestTrue(TEXT("Dominonline.uproject exists"), FFileHelper::LoadFileToString(UprojectJson, *UprojectPath));
	TestTrue(TEXT("Dominonline.uproject restricts DominoDevQA to Development"),
		UprojectJson.Contains(TEXT("\"DominoDevQA\"")) && UprojectJson.Contains(TEXT("\"Development\"")));

	return true;
}

#endif
