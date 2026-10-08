#include "DominonlineAccountTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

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
    return bSignup ? TEXT("Qeydiyyat tamamlanmadı. Məlumatları yoxlayın; istifadəçi adı artıq seçilmiş ola bilər.")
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
