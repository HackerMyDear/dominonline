// MASTER 10.4 input policy and MASTER 10.5 adaptive mobile exposure regression.
#include "Misc/AutomationTest.h"
#include "CoreGlobals.h"
#include "Misc/ConfigCacheIni.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoPremiumTablePresentation.h"
#include "DominoPlacementWidget.h"
#include "Engine/Scene.h"
#include "Components/PostProcessComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "RenderUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoMaster104InputTest,
	"Dominonline.Master10_4.Input.VirtualJoystickAndTouchPlacement",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoMaster104InputTest::RunTest(const FString&)
{
	const TCHAR* InputSection = TEXT("/Script/Engine.InputSettings");
	bool bShowVirtualJoystick = true;
	TestTrue(TEXT("InputSettings contains bShowVirtualJoystick"),
		GConfig && GConfig->GetBool(InputSection, TEXT("bShowVirtualJoystick"), bShowVirtualJoystick, GInputIni));
	TestFalse(TEXT("Default virtual joystick is disabled"), bShowVirtualJoystick);

	bool bAlwaysShowTouchInterface = true;
	GConfig->GetBool(InputSection, TEXT("bAlwaysShowTouchInterface"), bAlwaysShowTouchInterface, GInputIni);
	TestFalse(TEXT("Touch interface is not forced visible"), bAlwaysShowTouchInterface);

	FString TouchInterface;
	TestTrue(TEXT("InputSettings contains DefaultTouchInterface"),
		GConfig && GConfig->GetString(InputSection, TEXT("DefaultTouchInterface"), TouchInterface, GInputIni));
	TestTrue(TEXT("DefaultTouchInterface is cleared"),
		TouchInterface.IsEmpty() || TouchInterface.Equals(TEXT("None"), ESearchCase::IgnoreCase));

	FDominoPlacementTarget Left;
	Left.Side = 0;
	Left.Center = FVector2D(400.f, 300.f);
	FDominoPlacementTarget Right;
	Right.Side = 1;
	Right.Center = FVector2D(460.f, 300.f);
	const TArray<FDominoPlacementTarget> Targets{Left, Right};
	TestNotNull(TEXT("Touch placement widget class remains available"), UDominoPlacementWidget::StaticClass());
	TestEqual(TEXT("Touch near left target resolves left placement"),
		UDominoPlacementWidget::FindNearestSide(Targets, FVector2D(410.f, 305.f)), 0);
	TestEqual(TEXT("Touch near right target resolves right placement"),
		UDominoPlacementWidget::FindNearestSide(Targets, FVector2D(450.f, 300.f)), 1);
	TestEqual(TEXT("Touch outside placement targets is ignored"),
		UDominoPlacementWidget::FindNearestSide(Targets, FVector2D(800.f, 300.f)), INDEX_NONE);

	UDominoPlacementWidget* Widget = NewObject<UDominoPlacementWidget>(GetTransientPackage());
	Widget->SetTargets(Targets);
	TestEqual(TEXT("Touch targets expose both legal placement sides"), Widget->GetAvailableSides().Num(), 2);
	FVector2D Destination;
	TestTrue(TEXT("Touch placement publishes a left destination center"), Widget->GetDestinationCenter(0, Destination));
	TestTrue(TEXT("Left destination center is stable"), Destination.Equals(Left.Center));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoMaster104ExposureTest,
	"Dominonline.Master10_4.Visual.MobileAdaptiveExposure",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoMaster104ExposureTest::RunTest(const FString&)
{
	UWorld* World = NewObject<UWorld>(GetTransientPackage(), TEXT("Master10_4_ExposureWorld"));
	World->InitializeNewWorld(UWorld::InitializationValues()
		.AllowAudioPlayback(false)
		.CreatePhysicsScene(false)
		.RequiresHitProxies(false)
		.CreateNavigation(false)
		.CreateAISystem(false)
		.ShouldSimulatePhysics(false)
		.SetTransactional(false));
	ADominoCafeEnvironmentV2* Environment = World->SpawnActor<ADominoCafeEnvironmentV2>();
	TestNotNull(TEXT("Cafe environment creates a post-process volume"), Environment);
	if (Environment && Environment->CafeExposure)
	{
		// Exercise the runtime ES3_1 selection even in the desktop test process.
		const ERHIFeatureLevel::Type OriginalFeatureLevel = World->GetFeatureLevel();
		World->SetFeatureLevel(ERHIFeatureLevel::ES3_1);
		TestEqual(TEXT("ES3_1 preview automatically selects the Android point-fill path"),
			Environment->GetPremiumLightingQuality(), 0);
		TArray<UPointLightComponent*> Lights;
		Environment->GetComponents(Lights);
		UPointLightComponent* MobileFill = nullptr;
		UPointLightComponent* MobileSeated = nullptr;
		UPointLightComponent* MobileLeftWrap = nullptr;
		UPointLightComponent* MobileRightWrap = nullptr;
		UPointLightComponent* MobileRear = nullptr;
		for (UPointLightComponent* Light : Lights)
		{
			if (Light->GetFName() == FName(TEXT("MobileTableFill"))) MobileFill = Light;
			else if (Light->GetFName() == FName(TEXT("MobileSeatedFill"))) MobileSeated = Light;
			else if (Light->GetFName() == FName(TEXT("MobileLeftWrapFill"))) MobileLeftWrap = Light;
			else if (Light->GetFName() == FName(TEXT("MobileRightWrapFill"))) MobileRightWrap = Light;
			else if (Light->GetFName() == FName(TEXT("MobileRearFill"))) MobileRear = Light;
		}
		TestNotNull(TEXT("Mobile table point fill exists independently of unsupported rect lights"), MobileFill);
		TestNotNull(TEXT("Mobile camera-side seated fill exists to soften facial contrast"), MobileSeated);
		TestNotNull(TEXT("Mobile left lateral bounce fill exists to lift outer face shadows"), MobileLeftWrap);
		TestNotNull(TEXT("Mobile right lateral bounce fill exists to lift outer face shadows"), MobileRightWrap);
		TestNotNull(TEXT("Mobile rear cafe fill exists to balance room depth"), MobileRear);
		const IConsoleVariable* ExtendedRange = IConsoleManager::Get().FindConsoleVariable(
			TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
		const bool bExtendedRange = ExtendedRange && ExtendedRange->GetInt() != 0;
		const IConsoleVariable* Lens = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptation.LensAttenuation"));
		const float LuminanceMax = .78f / FMath::Max(Lens ? Lens->GetFloat() : .78f, .01f);
		for (bool bMenu : {true, false})
		{
			// Simulate an old placed actor's serialized settings before transition.
			FPostProcessSettings& Settings = Environment->CafeExposure->Settings;
			Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
			Settings.AutoExposureMinBrightness = Settings.AutoExposureMaxBrightness = 1.f;
			Settings.AutoExposureBias = 0.f;
			if (MobileFill) MobileFill->SetIntensity(1.f);
			Environment->SetFrontEndPresentation(bMenu);
			TestTrue(TEXT("Auto exposure method override is enabled"), Settings.bOverride_AutoExposureMethod);
			TestEqual(TEXT("Menu and gameplay restore ES3_1 HDR Histogram metering"),
				Settings.AutoExposureMethod, EAutoExposureMethod::AEM_Histogram);
			TestTrue(TEXT("Mid-to-bright metering percentiles override dark-scene defaults"),
				Settings.bOverride_AutoExposureLowPercent && Settings.bOverride_AutoExposureHighPercent);
			TestTrue(TEXT("Histogram meters calibrated cafe percentiles without blowing out faces or ivory"),
				FMath::IsNearlyEqual(Settings.AutoExposureLowPercent, DominoPremiumTablePresentation::ExposureHistogramLowPercent)
				&& FMath::IsNearlyEqual(Settings.AutoExposureHighPercent, DominoPremiumTablePresentation::ExposureHistogramHighPercent));
			TestTrue(TEXT("Minimum and maximum exposure limit overrides are enabled"),
				Settings.bOverride_AutoExposureMinBrightness && Settings.bOverride_AutoExposureMaxBrightness);
			TestTrue(TEXT("Exposure bounds remain adaptive rather than a rigid lock"),
				Settings.AutoExposureMinBrightness < Settings.AutoExposureMaxBrightness);
			const float MinLuminance = bExtendedRange
				? EV100ToLuminance(LuminanceMax, Settings.AutoExposureMinBrightness) : Settings.AutoExposureMinBrightness;
			const float MaxLuminance = bExtendedRange
				? EV100ToLuminance(LuminanceMax, Settings.AutoExposureMaxBrightness) : Settings.AutoExposureMaxBrightness;
			TestTrue(TEXT("Resolved minimum brightness matches calibrated floor with or without extended EV100 range"),
				FMath::IsNearlyEqual(MinLuminance, DominoPremiumTablePresentation::ExposureMinLuminance, .0001f));
			TestTrue(TEXT("Resolved maximum brightness provides highlight headroom with or without extended EV100 range"),
				FMath::IsNearlyEqual(MaxLuminance, DominoPremiumTablePresentation::ExposureMaxLuminance, .001f));
			TestTrue(TEXT("Mobile exposure compensation matches calibrated balanced bias"),
				FMath::IsNearlyEqual(Settings.AutoExposureBias, DominoPremiumTablePresentation::MobileExposureBias));
			TestTrue(TEXT("Physical camera exposure cannot restore the old Manual-camera black output"),
				Settings.bOverride_AutoExposureApplyPhysicalCameraExposure && !Settings.AutoExposureApplyPhysicalCameraExposure);
			if (MobileFill)
			{
				TestTrue(TEXT("Mobile point fill is visible after menu and gameplay transitions"), MobileFill->IsVisible());
				TestEqual(TEXT("Mobile point fill uses explicit lumens"), MobileFill->IntensityUnits, ELightUnits::Lumens);
				TestTrue(TEXT("Mobile table key uses calibrated non-clipping flux"),
					FMath::IsNearlyEqual(MobileFill->Intensity, DominoPremiumTablePresentation::MobileTableFillLumens, 1.f));
				TestTrue(TEXT("Mobile point fill uses physical inverse-square attenuation"), MobileFill->bUseInverseSquaredFalloff);
				TestEqual(TEXT("Mobile point fill is movable for runtime rendering"), MobileFill->GetMobility(), EComponentMobility::Movable);
				TestTrue(TEXT("Physical table fill stays elevated and slightly camera-biased for balanced face key"),
					MobileFill->GetRelativeLocation().Z >= 260.f && MobileFill->GetRelativeLocation().X < 0.f);
			}
			for (UPointLightComponent* WrapLight : {MobileSeated, MobileLeftWrap, MobileRightWrap, MobileRear})
			{
				if (!WrapLight) continue;
				TestTrue(TEXT("Mobile fill light is visible in ES3_1"), WrapLight->IsVisible());
				TestEqual(TEXT("Mobile fill light uses explicit lumens"), WrapLight->IntensityUnits, ELightUnits::Lumens);
				TestTrue(TEXT("Mobile fill light uses inverse-square falloff"), WrapLight->bUseInverseSquaredFalloff);
				TestFalse(TEXT("Mobile fill light casts no dynamic shadows"), WrapLight->CastShadows);
			}
			for (UPointLightComponent* Light : Lights)
			{
				const FString Name = Light->GetName();
				if (Name == TEXT("NicheLight") || Name.StartsWith(TEXT("Bg")) || Name.StartsWith(TEXT("PremiumSconceGlow")))
				{
					TestTrue(TEXT("Mobile background practicals and sconces are visible for warm cafe atmosphere"), Light->IsVisible());
					TestEqual(TEXT("Every active mobile practical uses explicit physical lumens"), Light->IntensityUnits, ELightUnits::Lumens);
					TestTrue(TEXT("Mobile background practical flux is balanced in warm physical lumens"),
						Light->Intensity >= 50.f && Light->Intensity <= 250.f);
				}
			}
		}
		World->SetFeatureLevel(OriginalFeatureLevel);
		Environment->SetFrontEndPresentation(false);
		if (Environment->GetPremiumLightingQuality() > 0)
			for (UPointLightComponent* Light : Lights)
			{
				const FString Name = Light->GetName();
				if (Name == TEXT("NicheLight") || Name.StartsWith(TEXT("Bg")) || Name.StartsWith(TEXT("PremiumSconceGlow")))
					TestEqual(TEXT("Switching back to desktop restores original background light units"), Light->IntensityUnits, ELightUnits::Unitless);
				if (Name == TEXT("MobileSeatedFill") || Name == TEXT("MobileLeftWrapFill")
					|| Name == TEXT("MobileRightWrapFill") || Name == TEXT("MobileRearFill"))
					TestFalse(TEXT("Switching back to desktop hides mobile-only wrap fills"), Light->IsVisible());
			}
	}
	World->CleanupWorld();
	return true;
}

#endif
