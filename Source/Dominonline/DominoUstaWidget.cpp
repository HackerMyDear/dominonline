#include "DominoUstaWidget.h"

#include "DominoGlass.h"
#include "DominoPresentationStyle.h"
#include "DominoShare.h"
#include "DominoText.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/DateTime.h"

namespace DominoUstaUI
{
	FString Day(const FDateTime& Date) { return FString::Printf(TEXT("%04d-%02d-%02d"), Date.GetYear(), Date.GetMonth(), Date.GetDay()); }
	const TCHAR* ModeName(EDominoUstaMode Mode) { return Mode == EDominoUstaMode::KlassikPairs ? TEXT("Classic Block 2x2") : TEXT("Fives 1v1"); }
	void AddSlot(UHorizontalBox* Row, UWidget* Widget, bool bFill = false, float Left = 8.f)
	{
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Widget);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(Left, 0.f, 0.f, 0.f));
		if (bFill) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	void AddRow(UVerticalBox* Box, UWidget* Widget, float Top = 8.f)
	{
		Box->AddChildToVerticalBox(Widget)->SetPadding(FMargin(0.f, Top, 0.f, 0.f));
	}
}

void UDominoUstaActionButton::Configure(UDominoUstaWidget* InOwner, const FString& InAction, const FString& InPayload)
{
	ActionOwner = InOwner; Action = InAction; Payload = InPayload;
	OnClicked.AddUniqueDynamic(this, &UDominoUstaActionButton::Click);
}

void UDominoUstaActionButton::Click()
{
	if (ActionOwner) ActionOwner->Act(Action, Payload);
}

UDominoUstaWidget* UDominoUstaWidget::Show(APlayerController* Owner)
{
	if (!Owner) return nullptr;
	UDominoUstaWidget* Sheet = CreateWidget<UDominoUstaWidget>(Owner, UDominoUstaWidget::StaticClass());
	if (Sheet) Sheet->AddToViewport(180);
	return Sheet;
}

TSharedRef<SWidget> UDominoUstaWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) Build();
	return Super::RebuildWidget();
}

void UDominoUstaWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MenuLayerGuard.Acquire(this);
	SetKeyboardFocus();
	if (GetOwningPlayer()) SetUserFocus(GetOwningPlayer());
}

void UDominoUstaWidget::NativeDestruct()
{
	MenuLayerGuard.Release();
	Super::NativeDestruct();
}

UTextBlock* UDominoUstaWidget::Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bTranslate)
{
	auto* Result = WidgetTree->ConstructWidget<UTextBlock>();
	DominoPresentationStyle::Text(Result, Size, Color);
	Result->SetText(bTranslate ? DominoText::Text(Text) : FText::AsCultureInvariant(Text));
	Result->SetAutoWrapText(true);
	Result->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Result;
}

// Pages are rebuilt in place: a named widget from the previous page still lives in the
// tree's outer until GC, so move it aside before reusing its name.
static void DominoUstaReleaseName(UWidgetTree* Tree, FName Name)
{
	if (!Tree || Name.IsNone()) return;
	if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Tree, Name))
		Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
}

UDominoUstaActionButton* UDominoUstaWidget::MakeAction(const FString& Caption, const FString& Action, const FString& Payload,
	int32 Kind, FName Name, bool bTranslate)
{
	DominoUstaReleaseName(WidgetTree, Name);
	auto* Result = WidgetTree->ConstructWidget<UDominoUstaActionButton>(UDominoUstaActionButton::StaticClass(), Name);
	Result->Configure(this, Action, Payload);
	DominoUi::StyleButton(Result, static_cast<DominoUi::EButtonKind>(FMath::Clamp(Kind, 0, 3)));
	DominoUiMotion::AttachPress(Result);
	auto Style = Result->GetStyle();
	Style.SetNormalPadding(FMargin(12.f, 8.f)).SetPressedPadding(FMargin(12.f, 8.f));
	Result->SetStyle(Style);
	Result->SetTouchMethod(EButtonTouchMethod::PreciseTap);
	auto* Text = Label(Caption, 18, DominoPresentationStyle::TextMain, bTranslate);
	Text->SetJustification(ETextJustify::Center);
	Text->SetColorAndOpacity(FSlateColor::UseForeground());
	Result->SetContent(Text);
	return Result;
}

