#pragma once

#include "CoreMinimal.h"

/** Table invite links ("Dəvət linki"): https://<worker>/t/<room id> opens the app at that table. */
namespace DominoShare
{
    /** Empty when the base URL or room id is not safe. */
    DOMINONLINE_API FString TableLink(const FString& BaseUrl, const FString& RoomId);
    /** Android: system share sheet (WhatsApp, Telegram...). Elsewhere: clipboard. Returns true when the sheet opened. */
    DOMINONLINE_API bool ShareText(const FString& Text);
}
