#include "DominoVariantWidget.h"

#include "Domino3DPrototype.h"
#include "DominoPlayerController.h"
#include "DominoPresentationState.h"
#include "HAL/PlatformTime.h"
#include "DominoPresentationStyle.h"
#include "DominoTelemetry.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "Engine/World.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Input/Events.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr int32 Human = 0;
	constexpr int32 Bot = 1;
	constexpr EDominoBoardSide VariantLeft = EDominoBoardSide::Left;
	constexpr EDominoBoardSide VariantRight = EDominoBoardSide::Right;

	const TCHAR* SeatName(int32 Seat)
	{
		return Seat == Human ? TEXT("Sən") : TEXT("Kompüter");
	}

	FSlateFontInfo VariantFont(int32 Size, bool bHeading = false)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bHeading ? TEXT("Bold") : TEXT("Regular"), Size);
		if (UFont* Face = DominoPresentationStyle::SansFont(Font, bHeading)) Font.FontObject = Face;
		return Font;
	}

	TSharedRef<STextBlock> MakeVariantHudLabel(const TCHAR* Text, int32 Size, const FLinearColor& Color, bool bHeading = false)
	{
		return SNew(STextBlock)
			.Font(VariantFont(Size, bHeading))
			.ColorAndOpacity(Color)
			.Text(FText::FromString(Text));
	}

	const FSlateBrush* VariantGlassPanelBrush()
	{
		using namespace DominoPresentationStyle;
		static const FSlateRoundedBoxBrush Brush(GlassFillStrong, RadiusCard, Hairline, 1.f);
		return &Brush;
	}

	const FSlateBrush* VariantPillBadgeBrush()
	{
		using namespace DominoPresentationStyle;
		static const FSlateBrush Brush = PillBrush(Gold.CopyWithNewOpacity(.18f), Gold.CopyWithNewOpacity(.55f), 1.f);
		return &Brush;
	}

	const FButtonStyle& VariantGlassButtonStyle(bool bPrimary = false)
	{
		using namespace DominoPresentationStyle;
		auto Build = [](bool bIsPrimary)
		{
			FButtonStyle Style;
			Style.SetNormal(FSlateRoundedBoxBrush(bIsPrimary ? Gold : GlassRaised, RadiusButton,
				bIsPrimary ? GoldGlow.CopyWithNewOpacity(.85f) : Hairline, bIsPrimary ? 1.5f : 1.f));
			Style.SetHovered(FSlateRoundedBoxBrush(bIsPrimary ? GoldGlow : GlassHover, RadiusButton,
				bIsPrimary ? GoldGlow : HairlineStrong, 1.5f));
			Style.SetPressed(FSlateRoundedBoxBrush(bIsPrimary ? GoldDeep : GlassPressed, RadiusButton,
				bIsPrimary ? GoldDeep : Mint.CopyWithNewOpacity(.55f), 1.f));
			Style.SetDisabled(FSlateRoundedBoxBrush(GlassFill.CopyWithNewOpacity(.45f), RadiusButton, Hairline, 1.f));
			Style.SetNormalForeground(FSlateColor(bIsPrimary ? OnGold : TextMain));
			Style.SetHoveredForeground(FSlateColor(bIsPrimary ? OnGold : TextMain));
			Style.SetPressedForeground(FSlateColor(bIsPrimary ? OnGold : TextMain));
			Style.SetDisabledForeground(FSlateColor(TextOff));
			Style.SetNormalPadding(FMargin(Space12, Space8));
			Style.SetPressedPadding(FMargin(Space12, Space8 + 1.f, Space12, Space8 - 1.f));
			return Style;
		};
		static const FButtonStyle PrimaryStyle = Build(true);
		static const FButtonStyle SecondaryStyle = Build(false);
		return bPrimary ? PrimaryStyle : SecondaryStyle;
	}

	const FButtonStyle& VariantTileButtonStyle(bool bSelected)
	{
		using namespace DominoPresentationStyle;
		auto Build = [](bool bIsSelected)
		{
			FButtonStyle Style;
			const FLinearColor Rim = bIsSelected ? Mint.CopyWithNewOpacity(.85f) : Hairline;
			const FLinearColor Fill = bIsSelected ? FMath::Lerp(GlassRaised, Mint.CopyWithNewOpacity(.72f), .22f) : GlassFill;
			Style.SetNormal(FSlateRoundedBoxBrush(Fill, RadiusButton, Rim, bIsSelected ? 2.f : 1.f));
			Style.SetHovered(FSlateRoundedBoxBrush(GlassHover, RadiusButton, bIsSelected ? Mint : HairlineStrong, bIsSelected ? 2.f : 1.5f));
			Style.SetPressed(FSlateRoundedBoxBrush(GlassPressed, RadiusButton, Mint.CopyWithNewOpacity(.7f), 1.5f));
			Style.SetDisabled(FSlateRoundedBoxBrush(GlassFill.CopyWithNewOpacity(.40f), RadiusButton, Hairline, 1.f));
			Style.SetNormalPadding(FMargin(3.f));
			Style.SetPressedPadding(FMargin(3.f, 4.f, 3.f, 2.f));
			return Style;
		};
		static const FButtonStyle SelectedStyle = Build(true);
		static const FButtonStyle NormalStyle = Build(false);
		return bSelected ? SelectedStyle : NormalStyle;
	}
}

