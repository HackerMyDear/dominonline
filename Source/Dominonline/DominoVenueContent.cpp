// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoVenueContent.h"
#include "DominoTelemetry.h"

#include "DominoVenues.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Containers/Ticker.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "RenderingThread.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UObjectGlobals.h"

#include <openssl/sha.h>

namespace
{
TSharedPtr<FDominoVenueContent>& SharedInstance()
{
	static TSharedPtr<FDominoVenueContent> Instance;
	return Instance;
}

FDominoVenueContent::FConfig DefaultConfig()
{
	FDominoVenueContent::FConfig Config;
	if (GConfig) GConfig->GetString(TEXT("Dominonline.Venues"), TEXT("ContentBaseUrl"), Config.BaseUrl, GGameIni);
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("VenueContentUrl="), Config.BaseUrl);
#endif
	Config.BaseUrl.TrimStartAndEndInline();
	Config.BaseUrl.RemoveFromEnd(TEXT("/"));
#if PLATFORM_ANDROID
	Config.Platform = TEXT("Android_ASTC");
#else
	Config.Platform = FPlatformProperties::IniPlatformName();
#endif
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("VenueContentPlatform="), Config.Platform);
#endif
	Config.InstallDir = FPaths::ProjectPersistentDownloadDir() / TEXT("Venues");
	if (GConfig) GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Config.BuildVersion, GGameIni);
	Config.bRequireDownload = FPlatformProperties::RequiresCookedData();
	Config.Mount = [](const FString& Pak) { return FCoreDelegates::MountPak.IsBound() && FCoreDelegates::MountPak.Execute(Pak, 10) != nullptr; };
	Config.Unmount = [](const FString& Pak) { return FCoreDelegates::OnUnmountPak.IsBound() && FCoreDelegates::OnUnmountPak.Execute(Pak); };
	// Chunk ids match Content/Venues/*/PAL_Venue_* labels.
	Config.IsBundled = [Platform = Config.Platform](FName VenueId)
	{
		static const TMap<FName, int32> Chunks = {{TEXT("Atelye"), 101}, {TEXT("GolSahili"), 102}, {TEXT("NarHeyeti"), 103}};
		const int32* Chunk = Chunks.Find(VenueId);
		return Chunk && IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / TEXT("Paks") / FString::Printf(TEXT("pakchunk%d-%s.pak"), *Chunk, *Platform)));
	};
	return Config;
}

bool IsOptionalVenue(FName VenueId)
{
	const DominoVenues::FVenueInfo* Info = DominoVenues::Find(VenueId);
	return Info && Info->MeshPath;
}

bool IsSafeVenueFileName(const FString& Name)
{
	return !Name.IsEmpty()
		&& !Name.Contains(TEXT("/"))
		&& !Name.Contains(TEXT("\\"))
		&& !Name.Contains(TEXT(".."));
}

bool IsHexDigest(const FString& Value, int32 ExpectedLen)
{
	if (Value.Len() != ExpectedLen) return false;
	for (const TCHAR Ch : Value)
	{
		if (!FChar::IsHexDigit(Ch)) return false;
	}
	return true;
}
}

const TCHAR* LexToString(EDominoVenueInstall State)
{
	switch (State)
	{
	case EDominoVenueInstall::BuiltIn: return TEXT("BuiltIn");
	case EDominoVenueInstall::Unavailable: return TEXT("Unavailable");
	case EDominoVenueInstall::NotInstalled: return TEXT("NotInstalled");
	case EDominoVenueInstall::Downloading: return TEXT("Downloading");
	case EDominoVenueInstall::Installed: return TEXT("Installed");
	case EDominoVenueInstall::Failed: return TEXT("Failed");
	}
	return TEXT("Unknown");
}

