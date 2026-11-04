#include "DominoMatchOptions.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* MatchOptionsSection = TEXT("Dominonline.MatchOptions");
}

int32 DominoMatchOptions::LoadSetTarget(const FString& Path)
{
	int32 Target = StandardSetTarget;
	if (GConfig && !Path.IsEmpty()) GConfig->GetInt(MatchOptionsSection, TEXT("SetTarget"), Target, Path);
	return Target == QuickSetTarget ? QuickSetTarget : StandardSetTarget;
}

void DominoMatchOptions::SaveSetTarget(int32 Target, const FString& Path)
{
	if (!GConfig || Path.IsEmpty()) return;
	GConfig->SetInt(MatchOptionsSection, TEXT("SetTarget"), Target == QuickSetTarget ? QuickSetTarget : StandardSetTarget, Path);
	GConfig->Flush(false, Path);
}

bool DominoMatchOptions::LoadBlitz(const FString& Path)
{
	bool bEnabled = false;
	if (GConfig && !Path.IsEmpty()) GConfig->GetBool(MatchOptionsSection, TEXT("Blitz"), bEnabled, Path);
	return bEnabled;
}

void DominoMatchOptions::SaveBlitz(bool bEnabled, const FString& Path)
{
	if (!GConfig || Path.IsEmpty()) return;
	GConfig->SetBool(MatchOptionsSection, TEXT("Blitz"), bEnabled, Path);
	GConfig->Flush(false, Path);
}