const FDominoVariantText& GetDominoVariantText(EDominoVariant Mode)
{
	static const FDominoVariantText Draw{
		TEXT("1v1 Bazar"), TEXT("draw"),
		TEXT("Kompüterə qarşı 7 daşla başla.\nUyğun daş yoxdursa, bazardan çək. Hədəf 101 xaldır."),
		TEXT("28 daşdan hər oyunçuya 7 daş paylanır. Qalan 14 daş bazara qoyulur.\n\n")
		TEXT("Hər əli ən böyük cütü olan oyunçu həmin daşla açır. Cüt yoxdursa, xallarının cəmi ən böyük olan daş açır. Cəmlər bərabərdirsə, böyük yarısı olan daş seçilir.\n\n")
		TEXT("Daşı masadakı iki açıq ucdan birinə uyğunlaşdır. Uyğun daşın yoxdursa, uyğun daş tapana qədər bazardan çək. Bazar boşdursa və uyğun daşın yoxdursa, pas ver.\n\n")
		TEXT("Əlini bitirən oyunçu rəqibin əlində qalan bütün xalları alır. Ardıcıl iki pas əli bağlayır (balıq). Əlində az xal qalan oyunçu rəqibin bütün xallarını alır. Bərabərlikdə xal verilmir. 101 xala çatan və ya onu keçən qalibdir.")};
	static const FDominoVariantText Block{
		TEXT("Klassik Blok"), TEXT("block"),
		TEXT("Kompüterə qarşı 7 daşla başla.\nBazar yoxdur. Uyğun daş yoxdursa, pas ver. Hədəf 101 xaldır."),
		TEXT("28 daşdan hər oyunçuya 7 daş paylanır. Qalan 14 daş oyuna qatılmır.\n\n")
		TEXT("Hər əli ən böyük cütü olan oyunçu həmin daşla açır. Cüt yoxdursa, xallarının cəmi ən böyük olan daş açır. Cəmlər bərabərdirsə, böyük yarısı olan daş seçilir.\n\n")
		TEXT("Daşı masadakı iki açıq ucdan birinə uyğunlaşdır. Uyğun daşın yoxdursa, pas ver.\n\n")
		TEXT("Əlini bitirən oyunçu rəqibin əlində qalan bütün xalları alır. Ardıcıl iki pas əli bağlayır (balıq). Əlində az xal qalan oyunçu rəqibin bütün xallarını alır. Bərabərlikdə xal verilmir. 101 xala çatan və ya onu keçən qalibdir.")};
	static const FDominoVariantText Fives{
		TEXT("Beşlər"), TEXT("all_fives"),
		TEXT("Uyğun daş yoxdursa, bazardan çək.\nAçıq ucların cəmi 5-in mislidirsə, xal qazan. Hədəf 150 xaldır."),
		TEXT("28 daşdan hər oyunçuya 7 daş paylanır. Qalan 14 daş bazara qoyulur. Hər əli ən böyük cütü olan oyunçu həmin daşla açır. Cüt yoxdursa, xallarının cəmi ən böyük olan daş açır. Cəmlər bərabərdirsə, böyük yarısı olan daş seçilir.\n\n")
		TEXT("Daşı masadakı iki açıq ucdan birinə uyğunlaşdır. Uyğun daşın yoxdursa, uyğun daş tapana qədər bazardan çək. Bazar boşdursa və uyğun daşın yoxdursa, pas ver.\n\n")
		TEXT("Hər gedişdə açıq ucların cəmi 5-in mislidirsə, həmin cəm oyunçuya xal kimi yazılır. Açıq ucdakı cütün hər iki yarısı sayılır. Açılış cütü yalnız iki ucla oynanır.\n\n")
		TEXT("Əlini bitirən oyunçu son gedişin xalına əlavə olaraq rəqibin qalan xallarını ən yaxın 5-in mislinə yuvarlaqlaşdıraraq alır. Ardıcıl iki pas əli bağlayır (balıq). Əlində az xal qalan oyunçu rəqibin qalan xallarını eyni qayda ilə alır. Bərabərlikdə əl üçün xal verilmir. 150 xala çatan və ya onu keçən oyunçu matçı dərhal qazanır.")};

	static const FDominoVariantText Chaos{
		TEXT("Xaos çayxanası"), TEXT("chaos"),
		TEXT("Hər əl yeni sürpriz qayda ilə başlayır.\nKim uyğunlaşsa, o qazanır. Hədəf 101 xaldır."),
		TEXT("Oyun 1v1 Bazar qaydaları ilə oynanır, amma hər əlin əvvəlində təsadüfi bir sürpriz qayda seçilir. Eyni qayda ardıcıl iki dəfə düşmür.\n\n")
		TEXT("Beşlər bayramı: açıq ucların cəmi 5-in mislidirsə, həmin cəm xal kimi yazılır.\n\n")
		TEXT("Üçlər bayramı: açıq ucların cəmi 3-ün mislidirsə, həmin cəm xal kimi yazılır.\n\n")
		TEXT("Açıq bazar: bazarın növbəti daşı hamıya görünür.\n\n")
		TEXT("Dubl günü: masaya qoyulan hər dubl dərhal +10 xal verir.\n\n")
		TEXT("Bazar bağlıdır: bu əldə bazardan daş çəkmək olmur, uyğun daş yoxdursa pas ver.\n\n")
		TEXT("İkiqat xal: əli qazanan oyunçunun xalı iki dəfə sayılır.\n\n")
		TEXT("Qısa əl: hər oyunçuya 7 yox, 5 daş paylanır.\n\n")
		TEXT("Blits: hər gedişə 5 saniyən var. Vaxt bitəndə oyun sənin yerinə avtomatik gedir.\n\n")
		TEXT("Əlini bitirən və ya balıqda az xalı qalan oyunçu rəqibin qalan xallarını alır. 101 xala çatan və ya onu keçən qalibdir.")};

	switch (Mode)
	{
	case EDominoVariant::Chaos: return Chaos;
	case EDominoVariant::Block: return Block;
	case EDominoVariant::AllFives: return Fives;
	default: return Draw;
	}
}

