#pragma once
#include "CoreMinimal.h"

/** Central bilingual UI catalogue backed by Unreal polyglot localization.
 * Translate authored text before substituting usernames or other player input. */
namespace DominoText
{
    DOMINONLINE_API void Initialize(const FString& PreferencePath);
    DOMINONLINE_API bool SetLanguage(const FString& Language, const FString& PreferencePath);
    DOMINONLINE_API FString GetLanguage();
    DOMINONLINE_API FText Text(const FString& Authored);
    DOMINONLINE_API FString String(const FString& Authored);
    DOMINONLINE_API bool HasTranslation(const FString& Authored);
    DOMINONLINE_API FString OrderedFormat(const FString& PrintfTemplate);
    DOMINONLINE_API FString FormatLive(const FString& Authored, const FStringFormatOrderedArguments& Arguments);
    template<typename... Types> FString Format(const FString& Authored, Types... Args)
    {
        return FormatLive(Authored,FStringFormatOrderedArguments{FStringFormatArg(Args)...});
    }
}