FDominoVenueContent& FDominoVenueContent::Get()
{
	TSharedPtr<FDominoVenueContent>& Instance = SharedInstance();
	if (!Instance)
	{
		Instance = MakeShared<FDominoVenueContent>(DefaultConfig());
		Instance->Initialize();
	}
	return *Instance;
}

#if WITH_DEV_AUTOMATION_TESTS
void FDominoVenueContent::OverrideForTest(TSharedPtr<FDominoVenueContent> Instance)
{
	SharedInstance() = Instance;
}

bool FDominoVenueContent::ApplyCatalogJsonForTest(const FString& Json)
{
	const bool bOk = ParseCatalog(Json);
	FinishCatalog(bOk);
	return bOk;
}
#endif

FDominoVenueContent::FDominoVenueContent(FConfig InConfig) : Config(MoveTemp(InConfig))
{
	for (const DominoVenues::FVenueInfo& Info : DominoVenues::All())
		if (Info.MeshPath) Venues.Add(Info.Id).State = Config.bRequireDownload ? EDominoVenueInstall::Unavailable : EDominoVenueInstall::BuiltIn;
}

FDominoVenueContent::~FDominoVenueContent()
{
	*Alive = false;
	for (auto& Pair : Venues)
	{
		if (Pair.Value.Request) Pair.Value.Request->CancelRequest();
		Pair.Value.Writer.Reset();
	}
}

int64 FDominoVenueContent::FOffer::TotalSize() const
{
	int64 Total = 0;
	for (const FFile& File : Files) Total += File.Size;
	return Total;
}

FString FDominoVenueContent::VenueDir(FName VenueId) const { return Config.InstallDir / VenueId.ToString(); }
FString FDominoVenueContent::MarkerPath(FName VenueId) const { return VenueDir(VenueId) / TEXT("installed.json"); }

void FDominoVenueContent::Initialize()
{
	if (bInitialized || !Config.bRequireDownload) { bInitialized = true; return; }
	bInitialized = true;
	for (auto& Pair : Venues)
	{
		const FName Id = Pair.Key;
		if (Config.IsBundled && Config.IsBundled(Id))
		{
			Pair.Value.State = EDominoVenueInstall::BuiltIn;
			Pair.Value.Progress = 1.f;
			UE_LOG(LogTemp, Display, TEXT("DOMINO_VENUE_BUNDLED Venue=%s"), *Id.ToString());
			continue;
		}
		FString Json;
		TSharedPtr<FJsonObject> Marker;
		const bool bMarkerFileRead = FFileHelper::LoadFileToString(Json, *MarkerPath(Id));
		const bool bHasMarker = bMarkerFileRead
			&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Marker) && Marker.IsValid();
		TArray<FString> Names;
		FString MarkerBuild;
		const TArray<TSharedPtr<FJsonValue>>* MarkerFiles = nullptr;
		bool bComplete = bHasMarker
			&& Marker->TryGetStringField(TEXT("build"), MarkerBuild)
			&& MarkerBuild == Config.BuildVersion
			&& Marker->TryGetArrayField(TEXT("files"), MarkerFiles)
			&& MarkerFiles != nullptr
			&& !MarkerFiles->IsEmpty();
		if (bComplete)
		{
			for (const TSharedPtr<FJsonValue>& Value : *MarkerFiles)
			{
				const TSharedPtr<FJsonObject>* FileObj = nullptr;
				FString Name;
				FString Sha256;
				FString Sha1;
				double SizeNum = 0.0;
				double MTimeNum = 0.0;
				if (!Value.IsValid() || !Value->TryGetObject(FileObj) || !FileObj || !FileObj->IsValid()
					|| !(*FileObj)->TryGetStringField(TEXT("name"), Name)
					|| !IsSafeVenueFileName(Name)
					|| !(*FileObj)->TryGetNumberField(TEXT("size"), SizeNum)
					|| !FMath::IsFinite(SizeNum) || SizeNum <= 0.0)
				{
					bComplete = false;
					break;
				}
				(*FileObj)->TryGetStringField(TEXT("sha256"), Sha256);
				(*FileObj)->TryGetStringField(TEXT("sha1"), Sha1);
				const bool bHasValidSha256 = IsHexDigest(Sha256, 64);
				const bool bHasValidSha1 = IsHexDigest(Sha1, 40);
				if ((!Sha256.IsEmpty() && !bHasValidSha256) || (!Sha1.IsEmpty() && !bHasValidSha1) || (!bHasValidSha256 && !bHasValidSha1))
				{
					bComplete = false;
					break;
				}
				const FString FilePath = VenueDir(Id) / Name;
				if (IFileManager::Get().FileSize(*FilePath) != static_cast<int64>(SizeNum))
				{
					bComplete = false;
					break;
				}
				const bool bHasMTime = (*FileObj)->TryGetNumberField(TEXT("mtime"), MTimeNum) && FMath::IsFinite(MTimeNum);
				const int64 ActualMTime = IFileManager::Get().GetTimeStamp(*FilePath).ToUnixTimestamp();
				if (!bHasMTime || ActualMTime != static_cast<int64>(MTimeNum))
				{
					const bool bHashOk = bHasValidSha256
						? Sha256OfFile(FilePath).Equals(Sha256, ESearchCase::IgnoreCase)
						: Sha1OfFile(FilePath).Equals(Sha1, ESearchCase::IgnoreCase);
					if (!bHashOk)
					{
						bComplete = false;
						break;
					}
				}
				Names.Add(MoveTemp(Name));
			}
		}
		if (bMarkerFileRead && !bComplete)
		{
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_MARKER_INVALID Venue=%s"), *Id.ToString());
		}
		if (bComplete && MountVenue(Id, Names)) { Pair.Value.State = EDominoVenueInstall::Installed; Pair.Value.Progress = 1.f; continue; }
		// Removed, interrupted, corrupted or from an older build: clean up so it can be downloaded again.
		IFileManager::Get().DeleteDirectory(*VenueDir(Id), false, true);
		Pair.Value.State = Config.BaseUrl.IsEmpty() ? EDominoVenueInstall::Unavailable : EDominoVenueInstall::NotInstalled;
	}
}

