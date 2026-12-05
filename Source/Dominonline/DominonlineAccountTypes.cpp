#include "DominonlineAccountTypes.h"
#include "Dom/JsonObject.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Misc/Base64.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include <openssl/sha.h>

namespace
{
    void Erase(FString& Value)
    {
        if (!Value.IsEmpty()) FMemory::Memzero(Value.GetCharArray().GetData(), Value.GetCharArray().Num() * sizeof(TCHAR));
        Value.Empty();
    }
    bool Object(const FString& Json, TSharedPtr<FJsonObject>& Out)
    {
        return Json.Len() <= 1024 * 1024 && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Out,
            FJsonSerializer::EFlags::StoreNumbersAsStrings) && Out.IsValid();
    }
    bool Integer(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int64& Out)
    {
        FString Text;
        if (!Obj->TryGetStringField(Field, Text) || Text.IsEmpty() || Text.Len() > 19) return false;
        Out = 0;
        for (TCHAR Char : Text)
        {
            if (Char < '0' || Char > '9' || Out > (MAX_int64 - (Char - '0')) / 10) return false;
            Out = Out * 10 + Char - '0';
        }
        return true;
    }
    bool UserId(const TSharedPtr<FJsonObject>& Obj, FString& Out)
    {
        FGuid Id;
        return Obj->TryGetStringField(TEXT("id"), Out) && FGuid::ParseExact(Out, EGuidFormats::DigitsWithHyphens, Id) && Id.IsValid();
    }
    bool Token(const FString& Value)
    {
        if (Value.IsEmpty() || Value.Len() > 32768) return false;
        for (TCHAR Char : Value) if (Char <= 32 || Char >= 127) return false;
        return true;
    }
    FString Write(const TSharedRef<FJsonObject>& Obj)
    {
        FString Json;
        FJsonSerializer::Serialize(Obj, TJsonWriterFactory<>::Create(&Json));
        return Json;
    }
    FString Base64Url(const uint8* Bytes, int32 Count)
    {
        FString Value = FBase64::Encode(Bytes, Count);
        Value.ReplaceInline(TEXT("+"), TEXT("-"));
        Value.ReplaceInline(TEXT("/"), TEXT("_"));
        while (Value.EndsWith(TEXT("="))) Value.LeftChopInline(1);
        return Value;
    }
    bool OAuthToken(const FString& Value, int32 Minimum, int32 Maximum)
    {
        if (Value.Len() < Minimum || Value.Len() > Maximum) return false;
        for (TCHAR Char : Value)
            if (!FChar::IsAlnum(Char) && Char != '-' && Char != '_' && Char != '.' && Char != '~') return false;
        return true;
    }
}

void FDominonlineSession::Clear()
{
    Erase(AccessToken); Erase(RefreshToken); UserId.Empty(); ExpiresAt = 0;
}

bool DominonlineAccountProtocol::ValidUsername(const FString& Value)
{
    if (Value.Len() < 3 || Value.Len() > 20) return false;
    for (TCHAR Char : Value)
        if (!((Char >= 'a' && Char <= 'z') || (Char >= 'A' && Char <= 'Z') || (Char >= '0' && Char <= '9') || Char == '_')) return false;
    return true;
}

bool DominonlineAccountProtocol::ValidEmail(const FString& Value)
{
    if (Value.Len() < 5 || Value.Len() > 254 || Value != Value.TrimStartAndEnd()) return false;
    int32 At = INDEX_NONE;
    if (!Value.FindChar('@', At) || At < 1 || At >= Value.Len() - 3 || Value.Mid(At + 1).Contains(TEXT("@"))) return false;
    for (TCHAR Char : Value) if (FChar::IsWhitespace(Char) || FChar::IsControl(Char)) return false;
    const FString Domain = Value.Mid(At + 1);
    return Domain.Contains(TEXT(".")) && !Domain.StartsWith(TEXT(".")) && !Domain.EndsWith(TEXT("."));
}

