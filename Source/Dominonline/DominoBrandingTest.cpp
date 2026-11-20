#include "DominoBranding.h"
#include "DominoText.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBrandFadeTest,"Dominonline.Branding.FadeLifecycle",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoBrandFadeTest::RunTest(const FString&)
{
    FDominoBrandFade Fade;Fade.Begin(10);
    TestEqual(TEXT("Fade begins transparent"),Fade.Opacity(10),0.f);
    TestTrue(TEXT("Fade in is smooth"),Fade.Opacity(10.06)>0 && Fade.Opacity(10.06)<1);
    TestEqual(TEXT("Pending destination stays covered indefinitely"),Fade.Opacity(600),1.f);
    TestFalse(TEXT("A timer alone never dismisses an unready destination"),Fade.Finished(600));
    Fade.DestinationReady(600);TestEqual(TEXT("Ready starts from opaque hold"),Fade.Opacity(600),1.f);
    TestTrue(TEXT("Fade out is smooth"),Fade.Opacity(600.09)>0 && Fade.Opacity(600.09)<1);
    TestTrue(TEXT("Ready destination completes promptly"),Fade.Finished(600.2));
    Fade.Begin(700);TestFalse(TEXT("New transition does not inherit the previous ready signal"),Fade.Finished(700.3));
    Fade.DestinationReady(700);TestTrue(TEXT("Instant readiness still permits the short fade-in"),Fade.Opacity(700.06)>0 && Fade.Opacity(700.06)<1);
    Fade.Cancel();TestFalse(TEXT("Failure/cancel releases input blocker"),Fade.Active);TestEqual(TEXT("Cancelled overlay is invisible"),Fade.Opacity(800),0.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBrandVideoFadeTest,"Dominonline.Branding.VideoFade",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoBrandVideoFadeTest::RunTest(const FString&)
{
    FDominoBrandVideoFade Video;
    TestFalse(TEXT("No playing video means the logo screen stays"),Video.IsReady());
    TestEqual(TEXT("A missing video is fully transparent"),Video.Opacity(10),0.f);
    Video.MarkReady(10);
    TestTrue(TEXT("Video becomes ready once a frame is playing"),Video.IsReady());
    TestEqual(TEXT("Video starts transparent"),Video.Opacity(10),0.f);
    TestTrue(TEXT("Video fades in smoothly"),Video.Opacity(10.12)>0 && Video.Opacity(10.12)<1);
    TestEqual(TEXT("Video ends fully visible"),Video.Opacity(11),1.f);
    Video.MarkReady(50);
    TestEqual(TEXT("A loop restart never re-triggers the fade"),Video.Opacity(51),1.f);
    Video.Reset();
    TestFalse(TEXT("A new transition starts from the logo again"),Video.IsReady());
    TestEqual(TEXT("Reset video is transparent"),Video.Opacity(60),0.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBrandAssetTest,"Dominonline.Branding.AssetAndLocalization",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoBrandAssetTest::RunTest(const FString&)
{
    auto* Logo=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/V2/Branding/T_Official_Dominonline.T_Official_Dominonline"));
    if(!TestNotNull(TEXT("Exact supplied official logo derivative exists"),Logo))return false;
#if WITH_EDITORONLY_DATA
    TestEqual(TEXT("Logo is square and maintains supplied proportions"),Logo->Source.GetSizeX(),Logo->Source.GetSizeY());
    TestEqual(TEXT("Optimized UI source size (also valid under NullRHI)"),int32(Logo->Source.GetSizeX()),1024);
    TestFalse(TEXT("Logo alpha is not stripped"),bool(Logo->CompressionNoAlpha));
#else
    if(Logo->GetSizeX()>0)TestEqual(TEXT("Runtime logo preserves aspect ratio"),Logo->GetSizeX(),Logo->GetSizeY());
#endif
    TestEqual(TEXT("UI texture group"),int32(Logo->LODGroup),int32(TEXTUREGROUP_UI));
    TestEqual(TEXT("Bilinear UI filtering"),int32(Logo->Filter),int32(TF_Bilinear));
    for(const auto* Caption:{TEXT("Loading…"),TEXT("Opening your table…"),TEXT("Returning to main menu…"),TEXT("Cancel loading and return to menu")})
        TestTrue(TEXT("Transition captions use bilingual catalogue"),DominoText::HasTranslation(Caption));
    auto* GlobalLogo=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/V2/Branding/T_Official_Dominonline_Global.T_Official_Dominonline_Global"));
    if(TestNotNull(TEXT("Global official logo derivative exists"),GlobalLogo))
    {
#if WITH_EDITORONLY_DATA
        TestEqual(TEXT("Global logo is square"),GlobalLogo->Source.GetSizeX(),GlobalLogo->Source.GetSizeY());
        TestEqual(TEXT("Global logo UI source size"),int32(GlobalLogo->Source.GetSizeX()),1024);
        TestFalse(TEXT("Global logo alpha is not stripped"),bool(GlobalLogo->CompressionNoAlpha));
#else
        if(GlobalLogo->GetSizeX()>0)TestEqual(TEXT("Runtime global logo preserves aspect ratio"),GlobalLogo->GetSizeX(),GlobalLogo->GetSizeY());
#endif
        TestEqual(TEXT("Global logo UI texture group"),int32(GlobalLogo->LODGroup),int32(TEXTUREGROUP_UI));
        TestEqual(TEXT("Global logo bilinear UI filtering"),int32(GlobalLogo->Filter),int32(TF_Bilinear));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBrandRegionTest,"Dominonline.Branding.ServerRegionSelection",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoBrandRegionTest::RunTest(const FString&)
{
    TestEqual(TEXT("Explicit az brand uses Azerbaijan logo"),
        UDominoBrandTransitionSubsystem::ResolveRegionFromServerResponse(TEXT("az"),TEXT(""),TEXT("")),
        EDominoBrandRegion::Azerbaijan);
    TestEqual(TEXT("Explicit global brand uses Global logo"),
        UDominoBrandTransitionSubsystem::ResolveRegionFromServerResponse(TEXT("global"),TEXT("AZ"),TEXT("GYD")),
        EDominoBrandRegion::Global);
    TestEqual(TEXT("Baku Cloudflare colo GYD uses Azerbaijan logo"),
        UDominoBrandTransitionSubsystem::ResolveRegionFromServerResponse(TEXT(""),TEXT(""),TEXT("GYD")),
        EDominoBrandRegion::Azerbaijan);
    TestEqual(TEXT("AZ country uses Azerbaijan logo"),
        UDominoBrandTransitionSubsystem::ResolveRegionFromServerResponse(TEXT(""),TEXT("AZ"),TEXT("FRA")),
        EDominoBrandRegion::Azerbaijan);
    TestEqual(TEXT("Non-AZ global server uses Global logo"),
        UDominoBrandTransitionSubsystem::ResolveRegionFromServerResponse(TEXT(""),TEXT("US"),TEXT("IAD")),
        EDominoBrandRegion::Global);
    TestEqual(TEXT("Unknown server defaults to Global logo"),
        UDominoBrandTransitionSubsystem::ResolveRegionFromServerResponse(TEXT(""),TEXT(""),TEXT("")),
        EDominoBrandRegion::Global);
    return true;
}
#endif