void FDominoVenueContent::SetState(FName VenueId, EDominoVenueInstall State, float Progress, const FString& Error)
{
	FVenue& Venue = Venues.FindOrAdd(VenueId);
	Venue.State = State;
	Venue.Progress = Progress;
	if (!Error.IsEmpty()) Venue.Error = Error;
	OnChanged.Broadcast(VenueId, State, Progress);
}

EDominoVenueInstall FDominoVenueContent::GetState(FName VenueId) const
{
	if (!IsOptionalVenue(VenueId)) return DominoVenues::Find(VenueId) ? EDominoVenueInstall::BuiltIn : EDominoVenueInstall::Unavailable;
	const FVenue* Venue = Venues.Find(VenueId);
	return Venue ? Venue->State : EDominoVenueInstall::Unavailable;
}

bool FDominoVenueContent::IsVenueInstalled(FName VenueId) const
{
	const EDominoVenueInstall State = GetState(VenueId);
	return State == EDominoVenueInstall::BuiltIn || State == EDominoVenueInstall::Installed;
}

int64 FDominoVenueContent::GetDownloadSizeBytes(FName VenueId) const
{
	const FOffer* Offer = Offers.Find(VenueId);
	return Offer ? Offer->TotalSize() : -1;
}

float FDominoVenueContent::GetProgress(FName VenueId) const
{
	if (IsVenueInstalled(VenueId)) return 1.f;
	const FVenue* Venue = Venues.Find(VenueId);
	return Venue ? Venue->Progress : 0.f;
}

FString FDominoVenueContent::GetLastError(FName VenueId) const
{
	const FVenue* Venue = Venues.Find(VenueId);
	return Venue ? Venue->Error : FString();
}