bool DominonlineAccountProtocol::ValidateRegistration(const FString& Username, const FString& DisplayName,
    const FString& Email, const FString& Password, const FString& Confirmation, int32 MinimumLength, FString& Error)
{
    if (!ValidUsername(Username)) Error = TEXT("İstifadəçi adı 3–20 hərf, rəqəm və ya alt xətdən ibarət olmalıdır.");
    else if (DisplayName.TrimStartAndEnd().IsEmpty() || DisplayName.Len() > 64) Error = TEXT("Görünən ad 1–64 simvoldan ibarət olmalıdır.");
    else if (!ValidEmail(Email)) Error = TEXT("Düzgün e-poçt ünvanı daxil edin.");
    else if (Password.Len() < MinimumLength || Password.Len() > 1024) Error = FString::Printf(TEXT("Parol ən azı %d simvol olmalıdır."), MinimumLength);
    else if (Password != Confirmation) Error = TEXT("Parollar uyğun gəlmir.");
    else { Error.Empty(); return true; }
    return false;
}

bool DominonlineAccountProtocol::ParseSession(const FString& Json, int64 Now, FDominonlineSession& Session,
    bool bAllowConfirmation, bool& bAwaitingConfirmation)
{
    Session.Clear(); bAwaitingConfirmation = false;
    TSharedPtr<FJsonObject> Root;
    if (!Object(Json, Root)) return false;
    const TSharedPtr<FJsonObject>* User = nullptr;
    const TSharedPtr<FJsonObject> UserObject = Root->TryGetObjectField(TEXT("user"), User) ? *User : Root;
    FString Id;
    if (!UserObject.IsValid() || !UserId(UserObject, Id)) return false;
    FString Access, Refresh;
    Root->TryGetStringField(TEXT("access_token"), Access);
    Root->TryGetStringField(TEXT("refresh_token"), Refresh);
    if (bAllowConfirmation && Access.IsEmpty() && Refresh.IsEmpty())
    {
        bAwaitingConfirmation = true; return true;
    }
    int64 Lifetime = 0;
    FString TokenType;
    if (!Token(Access) || !Token(Refresh)
        || !Root->TryGetStringField(TEXT("token_type"), TokenType) || !TokenType.Equals(TEXT("bearer"), ESearchCase::IgnoreCase)
        || !Integer(Root, TEXT("expires_in"), Lifetime) || Lifetime < 1 || Lifetime > 604800) return false;
    Session.AccessToken = MoveTemp(Access); Session.RefreshToken = MoveTemp(Refresh);
    Session.UserId = Id.ToLower(); Session.ExpiresAt = Now + Lifetime;
    return true;
}

bool DominonlineAccountProtocol::ParseProfile(const FString& Json, const FString& ExpectedUserId, FDominonlinePlayerProfile& Profile)
{
    Profile = {};
    TArray<TSharedPtr<FJsonValue>> Rows;
    if (Json.Len() > 1024 * 1024 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Rows,
        FJsonSerializer::EFlags::StoreNumbersAsStrings) || Rows.Num() != 1) return false;
    const TSharedPtr<FJsonObject>* Obj = nullptr;
    if (!Rows[0]->TryGetObject(Obj) || !Obj || !Obj->IsValid()) return false;
    FDominonlinePlayerProfile Parsed;
    int64 Level = 0;
    if (!UserId(*Obj, Parsed.UserId) || !Parsed.UserId.Equals(ExpectedUserId, ESearchCase::IgnoreCase)
        || !(*Obj)->TryGetStringField(TEXT("username"), Parsed.Username) || !ValidUsername(Parsed.Username)
        || !(*Obj)->TryGetStringField(TEXT("display_name"), Parsed.DisplayName)
        || Parsed.DisplayName.TrimStartAndEnd().IsEmpty() || Parsed.DisplayName.Len() > 64
        || !Integer(*Obj, TEXT("level"), Level) || Level < 1 || Level > MAX_int32
        || !Integer(*Obj, TEXT("xp"), Parsed.XP) || !Integer(*Obj, TEXT("coins"), Parsed.Coins)) return false;
    int64 Number = 0; // Optional: the player ID is display-only, so a missing value must not fail sign-in.
    if ((*Obj)->HasField(TEXT("player_number")) && Integer(*Obj, TEXT("player_number"), Number) && Number >= 10000000 && Number <= 99999999)
        Parsed.PlayerNumber = Number;
    Parsed.Level = static_cast<int32>(Level); Parsed.UserId = Parsed.UserId.ToLower(); Profile = MoveTemp(Parsed);
    return true;
}

