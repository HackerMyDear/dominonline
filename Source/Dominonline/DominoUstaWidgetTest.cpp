#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominoUstaWidget.h"
#include "DominoPlayerController.h"
#include "DominoText.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/ConfigCacheIni.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "UObject/StrongObjectPtr.h"

struct FDominoUstaTestAccessor
{
	static void Resize(UDominoUstaWidget& W, FIntPoint Size) { W.UpdateResponsiveLayout(Size); }
	static UDominoUstaWidget::EView View(const UDominoUstaWidget& W) { return W.View; }
	static const FDominoUstaLesson& Lesson(const UDominoUstaWidget& W) { return W.Lesson; }
	static int32 Step(const UDominoUstaWidget& W) { return W.Step; }
	static int32 Selected(const UDominoUstaWidget& W) { return W.Selected; }
	static int32 Chosen(const UDominoUstaWidget& W) { return W.Chosen; }
	static int32 Points(const UDominoUstaWidget& W) { return W.Points; }
	static FString Page(const UDominoUstaWidget& W) { return W.PageLabel->GetText().ToString(); }
	static void Next(UDominoUstaWidget& W) { W.NextPage(); }
	static void Previous(UDominoUstaWidget& W) { W.PreviousPage(); }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoUstaWidgetTest, "Dominonline.Usta.WidgetFitsAndFlows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoUstaWidgetTest::RunTest(const FString&)
{
	using A = FDominoUstaTestAccessor;
	TStrongObjectPtr<UGameInstance> Instance(NewObject<UGameInstance>(GEngine));
	Instance->InitializeForMinimalNetRPC(FName(*(TEXT("/Temp/DominoUsta_") + FGuid::NewGuid().ToString(EGuidFormats::Digits))));
	UWorld* World = Instance->GetWorld();
	auto* Player = NewObject<ULocalPlayer>(GEngine);
	Instance->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0));
	auto* Controller = World->SpawnActor<ADominoPlayerController>();
	Controller->Player = Player; Player->PlayerController = Controller; Controller->SetAsLocalPlayerController();

	// GConfig only writes to a file it has loaded (same pattern as the puzzle test).
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Usta") /
		FString::Printf(TEXT("UstaWidget-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	FFileHelper::SaveStringToFile(TEXT("[Dominonline.Usta]\n"), *Path);
	GConfig->LoadFile(Path);
	auto* Sheet = CreateWidget<UDominoUstaWidget>(Controller);
	Sheet->ProgressPath = Path;
	TArray<TSharedRef<SWidget>> Live; Live.Add(Sheet->TakeWidget());
	FWidgetRenderer Renderer(true);
	auto CheckFits = [&](FIntPoint Size, const FString& Screen)
	{
		TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
		const auto Slate = Sheet->TakeWidget();
		for (int32 Frame = 0; Frame < 4; ++Frame) { Renderer.DrawWidget(Target.Get(), Slate, FVector2D(Size), .1f); FlushRenderingCommands(); }
		int32 Scrolls = 0;
		Sheet->WidgetTree->ForEachWidget([&](UWidget* Child)
		{
			if (auto* Scroll = Cast<UScrollBox>(Child))
			{
				++Scrolls;
				TestTrue(*FString::Printf(TEXT("%s %dx%d fits (scroll extent %.2f)"), *Screen, Size.X, Size.Y, Scroll->GetScrollOffsetOfEnd()),
					Scroll->GetScrollOffsetOfEnd() < 1.f);
				TestEqual(TEXT("Scroll bar is collapsed"), Scroll->GetScrollBarVisibility(), ESlateVisibility::Collapsed);
			}
		});
		TestTrue(TEXT("Retained scroll container checked"), Scrolls > 0);
	};
	// Plays one option through the real buttons' actions, asking for a side when the tile fits two different ends.
	auto Choose = [&](int32 Option, FIntPoint Size, const FString& Screen)
	{
		const FDominoUstaDecision& Decision = A::Lesson(*Sheet).Decisions[A::Step(*Sheet)];
		const FDominoUstaOption& Move = Decision.Options[Option];
		Sheet->Act(TEXT("tile"), FString::FromInt(Move.HandIndex));
		if (A::Selected(*Sheet) != INDEX_NONE)
		{
			CheckFits(Size, Screen + TEXT(" side choice"));
			Sheet->Act(TEXT("side"), Move.Side == EDominoBoardSide::Left ? TEXT("L") : TEXT("R"));
		}
		TestEqual(TEXT("The tapped move is the judged move"), A::Chosen(*Sheet), Option);
	};

	for (const FIntPoint Size : { FIntPoint(1280, 720), FIntPoint(720, 1280) })
	{
		A::Resize(*Sheet, Size);
		Sheet->Act(TEXT("home"));
		CheckFits(Size, TEXT("Usta home"));
		TestEqual(TEXT("Twelve tables on two pages"), A::Page(*Sheet), FString(TEXT("1 / 2")));
		A::Next(*Sheet); CheckFits(Size, TEXT("Usta home page 2"));
		TestEqual(TEXT("Second page label"), A::Page(*Sheet), FString(TEXT("2 / 2")));
		A::Previous(*Sheet);
		TestEqual(TEXT("Back to the first page"), A::Page(*Sheet), FString(TEXT("1 / 2")));

		for (const int32 LessonId : { 0, 1 })
		{
			const FString Name = LessonId == 0 ? TEXT("Klassik lesson") : TEXT("Beşlər lesson");
			Sheet->Act(TEXT("lesson"), FString::FromInt(LessonId));
			if (!TestTrue(TEXT("Lesson opens"), A::View(*Sheet) == UDominoUstaWidget::EView::Play)) break;
			const int32 Count = A::Lesson(*Sheet).Decisions.Num();
			for (int32 Decision = 0; Decision < Count; ++Decision)
			{
				CheckFits(Size, Name + TEXT(" question"));
				const FDominoUstaDecision& Current = A::Lesson(*Sheet).Decisions[Decision];
				// First decision: the master's move; the rest: the weakest move, to show the explanation of a miss.
				int32 Pick = Current.MasterOption;
				if (Decision > 0)
					for (int32 Index = 0; Index < Current.Options.Num(); ++Index)
						if (Current.Options[Index].Score.Total < Current.Options[Pick].Score.Total) Pick = Index;
				Choose(Pick, Size, Name);
				if (Decision == 0) TestEqual(TEXT("Master's move scores 3"), A::Points(*Sheet), 3);
				CheckFits(Size, Name + TEXT(" reveal"));
				Sheet->Act(TEXT("next"));
			}
			TestTrue(TEXT("Result after the last question"), A::View(*Sheet) == UDominoUstaWidget::EView::Result);
			CheckFits(Size, Name + TEXT(" result"));
			TestEqual(TEXT("Best score stored"), DominoUsta::LoadBest(LessonId, Path), A::Points(*Sheet));
		}

		Sheet->Act(TEXT("home"));
		Sheet->Act(TEXT("daily"));
		TestEqual(TEXT("Daily question has one decision"), A::Lesson(*Sheet).Decisions.Num(), 1);
		CheckFits(Size, TEXT("Daily question"));
		Choose(A::Lesson(*Sheet).Decisions[0].MasterOption, Size, TEXT("Daily"));
		CheckFits(Size, TEXT("Daily reveal"));
		Sheet->Act(TEXT("next"));
		CheckFits(Size, TEXT("Daily result"));
		Sheet->Act(TEXT("back"));
		TestTrue(TEXT("Back returns to the table list"), A::View(*Sheet) == UDominoUstaWidget::EView::Home);
	}
	TestTrue(TEXT("Entry caption translated"), DominoText::HasTranslation(TEXT("MASTER'S TABLE")));
	Sheet->RemoveFromParent();
	FlushRenderingCommands();
	GConfig->UnloadFile(Path);
	IFileManager::Get().Delete(*Path);
	Instance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