UBorder* UDominoUstaWidget::Card(UWidget* Content)
{
	UBorder* Border = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Raised);
	Border->SetPadding(FMargin(14.f, 10.f));
	Border->SetContent(Content);
	return Border;
}

void UDominoUstaWidget::Build()
{
	using namespace DominoUstaUI;
	SetIsFocusable(true);
	if (ProgressPath.IsEmpty()) ProgressPath = GGameUserSettingsIni;
	auto* Canvas = DominoPresentationStyle::LandscapeCanvas(WidgetTree);
	WidgetTree->RootWidget->SetVisibility(ESlateVisibility::Visible);
	DesignSize = Cast<USizeBox>(Canvas->GetParent());
	auto* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrushColor(DominoPresentationStyle::MenuTint);
	auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
	ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); ShadeSlot->SetOffsets(FMargin(0.f));

	LayoutPanel = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong);
	DominoUiMotion::EnterPanel(LayoutPanel);
	LayoutPanel->SetPadding(FMargin(24.f));
	auto* PanelSlot = Canvas->AddChildToCanvas(LayoutPanel);
	PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); PanelSlot->SetOffsets(FMargin(24.f));
	auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	LayoutPanel->SetContent(Content);

	auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	Content->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	auto* Back = MakeAction(FString(), TEXT("back"), FString(), 1, TEXT("UstaBack"));
	auto* Arrow = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
	Arrow->Configure(EDominoPresentationGlyph::Back, 28.f, DominoPresentationStyle::TextMain);
	Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
	Back->SetContent(Arrow); Back->SetToolTipText(DominoText::Text(TEXT("Back")));
	auto* BackBox = DominoUi::TouchTarget(*WidgetTree, Back); BackBox->SetWidthOverride(68.f);
	AddSlot(Header, BackBox, false, 0.f);
	Title = Label(TEXT("MASTER'S TABLE"), 28, DominoPresentationStyle::AntiqueGold);
	DominoPresentationStyle::BrandText(Title, 28); DominoUi::SingleLine(Title);
	AddSlot(Header, Title, true, 16.f);

	Status = Label(FString(), 17, DominoPresentationStyle::AntiqueGold, false);
	Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(4.f, 0.f, 4.f, 6.f));

	// Retained scroll container for the shared no-scroll check; every view is laid out to fit.
	Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("UstaScroll"));
	DominoPresentationStyle::ScrollContent(Scroll);
	Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed); Scroll->SetAllowOverscroll(false);
	Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("UstaBody"));
	Cast<UScrollBoxSlot>(Scroll->AddChild(Body))->SetPadding(FMargin(4.f));

	UButton* Prev = nullptr; UButton* Next = nullptr; UTextBlock* PageText = nullptr;
	Pager = DominoUi::MakePager(*WidgetTree, TEXT("Usta"), Prev, PageText, Next);
	PagePrev = Prev; PageNext = Next; PageLabel = PageText;
	Prev->OnClicked.AddDynamic(this, &UDominoUstaWidget::PreviousPage);
	Next->OnClicked.AddDynamic(this, &UDominoUstaWidget::NextPage);
	Content->AddChildToVerticalBox(Pager)->SetHorizontalAlignment(HAlign_Center);

	const FVector2D Viewport = GetWorld() ? UWidgetLayoutLibrary::GetViewportSize(this) : FVector2D::ZeroVector;
	UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
	Refresh();
}

void UDominoUstaWidget::Refresh()
{
	if (!Body) return;
	Body->ClearChildren();
	Status->SetText(FText::AsCultureInvariant(Message));
	Status->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Pager->SetVisibility(ESlateVisibility::Collapsed);
	switch (View)
	{
	case EView::Play: BuildPlay(); break;
	case EView::Result: BuildResult(); break;
	default: BuildHome(); break;
	}
}