void FDominoVenueContent::RefreshCatalog(TFunction<void(bool)> Done)
{
	if (Done) CatalogWaiters.Add(MoveTemp(Done));
	if (bCatalogLoading) return;
	if (!Config.bRequireDownload || Config.BaseUrl.IsEmpty()) { FinishCatalog(!Config.bRequireDownload); return; }
	bCatalogLoading = true;
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Config.BaseUrl / Config.Platform / TEXT("venues.json"));
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(15.f);
	TWeakPtr<bool> WeakAlive = Alive;
	Request->OnProcessRequestComplete().BindLambda([this, WeakAlive](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		if (!WeakAlive.IsValid()) return;
		const bool bOk = bConnected && Response && Response->GetResponseCode() == 200 && ParseCatalog(Response->GetContentAsString());
		if (!bOk) UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_FAILED Code=%d"), Response ? Response->GetResponseCode() : 0);
		FinishCatalog(bOk);
	});
	if (!Request->ProcessRequest()) FinishCatalog(false);
}

bool FDominoVenueContent::ParseCatalog(const FString& Json)
{
	Offers.Reset();
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_INVALID Reason=MalformedJson"));
		return false;
	}
	FString CatalogBuild;
	if (!Root->TryGetStringField(TEXT("build"), CatalogBuild))
	{
		UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_INVALID Reason=MissingBuild"));
		return false;
	}
	if (CatalogBuild != Config.BuildVersion)
	{
		UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_BUILD_MISMATCH Catalog=%s Game=%s"), *CatalogBuild, *Config.BuildVersion);
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (!Root->TryGetArrayField(TEXT("venues"), List) || !List)
	{
		UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_INVALID Reason=MissingVenues"));
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Value : *List)
	{
		const TSharedPtr<FJsonObject>* EntryPtr = nullptr;
		if (!Value.IsValid() || !Value->TryGetObject(EntryPtr) || !EntryPtr || !EntryPtr->IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_ENTRY_INVALID Reason=NotAnObject"));
			continue;
		}
		const TSharedPtr<FJsonObject>& Entry = *EntryPtr;
		FString IdStr;
		if (!Entry->TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_ENTRY_INVALID Reason=MissingId"));
			continue;
		}
		const FName Id(*IdStr);
		if (!IsOptionalVenue(Id)) continue;
		FOffer Offer;
		if (!Entry->TryGetNumberField(TEXT("chunk"), Offer.Chunk))
		{
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_ENTRY_INVALID Venue=%s Reason=MissingChunk"), *IdStr);
			continue;
		}
		const TArray<TSharedPtr<FJsonValue>>* FilesList = nullptr;
		if (!Entry->TryGetArrayField(TEXT("files"), FilesList) || !FilesList || FilesList->IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_ENTRY_INVALID Venue=%s Reason=MissingFiles"), *IdStr);
			continue;
		}
		bool bEntryValid = true;
		for (const TSharedPtr<FJsonValue>& FileValue : *FilesList)
		{
			const TSharedPtr<FJsonObject>* FileObjPtr = nullptr;
			FString Name;
			double SizeNum = 0.0;
			FString Sha1;
			FString Sha256;
			if (!FileValue.IsValid() || !FileValue->TryGetObject(FileObjPtr) || !FileObjPtr || !FileObjPtr->IsValid()
				|| !(*FileObjPtr)->TryGetStringField(TEXT("name"), Name)
				|| !(*FileObjPtr)->TryGetNumberField(TEXT("size"), SizeNum))
			{
				UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_ENTRY_INVALID Venue=%s Reason=InvalidFileEntry"), *IdStr);
				bEntryValid = false;
				break;
			}
			(*FileObjPtr)->TryGetStringField(TEXT("sha256"), Sha256);
			(*FileObjPtr)->TryGetStringField(TEXT("sha1"), Sha1);
			const bool bValidSha256 = IsHexDigest(Sha256, 64);
			const bool bValidSha1 = IsHexDigest(Sha1, 40);
			// Plain file names only: never let a catalog write outside the venue folder.
			if (!IsSafeVenueFileName(Name) || !FMath::IsFinite(SizeNum) || SizeNum <= 0.0
				|| (!Sha256.IsEmpty() && !bValidSha256) || (!Sha1.IsEmpty() && !bValidSha1)
				|| (!bValidSha256 && !bValidSha1))
			{
				UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_ENTRY_INVALID Venue=%s File=%s Reason=UnsafeOrInvalidFile"), *IdStr, *Name);
				bEntryValid = false;
				break;
			}
			Offer.Files.Add(FFile{MoveTemp(Name), static_cast<int64>(SizeNum), MoveTemp(Sha1), MoveTemp(Sha256)});
		}
		if (!bEntryValid) continue;
		if (Offer.Files.ContainsByPredicate([](const FFile& F) { return F.Name.EndsWith(TEXT(".pak")); }))
		{
			Offers.Add(Id, MoveTemp(Offer));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_CATALOG_ENTRY_INVALID Venue=%s Reason=MissingPak"), *IdStr);
		}
	}
	return true;
}