const TCHAR* GetDominoChaosRuleText(EDominoChaosRule Rule)
{
	switch (Rule)
	{
	case EDominoChaosRule::FivesFever: return TEXT("Beşlər bayramı (5-in mislinə xal)");
	case EDominoChaosRule::ThreesFever: return TEXT("Üçlər bayramı (3-ün mislinə xal)");
	case EDominoChaosRule::PeekMarket: return TEXT("Açıq bazar (növbəti daş görünür)");
	case EDominoChaosRule::DoubleBonus: return TEXT("Dubl günü (hər dubl +10)");
	case EDominoChaosRule::ClosedMarket: return TEXT("Bazar bağlıdır (çəkmək yoxdur)");
	case EDominoChaosRule::DoubleStakes: return TEXT("İkiqat xal (əlin xalı x2)");
	case EDominoChaosRule::ShortHand: return TEXT("Qısa əl (5 daş)");
	case EDominoChaosRule::Blitz: return TEXT("Blits (hər gedişə 5 saniyə)");
	default: return TEXT("");
	}
}

void UDominoVariantWidget::BeginMatch(EDominoVariant Mode, int32 Seed)
{
	StopMatch();
	SetIsFocusable(true);
	Match.Emplace(Mode, Seed);
	Commentator.Reset(); PassSerial = 0; HandsFinished = 0; bHandCounted = false; CommentaryUntil = 0;
	CommentarySeed = uint32(Seed);
	Match->StartNextHand();
	bAnalyticsActive = true;
	DominoTelemetry::LogVariantStart(GetDominoVariantText(Mode).AnalyticsMode);
	PublishPosition();
	DominoUiMotion::EnterPanel(this);
}

void UDominoVariantWidget::StopMatch()
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(OpponentTimer);
	FinishAnalytics();
	Match.Reset();
	SelectedTile = INDEX_NONE;
	ActionMessage = FText::GetEmpty();
	MovePoints = FText::GetEmpty();
}

void UDominoVariantWidget::FinishAnalytics()
{
	if (!bAnalyticsActive) return;
	bAnalyticsActive = false;
	DominoTelemetry::LogVariantEnd(GetDominoVariantText(Match->GetMode()).AnalyticsMode);
}

