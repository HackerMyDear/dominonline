#include "DominoOnboarding.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* OnboardingSection = TEXT("Dominonline.Onboarding");
}

EDominoCoachStep DominoOnboarding::Next(EDominoCoachStep Step, const FDominoCoachInput& Input)
{
	if (Step == EDominoCoachStep::Finished || !Input.bEligible) return Step;
	switch (Step)
	{
	case EDominoCoachStep::None:
		return Input.bMyMove ? EDominoCoachStep::ChooseTile : Step;
	case EDominoCoachStep::ChooseTile:
		return Input.bTileSelected ? EDominoCoachStep::PlaceTile : Step;
	case EDominoCoachStep::PlaceTile:
		// Placing clears the selection too, so the landed tile is checked first.
		if (Input.bPlacedOwnTile) return EDominoCoachStep::WellDone;
		return Input.bTileSelected ? Step : EDominoCoachStep::ChooseTile;
	case EDominoCoachStep::WellDone:
		return Input.SecondsInStep >= WellDoneSeconds ? EDominoCoachStep::Finished : Step;
	default:
		return Step;
	}
}

bool DominoOnboarding::IsVisible(EDominoCoachStep Step, const FDominoCoachInput& Input)
{
	if (!Input.bEligible) return false;
	if (Step == EDominoCoachStep::WellDone) return true;
	return (Step == EDominoCoachStep::ChooseTile || Step == EDominoCoachStep::PlaceTile) && Input.bMyMove;
}

const TCHAR* DominoOnboarding::Message(EDominoCoachStep Step)
{
	switch (Step)
	{
	case EDominoCoachStep::ChooseTile: return TEXT("Your turn. Bright tiles fit the table: tap one.");
	case EDominoCoachStep::PlaceTile: return TEXT("Now tap the glowing spot on the table.");
	case EDominoCoachStep::WellDone: return TEXT("Well played! With no matching tile the game passes for you. Empty your hand first to score.");
	default: return TEXT("");
	}
}

bool DominoOnboarding::IsDone(const FString& Path)
{
	bool bDone = false;
	if (GConfig && !Path.IsEmpty()) GConfig->GetBool(OnboardingSection, TEXT("Done"), bDone, Path);
	return bDone;
}

void DominoOnboarding::MarkDone(const FString& Path)
{
	if (!GConfig || Path.IsEmpty()) return;
	GConfig->SetBool(OnboardingSection, TEXT("Done"), true, Path);
	GConfig->Flush(false, Path);
}