void FDominoVenueContent::FinishCatalog(bool bOk)
{
	bCatalogLoading = false;
	bCatalogReady = bOk && Config.bRequireDownload;
	if (Config.bRequireDownload)
		for (auto& Pair : Venues)
			if (Pair.Value.State == EDominoVenueInstall::Unavailable || Pair.Value.State == EDominoVenueInstall::NotInstalled)
				SetState(Pair.Key, bCatalogReady && Offers.Contains(Pair.Key) ? EDominoVenueInstall::NotInstalled : EDominoVenueInstall::Unavailable, 0.f);
	TArray<TFunction<void(bool)>> Waiters = MoveTemp(CatalogWaiters);
	for (auto& Waiter : Waiters) Waiter(bOk);
	TArray<FName> Pending = MoveTemp(DownloadAfterCatalog);
	for (const FName Id : Pending)
	{
		if (!bCatalogReady) { Fail(Id, TEXT("Download server is not reachable.")); continue; }
		Venues.FindOrAdd(Id).State = EDominoVenueInstall::NotInstalled; // leave the "waiting for catalog" state
		if (!RequestVenueDownload(Id)) Fail(Id, TEXT("Venue is not offered by the download server."));
	}
}

bool FDominoVenueContent::RequestVenueDownload(FName VenueId)
{
	if (!IsOptionalVenue(VenueId) || !Config.bRequireDownload) return false;
	FVenue& Venue = Venues.FindOrAdd(VenueId);
	if (Venue.State == EDominoVenueInstall::BuiltIn || Venue.State == EDominoVenueInstall::Installed || Venue.State == EDominoVenueInstall::Downloading) return true;
	if (Config.BaseUrl.IsEmpty() || PendingRemoval.Contains(VenueId)) return false; // old files still unmounting
	if (!bCatalogReady)
	{
		DownloadAfterCatalog.AddUnique(VenueId);
		SetState(VenueId, EDominoVenueInstall::Downloading, 0.f);
		RefreshCatalog();
		return true;
	}
	if (!Offers.Contains(VenueId)) return false;
	IFileManager::Get().DeleteDirectory(*VenueDir(VenueId), false, true);
	IFileManager::Get().MakeDirectory(*VenueDir(VenueId), true);
	Venue.FileIndex = 0;
	Venue.DoneBytes = 0;
	Venue.Error.Reset();
	SetState(VenueId, EDominoVenueInstall::Downloading, 0.f);
	StartFile(VenueId);
	return true;
}

