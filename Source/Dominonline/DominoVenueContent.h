// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/IHttpRequest.h"

/** Install state of one venue. The classic café is always BuiltIn. */
enum class EDominoVenueInstall : uint8
{
	BuiltIn,      // ships in the base game (classic café; every venue in the editor)
	Unavailable,  // no download server configured or the catalog does not offer it
	NotInstalled, // offered by the catalog, not on this device
	Downloading,
	Installed,    // downloaded, verified and mounted
	Failed,       // last download or mount failed; the classic café stays
};

DOMINONLINE_API const TCHAR* LexToString(EDominoVenueInstall State);

/**
 * Optional venue content. Each venue is a separate pak chunk (101-103) that never ships in the base
 * build. It is downloaded on request from <BaseUrl>/<Platform>/venues.json, verified (size + SHA-1),
 * mounted, and can be removed again. Nothing here can block the game: every failure leaves the
 * classic café selected and playable.
 */
class DOMINONLINE_API FDominoVenueContent
{
public:
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnChanged, FName /*VenueId*/, EDominoVenueInstall /*State*/, float /*Progress01*/);

	struct FConfig
	{
		FString BaseUrl;        // e.g. https://cdn.example.com/venues ; empty = downloads unavailable
		FString Platform;       // folder under BaseUrl, e.g. Windows / Android_ASTC
		FString InstallDir;     // where paks are stored on the device
		FString BuildVersion;   // catalog "build" must match, so paks always fit the installed base cook
		bool bRequireDownload = true; // false in the editor: venues are plain content there
		float ActivityTimeoutSeconds = 20.f;
		/** Frames to wait after removal before unmounting, so the renderer releases the venue first. 0 = immediately. */
		int32 RemovalDelayFrames = 8;
		TFunction<bool(const FString& PakPath)> Mount;
		TFunction<bool(const FString& PakPath)> Unmount;
		/** True when the venue's chunk shipped inside the base package (full test APK): it is BuiltIn, never downloaded or removed. */
		TFunction<bool(FName VenueId)> IsBundled;
	};

	/** Shared instance configured from [Dominonline.Venues] and -VenueContentUrl=; mounts installed venues on first use. */
	static FDominoVenueContent& Get();
#if WITH_DEV_AUTOMATION_TESTS
	/** Replaces the shared instance (tests). Pass null to restore the default lazily. */
	static void OverrideForTest(TSharedPtr<FDominoVenueContent> Instance);
	/** Parses a catalog JSON and updates venue states synchronously (tests). */
	bool ApplyCatalogJsonForTest(const FString& Json);
#endif

	explicit FDominoVenueContent(FConfig InConfig);
	~FDominoVenueContent();

	/** Mounts venues installed earlier and cleans up half-removed folders. Called once by Get(). */
	void Initialize();

	/** Fetches the catalog. Done(false) when offline / not configured; never throws or blocks. */
	void RefreshCatalog(TFunction<void(bool bOk)> Done = nullptr);
	bool IsCatalogReady() const { return bCatalogReady; }

	EDominoVenueInstall GetState(FName VenueId) const;
	/** True for BuiltIn and Installed venues: they can be selected and shown. */
	bool IsVenueInstalled(FName VenueId) const;
	/** Total download size from the catalog, or -1 when unknown. */
	int64 GetDownloadSizeBytes(FName VenueId) const;
	/** 0..1 while downloading, 1 when installed. */
	float GetProgress(FName VenueId) const;
	FString GetLastError(FName VenueId) const;

	/** Starts (or joins) a download; fetches the catalog first if needed. False if it cannot start. */
	bool RequestVenueDownload(FName VenueId);
	/** Cancels a running download. */
	void CancelDownload(FName VenueId);
	/** Deletes an installed venue. If it is selected, the classic café is selected first. */
	bool RemoveVenue(FName VenueId, UWorld* World = nullptr);
	/** True while a removed venue still waits to be unmounted and deleted (a few frames). */
	bool IsRemovalPending(FName VenueId) const;

	FOnChanged OnChanged;

	const FConfig& GetConfig() const { return Config; }

private:
	struct FFile { FString Name; int64 Size = 0; FString Sha1; FString Sha256; };
	struct FOffer { int32 Chunk = 0; TArray<FFile> Files; int64 TotalSize() const; };
	struct FVenue
	{
		EDominoVenueInstall State = EDominoVenueInstall::Unavailable;
		float Progress = 0.f;
		FString Error;
		TArray<FString> MountedPaks;
		int32 FileIndex = 0;
		int64 DoneBytes = 0;
		FHttpRequestPtr Request;
		TSharedPtr<FArchive> Writer;
	};

	FConfig Config;
	bool bInitialized = false;
	bool bCatalogReady = false;
	bool bCatalogLoading = false;
	TMap<FName, FOffer> Offers;
	TMap<FName, FVenue> Venues;
	TArray<TFunction<void(bool)>> CatalogWaiters;
	TArray<FName> DownloadAfterCatalog;
	TSet<FName> PendingRemoval;
	TSharedRef<bool> Alive = MakeShared<bool>(true);

	FString VenueDir(FName VenueId) const;
	FString MarkerPath(FName VenueId) const;
	void SetState(FName VenueId, EDominoVenueInstall State, float Progress, const FString& Error = FString());
	void FinishCatalog(bool bOk);
	bool ParseCatalog(const FString& Json);
	void StartFile(FName VenueId);
	void OnFileDone(FName VenueId, bool bOk, int32 HttpCode);
	void Fail(FName VenueId, const FString& Error);
	bool MountVenue(FName VenueId, const TArray<FString>& FileNames);
	void UnmountVenue(FName VenueId);
	void FinishRemoval(FName VenueId);
	static FString Sha1OfFile(const FString& Path);
	static FString Sha256OfFile(const FString& Path);
};