void UDominoUstaWidget::BuildHome()
{
	using namespace DominoUstaUI;
	Title->SetText(DominoText::Text(TEXT("MASTER'S TABLE")));
	AddRow(Body, Label(TEXT("Sit in the master's seat: choose your move first, then see what the master played and why."), 17,
		DominoPresentationStyle::TextDim), 0.f);

	// Ustanın sualı: one decision a day.
	const FDateTime Today = FDateTime::Now();
	const FString Key = Day(Today), Yesterday = Day(Today - FTimespan::FromDays(1));
	const int32 Answered = DominoUsta::DailyPoints(Key, ProgressPath);
	const int32 Streak = DominoUsta::LoadDailyStreak(Key, Yesterday, ProgressPath);
	auto* DailyRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	auto* DailyText = WidgetTree->ConstructWidget<UVerticalBox>();
	UTextBlock* DailyHeading = Label(TEXT("MASTER'S QUESTION"), 20, DominoPresentationStyle::AntiqueGold);
	DominoPresentationStyle::BrandText(DailyHeading, 20);
	DailyText->AddChildToVerticalBox(DailyHeading);
	DailyText->AddChildToVerticalBox(Label(Answered == INDEX_NONE
		? DominoText::String(TEXT("One decision a day, the same for everyone. Can you read the master?"))
		: DominoText::Format(TEXT("Answered today: +%d. Streak: %d days"), Answered, Streak), 16, DominoPresentationStyle::TextMain, false));
	AddSlot(DailyRow, DailyText, true, 0.f);
	auto* DailyBox = DominoUi::TouchTarget(*WidgetTree,
		MakeAction(Answered == INDEX_NONE ? TEXT("Answer") : TEXT("See again"), TEXT("daily"), FString(), 0, TEXT("UstaDaily")));
	DailyBox->SetMinDesiredWidth(170.f);
	AddSlot(DailyRow, DailyBox);
	AddRow(Body, Card(DailyRow));

	const int32 Stamps = DominoUsta::StampCount(ProgressPath);
	AddRow(Body, Label(DominoText::Format(TEXT("Rank: %s · Stamps %d / %d · Stars %d"),
		*DominoText::String(DominoUsta::RankTitle(Stamps)), Stamps, DominoUsta::LessonCount, DominoUsta::TotalStars(ProgressPath)),
		17, DominoPresentationStyle::Secondary, false));

	// Tables: six per page, 3x2 in landscape, a single column in portrait.
	DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, DominoUsta::LessonCount, LessonsPerPage());
	const int32 Columns = bPortrait ? 1 : 3;
	UHorizontalBox* Row = nullptr;
	for (int32 CardIndex = 0; CardIndex < LessonsPerPage(); ++CardIndex)
	{
		const int32 Id = PageIndex * LessonsPerPage() + CardIndex;
		if (Id >= DominoUsta::LessonCount) break;
		if (CardIndex % Columns == 0) { Row = WidgetTree->ConstructWidget<UHorizontalBox>(); AddRow(Body, Row, 8.f); }
		const int32 Best = DominoUsta::LoadBest(Id, ProgressPath);
		// The lesson itself is only built when opened; the card reads stored progress.
		const FString Progress = DominoUsta::HasStamp(Id, ProgressPath) ? FString(TEXT("★★★"))
			: Best > 0 ? DominoText::Format(TEXT("Best %d"), Best) : FString(TEXT("☆☆☆"));
		const FString Caption = FString::Printf(TEXT("%d. %s\n%s · %s"), Id + 1, *DominoText::String(DominoUsta::LessonTitle(Id)),
			*DominoText::String(ModeName(DominoUsta::LessonMode(Id))), *Progress);
		auto* Button = MakeAction(Caption, TEXT("lesson"), FString::FromInt(Id), 1, *FString::Printf(TEXT("UstaLesson%d"), Id), false);
		auto* Box = DominoUi::TouchTarget(*WidgetTree, Button, bPortrait ? 72.f : 84.f);
		AddSlot(Row, Box, true, CardIndex % Columns == 0 ? 0.f : 10.f);
	}
}