void FDominoVenueContent::StartFile(FName VenueId)
{
	FVenue& Venue = Venues.FindChecked(VenueId);
	const FFile& File = Offers.FindChecked(VenueId).Files[Venue.FileIndex];
	const FString Part = VenueDir(VenueId) / (File.Name + TEXT(".part"));
	Venue.Writer = MakeShareable(IFileManager::Get().CreateFileWriter(*Part));
	if (!Venue.Writer) { Fail(VenueId, TEXT("Cannot write venue file.")); return; }
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Config.BaseUrl / Config.Platform / File.Name);
	Request->SetVerb(TEXT("GET"));
	Request->SetActivityTimeout(Config.ActivityTimeoutSeconds);
	Request->SetResponseBodyReceiveStream(Venue.Writer.ToSharedRef());
	TWeakPtr<bool> WeakAlive = Alive;
	const int64 Total = Offers.FindChecked(VenueId).TotalSize();
	Request->OnRequestProgress64().BindLambda([this, WeakAlive, VenueId, Total](FHttpRequestPtr, uint64, uint64 Received)
	{
		if (!WeakAlive.IsValid()) return;
		if (FVenue* V = Venues.Find(VenueId); V && V->State == EDominoVenueInstall::Downloading)
			SetState(VenueId, EDominoVenueInstall::Downloading, FMath::Clamp(float(V->DoneBytes + int64(Received)) / float(FMath::Max<int64>(Total, 1)), 0.f, .99f));
	});
	Request->OnProcessRequestComplete().BindLambda([this, WeakAlive, VenueId](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		if (!WeakAlive.IsValid()) return;
		OnFileDone(VenueId, bConnected && Response, Response ? Response->GetResponseCode() : 0);
	});
	Venue.Request = Request;
	if (!Request->ProcessRequest()) Fail(VenueId, TEXT("Download could not start."));
}

void FDominoVenueContent::OnFileDone(FName VenueId, bool bOk, int32 HttpCode)
{
	FVenue* Venue = Venues.Find(VenueId);
	if (!Venue || Venue->State != EDominoVenueInstall::Downloading) return;
	Venue->Request.Reset();
	if (Venue->Writer) { Venue->Writer->Close(); Venue->Writer.Reset(); }
	const FOffer& Offer = Offers.FindChecked(VenueId);
	const FFile& File = Offer.Files[Venue->FileIndex];
	const FString Part = VenueDir(VenueId) / (File.Name + TEXT(".part"));
	if (!bOk || HttpCode != 200) { Fail(VenueId, FString::Printf(TEXT("Download failed (HTTP %d)."), HttpCode)); return; }
	const bool bHashOk = !File.Sha256.IsEmpty()
		? Sha256OfFile(Part).Equals(File.Sha256, ESearchCase::IgnoreCase)
		: Sha1OfFile(Part).Equals(File.Sha1, ESearchCase::IgnoreCase);
	if (IFileManager::Get().FileSize(*Part) != File.Size || !bHashOk)
	{
		Fail(VenueId, TEXT("Downloaded file is damaged."));
		return;
	}
	if (!IFileManager::Get().Move(*(VenueDir(VenueId) / File.Name), *Part)) { Fail(VenueId, TEXT("Cannot store venue file.")); return; }
	Venue->DoneBytes += File.Size;
	if (++Venue->FileIndex < Offer.Files.Num()) { StartFile(VenueId); return; }

	TArray<FString> Names;
	for (const FFile& Item : Offer.Files) Names.Add(Item.Name);
	if (!MountVenue(VenueId, Names)) { Fail(VenueId, TEXT("Venue could not be mounted.")); return; }
	// The marker is written last: only a fully verified and mounted venue survives a restart.
	const TSharedRef<FJsonObject> Marker = MakeShared<FJsonObject>();
	Marker->SetStringField(TEXT("build"), Config.BuildVersion);
	TArray<TSharedPtr<FJsonValue>> Files;
	for (const FFile& Item : Offer.Files)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("name"), Item.Name);
		Entry->SetNumberField(TEXT("size"), static_cast<double>(Item.Size));
		const int64 MTime = IFileManager::Get().GetTimeStamp(*(VenueDir(VenueId) / Item.Name)).ToUnixTimestamp();
		Entry->SetNumberField(TEXT("mtime"), static_cast<double>(MTime));
		if (!Item.Sha256.IsEmpty()) Entry->SetStringField(TEXT("sha256"), Item.Sha256.ToLower());
		if (!Item.Sha1.IsEmpty()) Entry->SetStringField(TEXT("sha1"), Item.Sha1.ToLower());
		Files.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Marker->SetArrayField(TEXT("files"), Files);
	FString Json;
	FJsonSerializer::Serialize(Marker, TJsonWriterFactory<>::Create(&Json));
	FFileHelper::SaveStringToFile(Json, *MarkerPath(VenueId));
	UE_LOG(LogTemp, Display, TEXT("DOMINO_VENUE_INSTALLED Venue=%s Bytes=%lld"), *VenueId.ToString(), Offer.TotalSize());
	DominoTelemetry::Log(FString::Printf(TEXT("venue_installed:%s"), *VenueId.ToString()));
	SetState(VenueId, EDominoVenueInstall::Installed, 1.f);
}