TSharedRef<SWidget> UDominoVariantWidget::RebuildWidget()
{
	using namespace DominoPresentationStyle;
	// Compact info card in the top-left corner; the table stays visible behind it.
	const auto Header = SNew(SBox).MaxDesiredWidth(560.f)
	[
		SNew(SBorder)
		.BorderImage(VariantGlassPanelBrush())
		.Padding(FMargin(Space12, Space8))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SAssignNew(NameLabel, STextBlock).Font(VariantFont(TypeSize(ETypeRole::Body, false), true))
					.ColorAndOpacity(Gold)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
			[
				SAssignNew(ScoreLabel, STextBlock).Font(VariantFont(TypeSize(ETypeRole::Body, false), true))
					.ColorAndOpacity(TextMain).WrapTextAt(500.f)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f).HAlign(HAlign_Left)
			[
				SAssignNew(RuleBadge, SBorder)
				.BorderImage(VariantPillBadgeBrush())
				.Padding(FMargin(10.f, 3.f))
				.Visibility(EVisibility::Collapsed)
				[
					SAssignNew(RuleLabel, STextBlock).Font(VariantFont(TypeSize(ETypeRole::Caption, false), true))
						.ColorAndOpacity(Gold).WrapTextAt(500.f)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)
			[
				SAssignNew(MarketLabel, STextBlock).Font(VariantFont(TypeSize(ETypeRole::Caption, false)))
					.ColorAndOpacity(TextDim).WrapTextAt(500.f)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)
			[
				SAssignNew(CommentaryLabel, STextBlock).Font(VariantFont(TypeSize(ETypeRole::Caption, false), true))
					.ColorAndOpacity(Gold).WrapTextAt(500.f).Visibility(EVisibility::Collapsed)
			]
		]
	];

	// Same camera as the normal game: drag to look around, pinch to zoom; this button re-centres it.
	const auto TopRight = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, Space8, 0.f)
		[
			SNew(SButton)
			.ButtonStyle(&VariantGlassButtonStyle(false))
			.OnClicked_UObject(this, &ThisClass::ResetCamera)
			.ToolTipText(FText::FromString(TEXT("Kameranı yerinə qaytar")))
			[
				MakeVariantHudLabel(TEXT("Kamera"), 15, TextMain, true)
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton)
			.ButtonStyle(&VariantGlassButtonStyle(false))
			.OnClicked_UObject(this, &ThisClass::Leave)
			[
				MakeVariantHudLabel(TEXT("Menyu"), 15, TextMain, true)
			]
		];

	auto ActionButton = [this](TSharedPtr<SButton>& Out, const TCHAR* Label, bool bPrimary, FOnClicked OnClicked)
	{
		return SAssignNew(Out, SButton)
			.ButtonStyle(&VariantGlassButtonStyle(bPrimary))
			.ContentPadding(FMargin(DominoPresentationStyle::Space16, 10.f))
			.OnClicked(OnClicked)
			[ MakeVariantHudLabel(Label, 17, bPrimary ? DominoPresentationStyle::OnGold : DominoPresentationStyle::TextMain, true) ];
	};

	// Hand dock: centred, only as wide as the hand, so the near table edge stays visible.
	const auto Footer = SNew(SBox).MaxDesiredWidth(1100.f)
	[
		SNew(SBorder)
		.BorderImage(VariantGlassPanelBrush())
		.Padding(FMargin(Space12, Space8))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(4.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SAssignNew(StatusLabel, STextBlock).Font(VariantFont(TypeSize(ETypeRole::Body, false), true))
						.ColorAndOpacity(TextMain).Justification(ETextJustify::Center)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Space12, 0.f, 0.f, 0.f)
				[
					SAssignNew(PointsLabel, STextBlock).Font(VariantFont(TypeSize(ETypeRole::Body, false), true))
						.ColorAndOpacity(Gold)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).MaxDesiredWidth(860.f)
					[
						SAssignNew(HandRow, SScrollBox).Orientation(Orient_Horizontal)
							.ScrollBarAlwaysVisible(false)
							.NavigationDestination(EDescendantScrollDestination::IntoView)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Space8, 0.f, 0.f, 0.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)
					[ ActionButton(LeftButton, TEXT("◀ Sol uc"), true, FOnClicked::CreateUObject(this, &ThisClass::PlaySelected, VariantLeft)) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)
					[ ActionButton(RightButton, TEXT("Sağ uc ▶"), true, FOnClicked::CreateUObject(this, &ThisClass::PlaySelected, VariantRight)) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)
					[ ActionButton(DrawButton, TEXT("Bazardan çək"), true, FOnClicked::CreateUObject(this, &ThisClass::Draw)) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)
					[ ActionButton(PassButton, TEXT("Pas"), true, FOnClicked::CreateUObject(this, &ThisClass::Pass)) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)
					[ ActionButton(NextButton, TEXT("Növbəti əl"), true, FOnClicked::CreateUObject(this, &ThisClass::NextHand)) ]
				]
			]
		]
	];

	HeaderPanel = Header;
	TopRightPanel = TopRight;
	FooterPanel = Footer;
	RefreshHud();
	return SNew(SSafeZone).IsTitleSafe(true)
		[
			SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(Space8)
			[ Header ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(Space8)
			[ TopRight ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(Space8)
			[ Footer ]
		];
}

void UDominoVariantWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	NameLabel.Reset();
	ScoreLabel.Reset();
	MarketLabel.Reset();
	StatusLabel.Reset();
	PointsLabel.Reset();
	CommentaryLabel.Reset();
	RuleLabel.Reset();
	RuleBadge.Reset();
	HandRow.Reset();
	LeftButton.Reset();
	RightButton.Reset();
	DrawButton.Reset();
	PassButton.Reset();
	NextButton.Reset();
	HandFaces.Reset();
	HeaderPanel.Reset();
	TopRightPanel.Reset();
	FooterPanel.Reset();
}

