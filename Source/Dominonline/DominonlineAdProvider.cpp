#include "DominonlineAdProvider.h"
#include "Async/Async.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

namespace
{
	/** Windows, the editor and any platform without an ad SDK. */
	class FUnsupportedAdProvider final : public IDominonlineAdProvider
	{
	public:
		virtual bool IsSupported() const override { return false; }
		virtual void Start(const FDominonlineAdUnits&) override {}
		virtual void LoadRewarded() override {}
		virtual void ShowRewarded(const FString&, const FString&) override {}
		virtual void LoadInterstitial() override {}
		virtual void ShowInterstitial() override {}
		virtual bool IsPrivacyOptionsRequired() const override { return false; }
		virtual void ShowPrivacyOptions() override {}
	};

#if PLATFORM_ANDROID
	class FAndroidAdProvider;
	/** Game-thread only: the JNI callback hops to the game thread before reading it. */
	TWeakPtr<FAndroidAdProvider> GActiveAndroidAdProvider;

	/** AdMob through the Java methods in DominonlineAds_Android.xml. */
	class FAndroidAdProvider final : public IDominonlineAdProvider, public TSharedFromThis<FAndroidAdProvider>
	{
	public:
		virtual bool IsSupported() const override { return true; }
		virtual void Start(const FDominonlineAdUnits& Units) override
		{
			GActiveAndroidAdProvider = AsShared();
			CallVoid("AndroidThunkJava_DominonlineAdsStart", Units.Rewarded, Units.Interstitial);
		}
		virtual void LoadRewarded() override { CallVoid("AndroidThunkJava_DominonlineAdsLoadRewarded"); }
		virtual void ShowRewarded(const FString& UserId, const FString& CustomData) override
		{
			CallVoid("AndroidThunkJava_DominonlineAdsShowRewarded", UserId, CustomData);
		}
		virtual void LoadInterstitial() override { CallVoid("AndroidThunkJava_DominonlineAdsLoadInterstitial"); }
		virtual void ShowInterstitial() override { CallVoid("AndroidThunkJava_DominonlineAdsShowInterstitial"); }
		virtual bool IsPrivacyOptionsRequired() const override
		{
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env) return false;
			jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_DominonlineAdsPrivacyRequired", "()Z", true);
			return Method && FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, Method);
		}
		virtual void ShowPrivacyOptions() override { CallVoid("AndroidThunkJava_DominonlineAdsShowPrivacy"); }

	private:
		static void CallVoid(const char* Name)
		{
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env) return;
			if (jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, Name, "()V", true))
				FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method);
		}
		static void CallVoid(const char* Name, const FString& First, const FString& Second)
		{
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env) return;
			jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, Name, "(Ljava/lang/String;Ljava/lang/String;)V", true);
			if (!Method) return;
			jstring A = Env->NewStringUTF(TCHAR_TO_UTF8(*First));
			jstring B = Env->NewStringUTF(TCHAR_TO_UTF8(*Second));
			FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method, A, B);
			Env->DeleteLocalRef(A);
			Env->DeleteLocalRef(B);
		}
	};
#endif
}

#if PLATFORM_ANDROID
// Called on the Android UI thread by GameActivity.nativeDominonlineAdEvent.
JNI_METHOD void Java_com_epicgames_unreal_GameActivity_nativeDominonlineAdEvent(JNIEnv*, jobject, jint Kind)
{
	if (Kind < 0 || Kind > static_cast<jint>(EDominonlineAdEvent::InterstitialShowFailed)) return;
	const EDominonlineAdEvent Event = static_cast<EDominonlineAdEvent>(Kind);
	AsyncTask(ENamedThreads::GameThread, [Event]()
	{
		if (const TSharedPtr<FAndroidAdProvider> Provider = GActiveAndroidAdProvider.Pin())
			if (Provider->OnEvent) Provider->OnEvent(Event);
	});
}
#endif

TSharedRef<IDominonlineAdProvider> DominonlineAdProvider::MakePlatformProvider()
{
#if PLATFORM_ANDROID
	return MakeShared<FAndroidAdProvider>();
#else
	return MakeShared<FUnsupportedAdProvider>();
#endif
}