void FDominoVenueContent::Fail(FName VenueId, const FString& Error)
{
	if (FVenue* Venue = Venues.Find(VenueId))
	{
		if (Venue->Request) { FHttpRequestPtr Request = Venue->Request; Venue->Request.Reset(); Request->OnProcessRequestComplete().Unbind(); Request->CancelRequest(); }
		if (Venue->Writer) { Venue->Writer->Close(); Venue->Writer.Reset(); }
	}
	UnmountVenue(VenueId);
	IFileManager::Get().DeleteDirectory(*VenueDir(VenueId), false, true);
	UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_DOWNLOAD_FAILED Venue=%s %s"), *VenueId.ToString(), *Error);
	DominoTelemetry::RecordNonFatal(TEXT("venue_download_failed"), VenueId.ToString() + TEXT(":") + Error);
	SetState(VenueId, EDominoVenueInstall::Failed, 0.f, Error);
}

void FDominoVenueContent::CancelDownload(FName VenueId)
{
	DownloadAfterCatalog.Remove(VenueId);
	if (GetState(VenueId) != EDominoVenueInstall::Downloading) return;
	Fail(VenueId, TEXT("Cancelled."));
	SetState(VenueId, bCatalogReady && Offers.Contains(VenueId) ? EDominoVenueInstall::NotInstalled : EDominoVenueInstall::Unavailable, 0.f);
}

bool FDominoVenueContent::MountVenue(FName VenueId, const TArray<FString>& FileNames)
{
	FVenue& Venue = Venues.FindOrAdd(VenueId);
	for (const FString& Name : FileNames)
	{
		if (!Name.EndsWith(TEXT(".pak"))) continue; // .utoc/.ucas mount together with their .pak
		const FString Pak = FPaths::ConvertRelativePathToFull(VenueDir(VenueId) / Name);
		if (!Config.Mount || !Config.Mount(Pak)) { UnmountVenue(VenueId); return false; }
		Venue.MountedPaks.Add(Pak);
	}
	return Venue.MountedPaks.Num() > 0;
}

void FDominoVenueContent::UnmountVenue(FName VenueId)
{
	if (FVenue* Venue = Venues.Find(VenueId))
	{
		for (const FString& Pak : Venue->MountedPaks)
			if (Config.Unmount && !Config.Unmount(Pak)) UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_UNMOUNT_FAILED %s"), *Pak);
		Venue->MountedPaks.Reset();
	}
}