FString DominonlineAccountProtocol::SafeError(int32 Status, const FString& Json, bool bSignup)
{
    if (Status == 0) return TEXT("İnternet bağlantısını yoxlayın və yenidən cəhd edin.");
    TSharedPtr<FJsonObject> Root;
    FString Code;
    if (Object(Json, Root)) { Root->TryGetStringField(TEXT("error_code"), Code); if (Code.IsEmpty()) Root->TryGetStringField(TEXT("code"), Code); }
    if (Code == TEXT("email_not_confirmed")) return TEXT("E-poçtunuzu təsdiqləyin, sonra daxil olun.");
    if (Code == TEXT("email_address_invalid")) return TEXT("Bu e-poçt ünvanı qəbul edilmir. Etibarlı e-poçt ünvanı daxil edin.");
    if (Code == TEXT("email_address_not_authorized")) return TEXT("Təsdiq məktubu göndərilə bilmir. Daha sonra yenidən cəhd edin.");
    if (Code == TEXT("invalid_credentials")) return TEXT("E-poçt və ya parol düzgün deyil.");
    if (Code == TEXT("weak_password")) return TEXT("Daha güclü parol seçin. Parol serverin təhlükəsizlik tələblərinə uyğun olmalıdır.");
    if (Code == TEXT("same_password")) return TEXT("Yeni parol əvvəlki paroldan fərqli olmalıdır.");
    if (Code == TEXT("reauthentication_needed") || Code == TEXT("reauthentication_not_valid")) return TEXT("Parolu dəyişmək üçün yenidən daxil olun.");
    if (Status == 429 || Code.Contains(TEXT("rate_limit"))) return TEXT("Çox sayda cəhd edildi. Bir qədər gözləyin.");
    if (Status == 401 || Status == 403) return TEXT("Sessiya etibarlı deyil. Yenidən daxil olun.");
    return bSignup ? TEXT("Qeydiyyat tamamlanmadı. Məlumatları yoxlayın. Hesabınız artıq təsdiqlənibsə, e-poçt və parolunuzla daxil olun.")
        : TEXT("Hesab xidmətinə qoşulmaq mümkün olmadı. Yenidən cəhd edin.");
}

FString DominonlineAccountProtocol::LoginBody(const FString& Email, const FString& Password)
{
    auto Obj = MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("email"), Email); Obj->SetStringField(TEXT("password"), Password); return Write(Obj);
}
FString DominonlineAccountProtocol::SignupBody(const FString& Username, const FString& DisplayName, const FString& Email, const FString& Password)
{
    auto Obj = MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("email"), Email); Obj->SetStringField(TEXT("password"), Password);
    auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("username"), Username); Data->SetStringField(TEXT("display_name"), DisplayName.TrimStartAndEnd());
    Obj->SetObjectField(TEXT("data"), Data); return Write(Obj);
}
FString DominonlineAccountProtocol::GuestSignupBody(const FString& Username)
{
    auto Obj = MakeShared<FJsonObject>();
    auto Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("username"), Username);
    Data->SetStringField(TEXT("display_name"), TEXT("Qonaq"));
    Obj->SetObjectField(TEXT("data"), Data);
    return Write(Obj);
}
FString DominonlineAccountProtocol::RefreshBody(const FString& RefreshToken)
{
    auto Obj = MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("refresh_token"), RefreshToken); return Write(Obj);
}

bool DominonlineAccountProtocol::ParseRole(const FString& Json, EDominonlineAccountRole& Role)
{
    Role = EDominonlineAccountRole::Player;
    // Unreal's reader expects a root object/array. PostgREST returns a scalar
    // JSON string here; accept only the two exact, bounded protocol literals.
    if (Json.Len() > 128) return false;
    const FString Text = Json.TrimStartAndEnd();
    if (Text.Equals(TEXT("\"player\""),ESearchCase::CaseSensitive)) return true;
    if (Text.Equals(TEXT("\"admin\""),ESearchCase::CaseSensitive)) { Role = EDominonlineAccountRole::Admin; return true; }
    return false;
}