void UDominoUstaWidget::BuildPlay()
{
	using namespace DominoUstaUI;
	if (!Lesson.Decisions.IsValidIndex(Step)) { View = EView::Home; BuildHome(); return; }
	const FDominoUstaDecision& Decision = Lesson.Decisions[Step];
	Title->SetText(FText::AsCultureInvariant(bDaily ? DominoText::String(TEXT("MASTER'S QUESTION"))
		: DominoText::String(DominoUsta::LessonTitle(Lesson.Id))));
	const bool bRevealed = Chosen != INDEX_NONE;

	FString Info = DominoText::Format(TEXT("Master %s's seat · %s · Question %d / %d · Points %d"), *Lesson.Master,
		*DominoText::String(ModeName(Lesson.Mode)), Step + 1, Lesson.Decisions.Num(), Points);
	if (Lesson.Mode == EDominoUstaMode::Besler) Info += DominoText::Format(TEXT(" · Score %d – %d"), Decision.ScoreUs, Decision.ScoreThem);
	AddRow(Body, Label(Info, 17, DominoPresentationStyle::TextDim, false), 0.f);

	// Table: open ends, the last public events, tile counts.
	auto* Table = WidgetTree->ConstructWidget<UVerticalBox>();
	UTextBlock* Ends = Label(DominoText::Format(TEXT("Left end %d     Right end %d"), Decision.Board.GetLeftOpenPip(), Decision.Board.GetRightOpenPip()),
		22, DominoPresentationStyle::Ivory, false);
	DominoPresentationStyle::BrandText(Ends, 22);
	Table->AddChildToVerticalBox(Ends);
	TArray<FString> Events;
	for (const FDominoUstaEvent& Event : Decision.Recent) Events.Add(DominoUsta::EventText(Lesson.Mode, Event));
	if (!Events.IsEmpty()) Table->AddChildToVerticalBox(Label(FString::Join(Events, TEXT("   ·   ")), 15, DominoPresentationStyle::TextDim, false));
	const TArray<int32>& Counts = Decision.Context.PublicHandCounts;
	const FString CountLine = Lesson.Mode == EDominoUstaMode::KlassikPairs && Counts.Num() == 4
		? DominoText::Format(TEXT("Partner %d tiles · Opponents %d and %d tiles"), Counts[2], Counts[1], Counts[3])
		: DominoText::Format(TEXT("Opponent %d tiles · Market %d"), Counts.IsValidIndex(1) ? Counts[1] : 0, Decision.MarketCount);
	Table->AddChildToVerticalBox(Label(CountLine, 15, DominoPresentationStyle::Secondary, false));

	// The master's hand: the player taps a tile; the master's tile is marked after the reveal.
	DominoUstaReleaseName(WidgetTree, TEXT("UstaHand"));
	auto* Hand = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("UstaHand"));
	Hand->SetExplicitWrapSize(true); Hand->SetWrapSize(bPortrait ? 620.f : 680.f);
	const FDominoUstaOption& Master = Decision.Options[Decision.MasterOption];
	for (int32 Index = 0; Index < Decision.Hand.Num(); ++Index)
	{
		const FDominoTile& Tile = Decision.Hand[Index];
		auto* TileButton = WidgetTree->ConstructWidget<UDominoUstaActionButton>(UDominoUstaActionButton::StaticClass(),
			*FString::Printf(TEXT("UstaTile%d"), Index));
		DominoPresentationStyle::Button(TileButton);
		TileButton->Configure(this, TEXT("tile"), FString::FromInt(Index));
		auto* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>();
		const bool bMark = bRevealed ? Index == Master.HandIndex : Index == Selected;
		Face->Configure(Tile.Left, Tile.Right, bMark);
		auto* FaceSize = WidgetTree->ConstructWidget<USizeBox>(); FaceSize->SetWidthOverride(52.f); FaceSize->SetHeightOverride(96.f);
		FaceSize->SetContent(Face); TileButton->SetContent(FaceSize);
		const bool bPlayable = Decision.Options.ContainsByPredicate([Index](const FDominoUstaOption& Option) { return Option.HandIndex == Index; });
		TileButton->SetRenderOpacity(bPlayable ? 1.f : .45f);
		TileButton->SetIsEnabled(!bRevealed);
		Hand->AddChildToWrapBox(TileButton)->SetPadding(FMargin(3.f));
	}

	// Right column: the question, the side choice, or the reveal.
	auto* Side = WidgetTree->ConstructWidget<UVerticalBox>();
	if (!bRevealed)
	{
		Side->AddChildToVerticalBox(Label(TEXT("Your move: what would the master play?"), 19, DominoPresentationStyle::AntiqueGold));
		if (Selected != INDEX_NONE)
		{
			auto* SideRow = WidgetTree->ConstructWidget<UHorizontalBox>();
			AddSlot(SideRow, DominoUi::TouchTarget(*WidgetTree, MakeAction(DominoText::Format(TEXT("On the left (%d)"),
				Decision.Board.GetLeftOpenPip()), TEXT("side"), TEXT("L"), 0, TEXT("UstaLeft"), false)), true, 0.f);
			AddSlot(SideRow, DominoUi::TouchTarget(*WidgetTree, MakeAction(DominoText::Format(TEXT("On the right (%d)"),
				Decision.Board.GetRightOpenPip()), TEXT("side"), TEXT("R"), 0, TEXT("UstaRight"), false)), true, 10.f);
			AddRow(Side, SideRow);
		}
	}
	else
	{
		const FDominoUstaOption& Mine = Decision.Options[Chosen];
		UTextBlock* Verdict = Label(DominoUsta::VerdictText(LastJudgement), 22,
			LastJudgement.Points >= DominoUsta::PointsExact ? DominoPresentationStyle::AntiqueGold
			: LastJudgement.Points > 0 ? DominoPresentationStyle::Secondary : DominoPresentationStyle::DangerText, false);
		Side->AddChildToVerticalBox(Verdict);
		if (Chosen != Decision.MasterOption) AddRow(Side, Label(DominoUsta::MoveText(Mine, false), 17, DominoPresentationStyle::TextDim, false), 4.f);
		AddRow(Side, Label(DominoUsta::MoveText(Master, true), 18, DominoPresentationStyle::Ivory, false), 4.f);
		AddRow(Side, Label(DominoUsta::Explain(Decision, Chosen), 17, DominoPresentationStyle::TextMain, false), 6.f);
		const bool bLast = Step + 1 >= Lesson.Decisions.Num();
		AddRow(Side, DominoUi::TouchTarget(*WidgetTree, MakeAction(bLast ? TEXT("See the result") : TEXT("Next"), TEXT("next"),
			FString(), 0, TEXT("UstaNext"))), 10.f);
	}

	auto* Left = WidgetTree->ConstructWidget<UVerticalBox>();
	Left->AddChildToVerticalBox(Card(Table));
	AddRow(Left, Hand, 8.f);
	if (bPortrait)
	{
		AddRow(Body, Left, 8.f);
		AddRow(Body, Card(Side), 10.f);
	}
	else
	{
		auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* LeftSlot = Columns->AddChildToHorizontalBox(Left);
		LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* SideBox = WidgetTree->ConstructWidget<USizeBox>();
		SideBox->SetWidthOverride(430.f);
		SideBox->SetContent(Card(Side));
		Columns->AddChildToHorizontalBox(SideBox)->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		AddRow(Body, Columns, 8.f);
	}
}

