#include "DominoMobilePresentation.h"
#include "Misc/ConfigCacheIni.h"

namespace DominoMobilePresentation
{
    namespace
    {
        constexpr TCHAR CameraSection[] = TEXT("Dominonline.CameraControls");
    }

    EDominoGameplayOrientation LoadPreference(const FString& IniPath)
    {
        FString Value;
        if (GConfig && !IniPath.IsEmpty())
            GConfig->GetString(TEXT("Dominonline.MobilePresentation"), TEXT("GameplayOrientation"), Value, IniPath);
        return Value == TEXT("Portrait") ? EDominoGameplayOrientation::Portrait : EDominoGameplayOrientation::Landscape;
    }

    void SavePreference(EDominoGameplayOrientation Orientation, const FString& IniPath)
    {
        if (!GConfig || IniPath.IsEmpty()) return;
        GConfig->SetString(TEXT("Dominonline.MobilePresentation"), TEXT("GameplayOrientation"),
            Orientation == EDominoGameplayOrientation::Portrait ? TEXT("Portrait") : TEXT("Landscape"), IniPath);
        GConfig->Flush(false, IniPath);
    }

    FDominoCameraControlPreference LoadCameraControlPreference(const FString& IniPath)
    {
        FDominoCameraControlPreference Result;
        if (!GConfig || IniPath.IsEmpty()) return Result;
        // A new key: earlier builds saved the old always-on default, which must not opt players in.
        GConfig->GetBool(CameraSection, TEXT("GyroscopeOptIn"), Result.bGyroscopeEnabled, IniPath);
        GConfig->GetFloat(CameraSection, TEXT("GyroscopeSensitivity"), Result.GyroscopeSensitivity, IniPath);
        GConfig->GetFloat(CameraSection, TEXT("TouchSensitivity"), Result.TouchSensitivity, IniPath);
        Result.GyroscopeSensitivity = FMath::Clamp(Result.GyroscopeSensitivity, 0.25f, 1.5f);
        Result.TouchSensitivity = FMath::Clamp(Result.TouchSensitivity, 0.35f, 1.5f);
        return Result;
    }

    void SaveCameraControlPreference(const FDominoCameraControlPreference& Preference, const FString& IniPath)
    {
        if (!GConfig || IniPath.IsEmpty()) return;
        GConfig->SetBool(CameraSection, TEXT("GyroscopeOptIn"), Preference.bGyroscopeEnabled, IniPath);
        GConfig->SetFloat(CameraSection, TEXT("GyroscopeSensitivity"),
            FMath::Clamp(Preference.GyroscopeSensitivity, 0.25f, 1.5f), IniPath);
        GConfig->SetFloat(CameraSection, TEXT("TouchSensitivity"),
            FMath::Clamp(Preference.TouchSensitivity, 0.35f, 1.5f), IniPath);
        GConfig->Flush(false, IniPath);
    }

    float HorizontalTiltRadians(const FVector& Tilt, bool bPortrait, bool bLandscapeRight)
    {
        // Android's unified motion space moves device yaw to Z in portrait and
        // keeps it on Y in landscape. Compensate for the right-landscape sign.
        return bPortrait ? -Tilt.Z : (bLandscapeRight ? -Tilt.Y : Tilt.Y);
    }

    float ApplyAngularDeadZone(float AngleRadians, float DeadZoneRadians)
    {
        const float Magnitude = FMath::Abs(AngleRadians);
        if (Magnitude <= DeadZoneRadians) return 0.f;
        return FMath::Sign(AngleRadians) * (Magnitude - DeadZoneRadians);
    }
}