bool DominonlineAccountProtocol::ParseProgression(const FString& Json, const FDominonlinePlayerProfile& Profile, FDominonlineLevelProgression& Progression)
{
    Progression = {};
    TArray<TSharedPtr<FJsonValue>> Rows;
    if (Json.Len() > 65536 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Rows,
        FJsonSerializer::EFlags::StoreNumbersAsStrings) || Rows.Num() != 1) return false;
    const TSharedPtr<FJsonObject>* Obj = nullptr;
    if (!Rows[0]->TryGetObject(Obj) || !Obj || !Obj->IsValid()) return false;
    FDominonlineLevelProgression Parsed;
    int64 Level = 0;
    if (!Integer(*Obj,TEXT("level"),Level) || Level != Profile.Level
        || !Integer(*Obj,TEXT("total_xp"),Parsed.TotalXP) || Parsed.TotalXP != Profile.XP
        || !Integer(*Obj,TEXT("level_start_xp"),Parsed.LevelStartXP) || Parsed.LevelStartXP > Parsed.TotalXP) return false;
    Parsed.Level = static_cast<int32>(Level);
    const auto NextLevel = (*Obj)->TryGetField(TEXT("next_level")), NextXP = (*Obj)->TryGetField(TEXT("next_level_xp"));
    if (!NextLevel.IsValid() || !NextXP.IsValid()) return false;
    if (NextLevel->IsNull() && NextXP->IsNull()) Parsed.ProgressToNextLevel = 1.f;
    else
    {
        int64 Next = 0;
        if (!Integer(*Obj,TEXT("next_level"),Next) || Next <= Level || Next > MAX_int32
            || !Integer(*Obj,TEXT("next_level_xp"),Parsed.NextLevelXP) || Parsed.NextLevelXP <= Parsed.TotalXP) return false;
        Parsed.bHasNextLevel = true; Parsed.NextLevel = static_cast<int32>(Next);
        // Differences remain nonnegative and within bigint; convert only for display.
        Parsed.ProgressToNextLevel = static_cast<float>(static_cast<double>(Parsed.TotalXP-Parsed.LevelStartXP)
            / static_cast<double>(Parsed.NextLevelXP-Parsed.LevelStartXP));
    }
    Progression = Parsed; return true;
}

bool DominonlineAccountProtocol::ValidatePasswordChange(const FString& Password, const FString& Confirmation, int32 MinimumLength, FString& Error)
{
    if (Password.Len() < MinimumLength || Password.Len() > 1024) Error = FString::Printf(TEXT("Parol %d–1024 simvoldan ibarət olmalıdır."),MinimumLength);
    else if (Password != Confirmation) Error = TEXT("Parollar uyğun gəlmir.");
    else { Error.Empty(); return true; }
    return false;
}

bool DominonlineAccountProtocol::ParsePasswordUpdate(const FString& Json, const FString& ExpectedUserId)
{
    TSharedPtr<FJsonObject> Root;
    FString Id;
    return Object(Json,Root) && UserId(Root,Id) && Id.Equals(ExpectedUserId,ESearchCase::IgnoreCase);
}

FString DominonlineAccountProtocol::PasswordBody(const FString& Password)
{
    auto Obj = MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("password"),Password); return Write(Obj);
}

bool DominonlineAccountProtocol::ValidSignupCode(const FString& Code)
{
    if (Code.Len() != 6) return false;
    for (TCHAR Digit : Code) if (Digit < '0' || Digit > '9') return false;
    return true;
}

bool DominonlineAccountProtocol::RequiresEmailConfirmation(const FString& Json)
{
    TSharedPtr<FJsonObject> Root;
    FString Code;
    return Object(Json,Root)
        && (Root->TryGetStringField(TEXT("error_code"),Code) || Root->TryGetStringField(TEXT("code"),Code))
        && Code == TEXT("email_not_confirmed");
}

FString DominonlineAccountProtocol::VerifySignupBody(const FString& Email, const FString& Code)
{
    auto Obj = MakeShared<FJsonObject>();
    Obj->SetStringField(TEXT("email"),Email); Obj->SetStringField(TEXT("token"),Code);
    // The REST signup confirmation contract is intentionally narrower than
    // type=email, which can also verify passwordless magic-link recovery tokens.
    Obj->SetStringField(TEXT("type"),TEXT("signup")); return Write(Obj);
}

FString DominonlineAccountProtocol::ResendSignupBody(const FString& Email)
{
    auto Obj = MakeShared<FJsonObject>();
    Obj->SetStringField(TEXT("email"),Email); Obj->SetStringField(TEXT("type"),TEXT("signup")); return Write(Obj);
}