void UDominoUstaWidget::BuildResult()
{
	using namespace DominoUstaUI;
	const int32 MaxPoints = Lesson.MaxPoints();
	Title->SetText(FText::AsCultureInvariant(bDaily ? DominoText::String(TEXT("MASTER'S QUESTION"))
		: DominoText::String(DominoUsta::LessonTitle(Lesson.Id))));
	auto* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	UTextBlock* Score = Label(DominoText::Format(TEXT("You matched the master: %d / %d"), Points, MaxPoints), 26,
		DominoPresentationStyle::AntiqueGold, false);
	DominoPresentationStyle::BrandText(Score, 26);
	Score->SetJustification(ETextJustify::Center);
	Box->AddChildToVerticalBox(Score);
	if (!bDaily)
	{
		UTextBlock* Stars = Label(DominoUsta::StarText(DominoUsta::Stars(Points, MaxPoints)), 40, DominoPresentationStyle::AntiqueGold, false);
		Stars->SetJustification(ETextJustify::Center);
		AddRow(Box, Stars, 4.f);
		if (bNewStamp)
		{
			UTextBlock* Stamp = Label(TEXT("New stamp earned! Three stars at this table."), 19, DominoPresentationStyle::Secondary);
			Stamp->SetJustification(ETextJustify::Center);
			AddRow(Box, Stamp, 6.f);
		}
		const int32 Stamps = DominoUsta::StampCount(ProgressPath);
		UTextBlock* Rank = Label(DominoText::Format(TEXT("Rank: %s · Stamps %d / %d · Stars %d"),
			*DominoText::String(DominoUsta::RankTitle(Stamps)), Stamps, DominoUsta::LessonCount, DominoUsta::TotalStars(ProgressPath)),
			17, DominoPresentationStyle::TextDim, false);
		Rank->SetJustification(ETextJustify::Center);
		AddRow(Box, Rank, 6.f);
	}
	else
	{
		UTextBlock* StreakText = Label(DominoText::Format(TEXT("Streak: %d days. A new question comes tomorrow."), DailyStreak), 19,
			DominoPresentationStyle::Secondary, false);
		StreakText->SetJustification(ETextJustify::Center);
		AddRow(Box, StreakText, 8.f);
	}
	auto* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
	AddSlot(Buttons, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("Share"), TEXT("share"), FString(), 0, TEXT("UstaShare"))), true, 0.f);
	if (!bDaily)
		AddSlot(Buttons, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("Play again"), TEXT("lesson"), FString::FromInt(Lesson.Id), 1,
			TEXT("UstaAgain"))), true, 10.f);
	AddSlot(Buttons, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("All tables"), TEXT("home"), FString(), 1, TEXT("UstaHome"))), true, 10.f);
	AddRow(Box, Buttons, 16.f);
	AddRow(Body, Card(Box), 12.f);
}