void UDominoVariantWidget::PublishPosition()
{
	if (auto* Controller = GetOwningPlayer<ADominoPlayerController>())
	{
		if (auto* Visualizer = Controller->GetBoardVisualizer())
		{
			TArray<FDominoPublicBoardTile> History;
			for (const auto& Tile : Match->GetBoard().GetPlayedTiles())
			{
				auto& Entry = History.AddDefaulted_GetRef();
				Entry.LeftPip = Tile.PhysicalTile.Left;
				Entry.RightPip = Tile.PhysicalTile.Right;
				Entry.OrientedLeft = Tile.OrientedLeft;
				Entry.OrientedRight = Tile.OrientedRight;
				Entry.PlacementSide = Tile.PlacementSide;
				Entry.PlacementSequence = Tile.PlacementSequence;
			}
			Visualizer->SetPresentationHistory(&History, false, true);
		}
	}

	if (Match->GetMatchWinner() != INDEX_NONE) FinishAnalytics();
	UpdateCommentary();
	RefreshHud();
	ScheduleOpponent();
}

void UDominoVariantWidget::UpdateCommentary()
{
	if (!Match) return;
	// Seat 0 (you) is team 0, the computer is team 1: the same us/them view as the 2x2 table.
	if (Match->IsHandOver() && !bHandCounted) { ++HandsFinished; bHandCounted = true; }
	if (!Match->IsHandOver()) bHandCounted = false;
	FDominoPresentationState View;
	View.bHandActive = !Match->IsHandOver();
	View.CurrentPlayerIndex = Match->GetTurn();
	View.PublicSeatHandCounts = {Match->GetHand(0).Num(), Match->GetHand(1).Num()};
	for (const auto& Tile : Match->GetBoard().GetPlayedTiles())
	{
		auto& Entry = View.PublicPlayedTiles.AddDefaulted_GetRef();
		Entry.LeftPip = Tile.PhysicalTile.Left; Entry.RightPip = Tile.PhysicalTile.Right;
		Entry.PlacementSequence = Tile.PlacementSequence;
	}
	View.PlayedTileCount = View.PublicPlayedTiles.Num();
	View.ConfirmedPassSerial = PassSerial;
	View.TeamASetScore = Match->GetScore(0); View.TeamBSetScore = Match->GetScore(1);
	View.LastHandResult.Serial = HandsFinished;
	View.LastHandResult.WinningTeam = Match->GetHandWinner();
	View.LastHandResult.Points = Match->GetLastHandPoints();
	View.LastHandResult.Summary.Reason = Match->GetHandWinner() == INDEX_NONE ? EDominoHandEndReason::EqualityCarry
		: Match->WasBlocked() ? EDominoHandEndReason::BlockedWin : EDominoHandEndReason::NormalFinish;
	View.bMatchComplete = Match->GetMatchWinner() != INDEX_NONE;
	View.WinningTeamIndex = Match->GetMatchWinner();
	const EDominoCommentEvent Event = Commentator.Observe(View, 0);
	if (Event == EDominoCommentEvent::None || !FDominoCommentator::IsEnabled()) return;
	// In 1v1 the chatter moments come often; keep half of them, never more than one every few seconds.
	const double Now = FPlatformTime::Seconds();
	if (!FDominoCommentator::IsMajor(Event) && (Now < CommentaryUntil + 3.0 || (CommentarySeed + View.PlayedTileCount) % 2)) return;
	const FString Line = FDominoCommentator::LineFor(Event, CommentarySeed++);
	if (Line.IsEmpty() || !CommentaryLabel) return;
	CommentaryLabel->SetText(FText::FromString(Line));
	CommentaryLabel->SetVisibility(EVisibility::Visible);
	CommentaryUntil = Now + 4.0;
}