FString DominonlineAccountProtocol::SafeSignupCodeError(int32 Status, const FString& Json)
{
    if (Status == 0) return TEXT("İnternet bağlantısı kəsildi. Kodu saxlayın və yenidən cəhd edin.");
    TSharedPtr<FJsonObject> Root;
    FString Code;
    if (Object(Json,Root)) { Root->TryGetStringField(TEXT("error_code"),Code); if (Code.IsEmpty()) Root->TryGetStringField(TEXT("code"),Code); }
    if (Status == 429 || Code.Contains(TEXT("rate_limit"))) return TEXT("Çox sayda cəhd edildi. Gözləyin və sonra yenidən cəhd edin.");
    // Supabase deliberately uses otp_expired for both wrong and expired tokens.
    if (Code == TEXT("otp_expired")) return TEXT("Kod düzgün deyil və ya vaxtı bitib. Son məktubdakı kodu yoxlayın, yaxud yeni kod istəyin.");
    if (Code == TEXT("invalid_otp") || Code == TEXT("validation_failed")) return TEXT("Kod düzgün deyil. E-poçtdakı altırəqəmli kodu daxil edin.");
    if (Code == TEXT("email_not_confirmed")) return TEXT("E-poçt hələ təsdiqlənməyib. Yeni kod istəyin.");
    if (Code == TEXT("email_exists") || Code == TEXT("user_already_exists")) return TEXT("Hesabınız artıq təsdiqlənibsə, geri qayıdıb e-poçt və parolunuzla daxil olun.");
    if (Status == 400 || Status == 401 || Status == 403 || Status == 422)
        return TEXT("Kod təsdiqlənmədi. Son kodu yoxlayın; hesab artıq təsdiqlənibsə, geri qayıdıb daxil olun.");
    return TEXT("Təsdiq xidməti əlçatan deyil. Daha sonra yenidən cəhd edin.");
}

bool DominonlineAccountProtocol::CreateGooglePkce(FString& State, FString& Verifier, FString& Challenge)
{
    State = FGuid::NewGuid().ToString(EGuidFormats::Digits) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Verifier = FGuid::NewGuid().ToString(EGuidFormats::Digits) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FTCHARToUTF8 Utf8(*Verifier);
    uint8 Digest[SHA256_DIGEST_LENGTH]{};
    if (!OAuthToken(State, 43, 128) || !OAuthToken(Verifier, 43, 128)
        || SHA256(reinterpret_cast<const unsigned char*>(Utf8.Get()), Utf8.Length(), Digest) == nullptr)
    {
        State.Empty(); Verifier.Empty(); Challenge.Empty(); return false;
    }
    Challenge = Base64Url(Digest, UE_ARRAY_COUNT(Digest));
    return OAuthToken(Challenge, 43, 128);
}

FString DominonlineAccountProtocol::GoogleRedirectForState(const FString& RedirectBase, const FString& State)
{
    if (!RedirectBase.Equals(TEXT("com.poslandika.dominonline.auth://oauth/callback"), ESearchCase::CaseSensitive)
        || !OAuthToken(State, 43, 128)) return FString();
    return RedirectBase + TEXT("/") + State;
}

FString DominonlineAccountProtocol::GoogleAuthorizeUrl(const FString& SupabaseUrl, const FString& RedirectBase,
    const FString& State, const FString& Challenge)
{
    const FString Redirect = GoogleRedirectForState(RedirectBase, State);
    if (SupabaseUrl.IsEmpty() || Redirect.IsEmpty() || !OAuthToken(Challenge, 43, 128)) return FString();
    return SupabaseUrl + TEXT("/auth/v1/authorize?provider=google&redirect_to=")
        + FGenericPlatformHttp::UrlEncode(Redirect)
        + TEXT("&code_challenge=") + FGenericPlatformHttp::UrlEncode(Challenge)
        + TEXT("&code_challenge_method=s256&scopes=") + FGenericPlatformHttp::UrlEncode(TEXT("openid email profile"));
}