void UDominoUstaWidget::StartLesson(int32 LessonId)
{
	Lesson = DominoUsta::BuildLesson(LessonId);
	bDaily = false;
	Step = 0; Points = 0; Selected = INDEX_NONE; Chosen = INDEX_NONE; bNewStamp = false;
	Message.Reset();
	View = Lesson.Decisions.IsEmpty() ? EView::Home : EView::Play;
}

void UDominoUstaWidget::StartDaily()
{
	const FDateTime Today = FDateTime::Now();
	DayKey = DominoUstaUI::Day(Today);
	PreviousDayKey = DominoUstaUI::Day(Today - FTimespan::FromDays(1));
	Lesson = DominoUsta::DailyQuestion(Today.GetYear(), Today.GetMonth(), Today.GetDay());
	bDaily = true;
	Step = 0; Points = 0; Selected = INDEX_NONE; Chosen = INDEX_NONE; bNewStamp = false;
	Message = DominoUsta::DailyPoints(DayKey, ProgressPath) != INDEX_NONE
		? DominoText::String(TEXT("Already answered today: this replay does not change your result.")) : FString();
	View = Lesson.Decisions.IsEmpty() ? EView::Home : EView::Play;
}

void UDominoUstaWidget::ChooseTile(int32 HandIndex)
{
	if (!Lesson.Decisions.IsValidIndex(Step) || Chosen != INDEX_NONE) return;
	const FDominoUstaDecision& Decision = Lesson.Decisions[Step];
	TArray<int32> Matches;
	for (int32 Index = 0; Index < Decision.Options.Num(); ++Index) if (Decision.Options[Index].HandIndex == HandIndex) Matches.Add(Index);
	if (Matches.IsEmpty()) { Selected = INDEX_NONE; Message = DominoText::String(TEXT("That tile fits neither end.")); return; }
	Message.Reset();
	if (Matches.Num() == 1) { Commit(Matches[0]); return; }
	Selected = HandIndex; // fits both different ends: ask for a side
}