void UDominoVariantWidget::RefreshHud()
{
	if (!Match || !HandRow) return;
	NameLabel->SetText(FText::FromString(GetDominoVariantText(Match->GetMode()).Name));
	ScoreLabel->SetText(FText::FromString(FString::Printf(TEXT("Sən %d · Kompüter %d · Hədəf %d"),
		Match->GetScore(Human), Match->GetScore(Bot), Match->GetTarget())));
	const bool bNoMarket = Match->GetMode() == EDominoVariant::Block || Match->GetChaosRule() == EDominoChaosRule::ClosedMarket;
	const FString Market = bNoMarket
		? FString(TEXT("Bazar yoxdur")) : FString::Printf(TEXT("Bazarda %d daş"), Match->GetMarketCount());
	FString Line = FString::Printf(TEXT("%s · Kompüterin əlində %d daş"), *Market, Match->GetHand(Bot).Num());
	if (const TOptional<FDominoTile> Peek = Match->GetPeekTile())
		Line += FString::Printf(TEXT(" · Növbəti bazar daşı: %d|%d"), Peek->Left, Peek->Right);
	const bool bChaosRule = Match->GetChaosRule() != EDominoChaosRule::None;
	RuleLabel->SetText(bChaosRule
		? FText::FromString(FString::Printf(TEXT("Bu əlin sürprizi: %s"), GetDominoChaosRuleText(Match->GetChaosRule())))
		: FText::GetEmpty());
	RuleBadge->SetVisibility(bChaosRule ? EVisibility::Visible : EVisibility::Collapsed);
	MarketLabel->SetText(FText::FromString(Line));
	PointsLabel->SetText(MovePoints);
	if (CommentaryLabel && FPlatformTime::Seconds() > CommentaryUntil) CommentaryLabel->SetVisibility(EVisibility::Collapsed);
	PointsLabel->SetVisibility(MovePoints.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible);

	HandRow->ClearChildren();
	HandFaces.Reset();
	const auto& Hand = Match->GetHand(Human);
	for (int32 Index = 0; Index < Hand.Num(); ++Index)
	{
		const auto& Tile = Hand[Index];
		auto* Face = NewObject<UDominoTileFaceWidget>(this);
		Face->Configure(Tile.Left, Tile.Right, Index == SelectedTile);
		HandFaces.Add(Face);
		const bool bPlayable = Match->CanPlay(Human, Index, VariantLeft) || Match->CanPlay(Human, Index, VariantRight);
		// On your turn the tiles you can play stand up and the rest fade, so the choice is obvious.
		const bool bYourTurn = !Match->IsHandOver() && Match->GetTurn() == Human;
		const bool bSelected = Index == SelectedTile;
		TSharedRef<SButton> TileButton = SNew(SButton)
			.ButtonStyle(&VariantTileButtonStyle(bSelected))
			.ContentPadding(FMargin(2.f))
			.IsEnabled(bPlayable)
			.TouchMethod(EButtonTouchMethod::PreciseTap)
			.OnClicked_UObject(this, &ThisClass::PickTile, Index)
			.AccessibleText(FText::FromString(Tile.ToString()))
			[
				SNew(SBox).WidthOverride(HandTileWidth).HeightOverride(HandTileHeight)
				[ Face->TakeWidget() ]
			];
		TileButton->SetRenderOpacity(bYourTurn && !bPlayable ? .38f : 1.f);
		TileButton->SetRenderTransform(FSlateRenderTransform(FVector2D(0.f, bSelected ? -12.f : (bYourTurn && bPlayable ? -5.f : 0.f))));
		HandRow->AddSlot().Padding(4.f, 14.f, 4.f, 2.f)
		[
			TileButton
		];
	}
	HandRow->SetVisibility(Hand.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible);
	RefreshActions();
}

