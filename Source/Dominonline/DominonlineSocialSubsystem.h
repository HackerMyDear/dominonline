#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineSocialSubsystem.generated.h"

/** Friends list, room invites and table gifts. Codex owns this file (CODEX_SOCIAL_PROMPT.md). */
UCLASS()
class DOMINONLINE_API UDominonlineSocialSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	/** Opens the friends sheet. Called from the main menu FRIENDS panel ("Dostlarım"). */
	UFUNCTION(BlueprintCallable) void ShowFriends();
};