bool DominonlineAccountProtocol::ParseGoogleCallback(const FString& CallbackUri, const FString& RedirectBase,
    const FString& ExpectedState, FString& AuthorizationCode, bool& bCancelled, bool& bProviderError)
{
    AuthorizationCode.Empty(); bCancelled = false; bProviderError = false;
    const FString Expected = GoogleRedirectForState(RedirectBase, ExpectedState);
    if (Expected.IsEmpty() || CallbackUri.Len() > 8192) return false;
    const int32 QueryIndex = CallbackUri.Find(TEXT("?"),ESearchCase::CaseSensitive,ESearchDir::FromStart);
    const int32 FragmentIndex = CallbackUri.Find(TEXT("#"),ESearchCase::CaseSensitive,ESearchDir::FromStart);
    if ((QueryIndex == INDEX_NONE) == (FragmentIndex == INDEX_NONE)) return false;
    const bool bFragment = FragmentIndex != INDEX_NONE;
    const int32 SeparatorIndex = bFragment ? FragmentIndex : QueryIndex;
    const FString Path = CallbackUri.Left(SeparatorIndex);
    const FString Query = CallbackUri.Mid(SeparatorIndex+1);
    if (!Path.Equals(Expected, ESearchCase::CaseSensitive) || Query.IsEmpty()) return false;

    TMap<FString,FString> Values;
    TArray<FString> Pairs;
    Query.ParseIntoArray(Pairs, TEXT("&"), true);
    for (const FString& Pair : Pairs)
    {
        FString Key, Value;
        if (!Pair.Split(TEXT("="), &Key, &Value, ESearchCase::CaseSensitive, ESearchDir::FromStart)) return false;
        Key = FGenericPlatformHttp::UrlDecode(Key); Value = FGenericPlatformHttp::UrlDecode(Value);
        if (Key.IsEmpty() || Values.Contains(Key)) return false;
        Values.Add(Key, Value);
    }
    if (const FString* Error = Values.Find(TEXT("error")))
    {
        if (Error->IsEmpty() || Error->Len() > 128) return false;
        bCancelled = Error->Equals(TEXT("access_denied"), ESearchCase::IgnoreCase)
            || Error->Equals(TEXT("cancelled"), ESearchCase::IgnoreCase);
        bProviderError = !bCancelled; return true;
    }
    const FString* Code = Values.Find(TEXT("code"));
    if (bFragment || !Code || !OAuthToken(*Code, 8, 2048)) return false;
    AuthorizationCode = *Code; return true;
}

FString DominonlineAccountProtocol::GoogleCodeExchangeBody(const FString& AuthorizationCode, const FString& Verifier)
{
    if (!OAuthToken(AuthorizationCode, 8, 2048) || !OAuthToken(Verifier, 43, 128)) return FString();
    auto Obj = MakeShared<FJsonObject>();
    Obj->SetStringField(TEXT("auth_code"), AuthorizationCode);
    Obj->SetStringField(TEXT("code_verifier"), Verifier);
    return Write(Obj);
}

FString DominonlineAccountProtocol::SafeGoogleExchangeError(int32 Status, const FString& Json)
{
    if (Status == 0) return TEXT("İnternet bağlantısını yoxlayın.");
    TSharedPtr<FJsonObject> Root;
    FString Code;
    if (Object(Json, Root))
    {
        Root->TryGetStringField(TEXT("error_code"), Code);
        if (Code.IsEmpty()) Root->TryGetStringField(TEXT("code"), Code);
    }
    if (Status == 429 || Code.Contains(TEXT("rate_limit"))) return TEXT("Çox sayda giriş cəhdi edildi. Bir qədər gözləyin.");
    if (Code == TEXT("flow_state_expired") || Code == TEXT("bad_code_verifier") || Code == TEXT("invalid_grant"))
        return TEXT("Google giriş sorğusunun vaxtı bitib. Yenidən cəhd edin.");
    return TEXT("Google hesabına qoşulmaq mümkün olmadı.");
}

bool DominonlineAccountProtocol::ValidDisplayName(const FString& Name)
{
    for (TCHAR Char : Name) if (FChar::IsControl(Char)) return false;
    const FString Clean = Name.TrimStartAndEnd();
    // Keep UI input compatible with the existing profile parser's FString limit.
    return Clean.Len() >= 1 && Clean.Len() <= 64;
}
FString DominonlineAccountProtocol::RenameBody(const FString& Name)
{
    auto Obj = MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("new_name"), Name.TrimStartAndEnd()); return Write(Obj);
}
FString DominonlineAccountProtocol::RecoverBody(const FString& Email)
{
    auto Obj = MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("email"), Email.TrimStartAndEnd()); return Write(Obj);
}
bool DominonlineAccountProtocol::ParseDisplayNameUpdate(const FString& Json, const FString& ExpectedName)
{
    TSharedPtr<FJsonObject> Root; FString Name;
    return Object(Json, Root) && !Root->HasField(TEXT("error")) && Root->TryGetStringField(TEXT("display_name"), Name)
        && ValidDisplayName(Name) && Name == ExpectedName.TrimStartAndEnd();
}
