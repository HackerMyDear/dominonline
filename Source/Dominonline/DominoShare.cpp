#include "DominoShare.h"

#include "DominoTransportProtocol.h"
#include "HAL/PlatformApplicationMisc.h"
#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

FString DominoShare::TableLink(const FString& BaseUrl, const FString& RoomId)
{
    if (!BaseUrl.StartsWith(TEXT("https://")) || BaseUrl.Contains(TEXT("?")) || BaseUrl.Contains(TEXT("#")) ||
        !DominoTransportProtocol::IsValidMatchId(RoomId))
        return FString();
    FString Base = BaseUrl;
    Base.RemoveFromEnd(TEXT("/"));
    return Base + TEXT("/t/") + RoomId;
}

bool DominoShare::ShareText(const FString& Text)
{
    if (Text.IsEmpty()) return false;
#if PLATFORM_ANDROID
    if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
        if (jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID,
            "AndroidThunkJava_DominonlineShareText", "(Ljava/lang/String;)V", false))
        {
            auto JText = FJavaHelper::ToJavaString(Env, Text);
            FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method, *JText);
            return true;
        }
#endif
    FPlatformApplicationMisc::ClipboardCopy(*Text);
    return false;
}