void UDominoVariantWidget::RefreshActions()
{
	FString Status;
	const int32 MatchWinner = Match->GetMatchWinner();
	if (MatchWinner != INDEX_NONE)
		Status = MatchWinner == Human ? TEXT("Matçı qazandın!") : TEXT("Kompüter matçı qazandı.");
	else if (Match->IsHandOver())
	{
		const int32 Winner = Match->GetHandWinner();
		const TCHAR* End = Match->WasBlocked() ? TEXT("Balıq") : TEXT("Əl bitdi");
		Status = Winner == INDEX_NONE
			? FString::Printf(TEXT("%s · Bərabərlik"), End)
			: FString::Printf(TEXT("%s · %s +%d"), End, SeatName(Winner), Match->GetLastHandPoints());
	}
	else if (Match->GetTurn() == Bot) Status = TEXT("Kompüterin növbəsidir.");
	else if (SelectedTile != INDEX_NONE) Status = TEXT("Daşı qoymaq üçün ucu seç.");
	else if (Match->CanDraw(Human)) Status = TEXT("Uyğun daş yoxdur. Bazardan çək.");
	else if (Match->CanPass(Human)) Status = TEXT("Uyğun daş yoxdur. Pas ver.");
	else Status = TEXT("Sənin növbəndir. Daşı seç.");

	if (!ActionMessage.IsEmpty() && !Match->IsHandOver())
		Status = ActionMessage.ToString() + TEXT(" ") + Status;
	StatusLabel->SetText(FText::FromString(Status));
	LeftButton->SetVisibility(Match->CanPlay(Human, SelectedTile, VariantLeft) ? EVisibility::Visible : EVisibility::Collapsed);
	RightButton->SetVisibility(Match->CanPlay(Human, SelectedTile, VariantRight) ? EVisibility::Visible : EVisibility::Collapsed);
	DrawButton->SetVisibility(Match->CanDraw(Human) ? EVisibility::Visible : EVisibility::Collapsed);
	PassButton->SetVisibility(Match->CanPass(Human) ? EVisibility::Visible : EVisibility::Collapsed);
	NextButton->SetVisibility(Match->IsHandOver() && MatchWinner == INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed);
}

void UDominoVariantWidget::ScheduleOpponent()
{
	if (UWorld* World = GetWorld(); World && Match->GetTurn() == Bot)
		World->GetTimerManager().SetTimer(OpponentTimer, this, &ThisClass::PlayOpponentTurn, OpponentDelaySeconds, false);
}

void UDominoVariantWidget::PlayOpponentTurn()
{
	if (!Match || Match->GetTurn() != Bot) return;
	ActionMessage = FText::GetEmpty();
	const int32 Before = Match->GetMarketCount();
	if (Match->DrawUntilPlayable(Bot))
		ActionMessage = FText::FromString(FString::Printf(TEXT("Kompüter %d daş çəkdi."), Before - Match->GetMarketCount()));
	if (const auto Move = Match->ChooseMove(Bot); Move.IsSet())
	{
		ApplyMove(Bot, Move->HandIndex, Move->Side);
	}
	else if (Match->Pass(Bot))
	{
		++PassSerial;
		ActionMessage = FText::FromString(ActionMessage.ToString() +
			(ActionMessage.IsEmpty() ? TEXT("Kompüter pas verdi.") : TEXT(" Kompüter pas verdi.")));
		PublishPosition();
	}
}

void UDominoVariantWidget::ApplyMove(int32 Seat, int32 Index, EDominoBoardSide Side)
{
	if (!Match || !Match->Play(Seat, Index, Side)) return;
	SelectedTile = INDEX_NONE;
	const int32 Points = Match->GetLastMovePoints();
	if (Points > 0)
		MovePoints = FText::FromString(FString::Printf(TEXT("Son xal · %s +%d"), SeatName(Seat), Points));
	PublishPosition();
}

FReply UDominoVariantWidget::PickTile(int32 Index)
{
	if (!Match) return FReply::Handled();
	const bool bLeft = Match->CanPlay(Human, Index, VariantLeft);
	const bool bRight = Match->CanPlay(Human, Index, VariantRight);
	if (!bLeft && !bRight) return FReply::Handled();

	ActionMessage = FText::GetEmpty();
	if (bLeft && bRight && !Match->GetBoard().IsEmpty())
	{
		SelectedTile = Index;
		RefreshHud();
	}
	else ApplyMove(Human, Index, bLeft ? VariantLeft : VariantRight);
	return FReply::Handled();
}

FReply UDominoVariantWidget::PlaySelected(EDominoBoardSide Side)
{
	ApplyMove(Human, SelectedTile, Side);
	return FReply::Handled();
}

FReply UDominoVariantWidget::Draw()
{
	if (!Match) return FReply::Handled();
	const int32 Before = Match->GetMarketCount();
	if (Match->DrawUntilPlayable(Human))
	{
		ActionMessage = FText::FromString(FString::Printf(TEXT("%d daş çəkdin."), Before - Match->GetMarketCount()));
		PublishPosition();
		if (HandRow) HandRow->ScrollToEnd();
	}
	return FReply::Handled();
}

FReply UDominoVariantWidget::Pass()
{
	if (Match && Match->Pass(Human))
	{
		++PassSerial;
		ActionMessage = FText::FromString(TEXT("Pas verdin."));
		PublishPosition();
	}
	return FReply::Handled();
}

FReply UDominoVariantWidget::NextHand()
{
	if (Match && Match->StartNextHand())
	{
		ActionMessage = FText::GetEmpty();
		MovePoints = FText::GetEmpty();
		SelectedTile = INDEX_NONE;
		PublishPosition();
		if (HandRow) HandRow->ScrollToStart();
	}
	return FReply::Handled();
}