bool FDominoVenueContent::RemoveVenue(FName VenueId, UWorld* World)
{
	if (!IsOptionalVenue(VenueId) || !Config.bRequireDownload || PendingRemoval.Contains(VenueId)) return false;
	if (GetState(VenueId) == EDominoVenueInstall::BuiltIn) return false; // shipped in the base package
	CancelDownload(VenueId);
	if (DominoVenues::GetSelected() == VenueId) DominoVenues::SetSelected(DominoVenues::DefaultId(), World);
	else if (World) DominoVenues::ApplySelected(World);
	// Delete the marker first: even if a file stays locked, the venue is gone after a restart.
	IFileManager::Get().Delete(*MarkerPath(VenueId), false, true, true);
	SetState(VenueId, Config.BaseUrl.IsEmpty() ? EDominoVenueInstall::Unavailable : EDominoVenueInstall::NotInstalled, 0.f);
	UE_LOG(LogTemp, Display, TEXT("DOMINO_VENUE_REMOVED Venue=%s"), *VenueId.ToString());
	if (Config.RemovalDelayFrames <= 0) { FinishRemoval(VenueId); return true; }
	// Unmount only after the renderer has released the venue's materials and shader maps
	// (they are freed a few frames after the backdrop is destroyed).
	PendingRemoval.Add(VenueId);
	TWeakPtr<bool> WeakAlive = Alive;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[this, WeakAlive, VenueId, Frames = Config.RemovalDelayFrames, Ticks = 0](float) mutable
		{
			if (!WeakAlive.IsValid()) return false;
			if (Ticks++ == 0) CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
			if (Ticks < Frames) return true;
			FinishRemoval(VenueId);
			return false;
		}));
	return true;
}

void FDominoVenueContent::FinishRemoval(FName VenueId)
{
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
	if (FApp::CanEverRender()) FlushRenderingCommands();
	UnmountVenue(VenueId);
	IFileManager::Get().DeleteDirectory(*VenueDir(VenueId), false, true);
	PendingRemoval.Remove(VenueId);
	UE_LOG(LogTemp, Display, TEXT("DOMINO_VENUE_FILES_DELETED Venue=%s"), *VenueId.ToString());
}

bool FDominoVenueContent::IsRemovalPending(FName VenueId) const
{
	return PendingRemoval.Contains(VenueId);
}

FString FDominoVenueContent::Sha1OfFile(const FString& Path)
{
	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
	if (!Reader) return FString();
	FSHA1 Sha;
	TArray<uint8> Buffer;
	Buffer.SetNumUninitialized(1 << 20);
	for (int64 Left = Reader->TotalSize(); Left > 0;)
	{
		const int64 Step = FMath::Min<int64>(Left, Buffer.Num());
		Reader->Serialize(Buffer.GetData(), Step);
		Sha.Update(Buffer.GetData(), Step);
		Left -= Step;
	}
	Sha.Final();
	uint8 Digest[FSHA1::DigestSize];
	Sha.GetHash(Digest);
	return BytesToHex(Digest, FSHA1::DigestSize).ToLower();
}

FString FDominoVenueContent::Sha256OfFile(const FString& Path)
{
	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
	if (!Reader) return FString();
	SHA256_CTX Ctx;
	bool bOk = SHA256_Init(&Ctx) == 1;
	TArray<uint8> Buffer;
	Buffer.SetNumUninitialized(1 << 20);
	for (int64 Left = Reader->TotalSize(); bOk && Left > 0;)
	{
		const int64 Step = FMath::Min<int64>(Left, Buffer.Num());
		Reader->Serialize(Buffer.GetData(), Step);
		bOk = !Reader->IsError() && SHA256_Update(&Ctx, Buffer.GetData(), static_cast<size_t>(Step)) == 1;
		Left -= Step;
	}
	uint8 Digest[SHA256_DIGEST_LENGTH]{};
	if (bOk) bOk = SHA256_Final(Digest, &Ctx) == 1;
	return bOk ? BytesToHex(Digest, SHA256_DIGEST_LENGTH).ToLower() : FString();
}