void UDominoUstaWidget::Commit(int32 Option)
{
	if (!Lesson.Decisions.IsValidIndex(Step) || !Lesson.Decisions[Step].Options.IsValidIndex(Option)) return;
	Chosen = Option;
	Selected = INDEX_NONE;
	LastJudgement = DominoUsta::Judge(Lesson.Decisions[Step], Option);
	Points += LastJudgement.Points;
}

void UDominoUstaWidget::Advance()
{
	if (Chosen == INDEX_NONE) return;
	Chosen = INDEX_NONE;
	if (++Step < Lesson.Decisions.Num()) return;
	Finish();
}

void UDominoUstaWidget::Finish()
{
	View = EView::Result;
	Message.Reset();
	if (bDaily) DailyStreak = DominoUsta::RecordDaily(DayKey, PreviousDayKey, Points, ProgressPath);
	else bNewStamp = DominoUsta::RecordLesson(Lesson.Id, Points, Lesson.MaxPoints(), ProgressPath);
}

void UDominoUstaWidget::Act(const FString& Action, const FString& Payload)
{
	if (Action == TEXT("back"))
	{
		if (View == EView::Home) { Close(); return; }
		View = EView::Home; Message.Reset();
	}
	else if (Action == TEXT("home")) { View = EView::Home; Message.Reset(); }
	else if (Action == TEXT("lesson")) StartLesson(FCString::Atoi(*Payload));
	else if (Action == TEXT("daily")) StartDaily();
	else if (Action == TEXT("tile")) ChooseTile(FCString::Atoi(*Payload));
	else if (Action == TEXT("side") && Selected != INDEX_NONE && Lesson.Decisions.IsValidIndex(Step))
		Commit(DominoUsta::FindOption(Lesson.Decisions[Step], Selected, Payload == TEXT("L") ? EDominoBoardSide::Left : EDominoBoardSide::Right));
	else if (Action == TEXT("next")) Advance();
	else if (Action == TEXT("share"))
	{
		const FString Text = bDaily ? DominoUsta::ShareDailyText(DayKey, Points, DailyStreak)
			: DominoUsta::ShareLessonText(Lesson.Id, Points, Lesson.MaxPoints());
		if (!DominoShare::ShareText(Text)) Message = DominoText::String(TEXT("Copied. Paste it to your friends."));
	}
	Refresh();
}

void UDominoUstaWidget::PreviousPage() { PageIndex = FMath::Max(0, PageIndex - 1); Refresh(); }
void UDominoUstaWidget::NextPage() { ++PageIndex; Refresh(); }

void UDominoUstaWidget::Close()
{
	RemoveFromParent();
}

FReply UDominoUstaWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back)
	{
		Act(TEXT("back"));
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDominoUstaWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	const FVector2D Size = Geometry.GetLocalSize();
	UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
}

void UDominoUstaWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
	if (!DesignSize || Viewport.X <= 0 || Viewport.Y <= 0 || LastViewport == Viewport) return;
	LastViewport = Viewport;
	const bool bNewPortrait = Viewport.Y > Viewport.X;
	const bool bChanged = bPortrait != bNewPortrait;
	bPortrait = bNewPortrait;
	DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f);
	DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f);
	LayoutPanel->SetPadding(FMargin(bPortrait ? 20.f : 24.f));
	if (bChanged) Refresh();
}