bool UDominoVariantWidget::IsCameraOrbitStartAllowed(const FVector2D& ScreenPosition) const
{
	const float Scale = FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(this));
	const FVector2D Absolute = UWidgetLayoutLibrary::GetViewportWidgetGeometry(this).LocalToAbsolute(ScreenPosition / Scale);
	for (const TSharedPtr<SWidget>& Panel : {HeaderPanel, TopRightPanel, FooterPanel})
		if (Panel.IsValid() && Panel->GetVisibility().IsVisible() && Panel->GetTickSpaceGeometry().IsUnderLocation(Absolute))
			return false;
	return true;
}

FReply UDominoVariantWidget::ResetCamera()
{
	if (auto* Controller = GetOwningPlayer<ADominoPlayerController>()) Controller->ResetCameraOrbit();
	return FReply::Handled();
}

FReply UDominoVariantWidget::Leave()
{
	if (auto* Controller = GetOwningPlayer<ADominoPlayerController>()) Controller->CloseVariant();
	return FReply::Handled();
}

void UDominoVariantWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	if (CommentaryLabel && CommentaryLabel->GetVisibility() == EVisibility::Visible && FPlatformTime::Seconds() > CommentaryUntil)
		CommentaryLabel->SetVisibility(EVisibility::Collapsed);

	// Blitz clock: first draft written with Gemini, reviewed and adjusted here.
	const bool bHasMatch = Match.IsSet();
	const bool bHandOver = !bHasMatch || Match->IsHandOver();
	const int32 CurrentTurn = bHasMatch ? Match->GetTurn() : INDEX_NONE;
	const bool bBlitzHumanTurn = bHasMatch && Match->GetChaosRule() == EDominoChaosRule::Blitz && !bHandOver
		&& Match->GetMatchWinner() == INDEX_NONE && CurrentTurn == Human;

	// Reset the countdown whenever it is not an active Blitz human turn.
	if (!bBlitzHumanTurn)
	{
		bBlitzCountdownActive = false;
		BlitzRemainingSeconds = 0.0f;
		LastDisplayedBlitzSeconds = INDEX_NONE;
		LastSeenTurn = CurrentTurn;
		bLastSeenHandOver = bHandOver;
		return;
	}
	// A new human turn starts a fresh 5 s clock.
	if (!bBlitzCountdownActive || LastSeenTurn != Human || bLastSeenHandOver)
	{
		bBlitzCountdownActive = true;
		BlitzRemainingSeconds = BlitzTurnDuration;
		LastDisplayedBlitzSeconds = INDEX_NONE;
	}
	LastSeenTurn = Human;
	bLastSeenHandOver = false;

	BlitzRemainingSeconds = FMath::Max(0.0f, BlitzRemainingSeconds - DeltaTime);
	const int32 WholeSeconds = FMath::CeilToInt(BlitzRemainingSeconds);
	// RefreshActions rebuilds the status text; only the prefix is refreshed here.
	if (StatusLabel.IsValid() && (WholeSeconds != LastDisplayedBlitzSeconds || !StatusLabel->GetText().ToString().StartsWith(TEXT("Blits: "))))
	{
		FString BaseStatus = StatusLabel->GetText().ToString();
		const FString Separator = TEXT(" · ");
		if (BaseStatus.StartsWith(TEXT("Blits: ")))
		{
			const int32 SepIndex = BaseStatus.Find(Separator);
			if (SepIndex != INDEX_NONE) BaseStatus = BaseStatus.Mid(SepIndex + Separator.Len());
		}
		StatusLabel->SetText(FText::FromString(FString::Printf(TEXT("Blits: %d san · %s"), WholeSeconds, *BaseStatus)));
		LastDisplayedBlitzSeconds = WholeSeconds;
	}
	if (BlitzRemainingSeconds <= 0.0f)
	{
		bBlitzCountdownActive = false;
		LastDisplayedBlitzSeconds = INDEX_NONE;
		BlitzTimeout();
	}
}

void UDominoVariantWidget::BlitzTimeout()
{
	if (!Match.IsSet() || Match->IsHandOver() || Match->GetMatchWinner() != INDEX_NONE || Match->GetTurn() != Human) return;
	ActionMessage = FText::FromString(TEXT("Vaxt bitdi, avtomatik gediş edildi."));
	SelectedTile = INDEX_NONE;
	Match->DrawUntilPlayable(Human);
	if (const TOptional<FDominoVariantMove> Move = Match->ChooseMove(Human)) ApplyMove(Human, Move->HandIndex, Move->Side);
	else if (Match->Pass(Human)) { ++PassSerial; PublishPosition(); }
}

FReply UDominoVariantWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back) return Leave();
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
