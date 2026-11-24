#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "DominoGlass.h"
#include "DominoPresentationStyle.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"

namespace
{
double Channel(float C) { return C; } // FLinearColor already stores linear values.
double Luminance(const FLinearColor& C) { return .2126 * Channel(C.R) + .7152 * Channel(C.G) + .0722 * Channel(C.B); }
double Contrast(const FLinearColor& A, const FLinearColor& B)
{
    double L1 = Luminance(A), L2 = Luminance(B);
    if (L1 < L2) Swap(L1, L2);
    return (L1 + .05) / (L2 + .05);
}
/** Alpha-composites in sRGB space (how the phone UI blends), returns a linear colour. */
FLinearColor Over(const FLinearColor& Top, const FLinearColor& Bottom)
{
    const FColor T = Top.ToFColor(true), B = Bottom.ToFColor(true);
    const float A = Top.A;
    return FLinearColor::FromSRGBColor(FColor(
        uint8(FMath::RoundToInt(T.R * A + B.R * (1.f - A))),
        uint8(FMath::RoundToInt(T.G * A + B.G * (1.f - A))),
        uint8(FMath::RoundToInt(T.B * A + B.B * (1.f - A)))));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoGlassContrast, "Dominonline.UI.Glass.Contrast",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoGlassContrast::RunTest(const FString&)
{
    using namespace DominoPresentationStyle;
    // The brightest things behind the menus: lit windows and polished wood in the cafe.
    for (const TCHAR* Hex : { TEXT("F0B860"), TEXT("E8A852"), TEXT("C08850") })
    {
        const FLinearColor Scene = Color(Hex);
        for (const FLinearColor& Fill : { GlassFill, GlassFillStrong, GlassRaised })
        {
            const FLinearColor Panel = Over(GlassSheen.CopyWithNewOpacity(.045f), Over(Fill, Scene));
            TestTrue(FString::Printf(TEXT("TextMain >= 7:1 over %s (%.2f)"), Hex, Contrast(TextMain, Panel)), Contrast(TextMain, Panel) >= 7.0);
            TestTrue(FString::Printf(TEXT("TextDim >= 4.5:1 over %s (%.2f)"), Hex, Contrast(TextDim, Panel)), Contrast(TextDim, Panel) >= 4.5);
        }
    }
    TestTrue(TEXT("Text on gold >= 7:1"), Contrast(OnGold, Gold) >= 7.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoGlassBorderTest, "Dominonline.UI.Glass.Border",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoGlassBorderTest::RunTest(const FString&)
{
    UWidgetTree* Tree = NewObject<UWidgetTree>(GetTransientPackage());
    UDominoGlassBorder* Glass = DominoUi::MakeGlass(*Tree, EDominoGlassKind::Strong, TEXT("GlassUnderTest"));
    TestNotNull(TEXT("Glass border is created"), Glass);
    if (!Glass) return false;
    TestTrue(TEXT("Glass border is a UBorder for existing callers"), Glass->IsA<UBorder>());
    TestTrue(TEXT("Strong glass uses the dense fill"), Glass->GetLookForTest().Fill.Equals(DominoPresentationStyle::GlassFillStrong));
    TestTrue(TEXT("Strong glass casts a shadow"), Glass->GetLookForTest().bShadow);
    UTextBlock* Content = Tree->ConstructWidget<UTextBlock>();
    Glass->SetContent(Content);
    TSharedRef<SWidget> Slate = Glass->TakeWidget();
    TestTrue(TEXT("Content stays a child after the glass wrapper is built"), Glass->GetContent() == Content);
    Glass->SetAccentRim(DominoPresentationStyle::Mint, 2.f);
    TestTrue(TEXT("Accent rim replaces the default rim"), Glass->GetLookForTest().Rim.Equals(DominoPresentationStyle::Mint));
    Glass->SetAccentRim(FLinearColor::Transparent);
    TestTrue(TEXT("Transparent accent restores the default rim"), Glass->GetLookForTest().Rim.Equals(DominoPresentationStyle::Hairline));
    const DominoUi::FCard Card = DominoUi::MakeCard(*Tree, DominoUi::ECardVariant::Hero);
    TestTrue(TEXT("Cards are glass now"), Card.Body && Card.Body->IsA<UDominoGlassBorder>());
    TestTrue(TEXT("Hero card uses the gold ramp"), Cast<UDominoGlassBorder>(Card.Body) && Cast<UDominoGlassBorder>(Card.Body)->GetLookForTest().bGoldRamp);
    Glass->ReleaseSlateResources(true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMotionTween, "Dominonline.UI.Motion.Tween",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoMotionTween::RunTest(const FString&)
{
    UWidgetTree* Tree = NewObject<UWidgetTree>(GetTransientPackage());
    USizeBox* Panel = Tree->ConstructWidget<USizeBox>();
    DominoUiMotion::SetForceMotionForTest(true);
    ON_SCOPE_EXIT { DominoUiMotion::SetForceMotionForTest(false); };

    Panel->SetVisibility(ESlateVisibility::Collapsed);
    DominoUiMotion::EnterPanel(Panel);
    TestNotEqual(TEXT("EnterPanel shows a collapsed widget"), Panel->GetVisibility(), ESlateVisibility::Collapsed);
    TestTrue(TEXT("Enter starts transparent"), Panel->GetRenderOpacity() < .01f);
    DominoUiMotion::AdvanceForTest(.11f);
    TestTrue(TEXT("Halfway is partly visible"), Panel->GetRenderOpacity() > .3f && Panel->GetRenderOpacity() < 1.f);
    DominoUiMotion::AdvanceForTest(.2f);
    TestEqual(TEXT("Enter ends opaque"), Panel->GetRenderOpacity(), 1.f);
    TestTrue(TEXT("Enter ends at rest"), Panel->GetRenderTransform().Translation.IsNearlyZero());
    TestFalse(TEXT("Finished tween is dropped"), DominoUiMotion::IsAnimating(Panel));

    bool bDone = false;
    DominoUiMotion::ExitPanel(Panel, [&bDone]() { bDone = true; });
    DominoUiMotion::AdvanceForTest(.05f);
    // Reopening mid-exit cancels the exit: no collapse and no OnDone.
    DominoUiMotion::EnterPanel(Panel);
    DominoUiMotion::AdvanceForTest(.5f);
    TestFalse(TEXT("Interrupted exit does not fire OnDone"), bDone);
    TestNotEqual(TEXT("Interrupted exit does not collapse"), Panel->GetVisibility(), ESlateVisibility::Collapsed);

    DominoUiMotion::ExitPanel(Panel, [&bDone]() { bDone = true; });
    DominoUiMotion::AdvanceForTest(.5f);
    TestTrue(TEXT("Exit fires OnDone once finished"), bDone);
    TestEqual(TEXT("Exit collapses"), Panel->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Collapsed widget is left at rest"), Panel->GetRenderOpacity(), 1.f);

    UTextBlock* Coins = Tree->ConstructWidget<UTextBlock>();
    DominoUiMotion::CountUp(Coins, 0, 100, FText::FromString(TEXT("{0}")), .4f);
    DominoUiMotion::AdvanceForTest(1.f);
    TestEqual(TEXT("CountUp lands on the target"), Coins->GetText().ToString(), FString(TEXT("100")));

    DominoUiMotion::SetForceMotionForTest(false);
    DominoUiMotion::EnterPanel(Panel);
    TestEqual(TEXT("Automation without the force flag snaps to the end"), Panel->GetRenderOpacity(), 1.f);
    TestEqual(TEXT("Nothing left running"), DominoUiMotion::ActiveCountForTest(), 0);
    TestEqual(TEXT("OutCubic ends at 1"), DominoUiMotion::Evaluate(DominoUiMotion::EEase::OutCubic, 1.f), 1.f, 1e-4f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoGlassNoLegacyHex, "Dominonline.UI.Glass.NoLegacyHex",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoGlassNoLegacyHex::RunTest(const FString&)
{
    // Screens migrated to the shared tokens must not grow private colours again.
    const FString Dir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source/Dominonline"));
    for (const TCHAR* File : { TEXT("DominoCafeMenu.cpp"), TEXT("DominoUiKit.cpp") })
    {
        FString Source;
        if (!FFileHelper::LoadFileToString(Source, *FPaths::Combine(Dir, File))) { AddWarning(FString::Printf(TEXT("%s not readable"), File)); continue; }
        TestFalse(FString::Printf(TEXT("%s has no old walnut/brass literals"), File),
            Source.Contains(TEXT("\"1C110A\"")) || Source.Contains(TEXT("\"F2CA50\"")) || Source.Contains(TEXT("\"F5DED1\"")) || Source.Contains(TEXT("\"554300\"")));
    }
    return true;
}
#endif
