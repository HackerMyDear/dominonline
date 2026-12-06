#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoClubsTypes.h"
#include "DominoText.h"
#include "DominonlineAccountServices.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace DominoClubsTestData
{
    // Shape produced by public.get_club_home() in 20261202100000_neighbourhood_clubs.sql.
    const TCHAR* HomeJson = TEXT(R"({"club":{"id":"AAAA0000-0000-4000-8000-000000000001","name":"Yasamal Ustaları","city":"baku",
        "emblem":3,"color":2,"motto":1,"members":2,"week_points":14,
        "trophies":{"gold":1,"silver":0,"bronze":2,"city":1,"samovar":3,"full_table":1},
        "rank":2,"city_rank":1,"clubs":3,"city_clubs":1,"my_role":"owner","week_matches":4,"active_members":2,
        "last_week":{"week_start":"2026-11-23","points":40,"trophies":["bronze","city","mvp"]},
        "members":[{"user_id":"00000000-0000-4000-8000-000000000001","name":"Əhməd","role":"owner","me":true,"week_points":7},
                   {"user_id":"00000000-0000-4000-8000-000000000002","name":"Rəşad","role":"member","me":false,"week_points":7}]},
        "week_start":"2026-11-30","week_ends_at":1796421600000,"goals":[25,75,150],"max_members":30,"cooldown_until":null})");
    const TCHAR* NoClubJson = TEXT(R"({"club":null,"week_start":"2026-11-30","week_ends_at":1796421600000,
        "goals":[25,75,150],"max_members":30,"cooldown_until":1796400000000})");
    const TCHAR* ListJson = TEXT(R"({"clubs":[{"id":"b","name":"Gəncə Nar'ı","city":"ganja","emblem":9,"color":-1,"motto":2,
        "members":1,"week_points":23,"rank":1,"trophies":{"gold":0,"silver":1,"bronze":0,"city":1,"samovar":0,"full_table":0}},
        {"id":"a","name":"Yasamal Ustaları","city":"baku","emblem":3,"color":2,"motto":1,"members":2,"week_points":14,"rank":2,
        "trophies":{"gold":0,"silver":0,"bronze":0,"city":0,"samovar":0,"full_table":0}},{"id":"","name":"broken"}]})");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoClubsProtocolTest, "Dominonline.Clubs.Protocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoClubsProtocolTest::RunTest(const FString&)
{
    using namespace DominoClubsProtocol;
    FDominoClubHome Home;
    TestTrue(TEXT("Home parses"), ParseHome(DominoClubsTestData::HomeJson, Home));
    TestTrue(TEXT("Has club"), Home.bHasClub); TestTrue(TEXT("Owner"), Home.bOwner);
    TestEqual(TEXT("Club id lowercased"), Home.Club.Id, FString(TEXT("aaaa0000-0000-4000-8000-000000000001")));
    TestEqual(TEXT("Name keeps Azerbaijani letters"), Home.Club.Name, FString(TEXT("Yasamal Ustaları")));
    TestEqual(TEXT("Week points"), Home.Club.WeekPoints, 14);
    TestEqual(TEXT("Rank"), Home.Rank, 2); TestEqual(TEXT("City rank"), Home.CityRank, 1); TestEqual(TEXT("Clubs"), Home.Clubs, 3);
    TestEqual(TEXT("Trophies total"), Home.Club.Trophies.Total(), 8);
    TestEqual(TEXT("Last week points"), Home.LastWeekPoints, 40);
    TestEqual(TEXT("Last week trophies"), Home.LastWeekTrophies.Num(), 3);
    TestEqual(TEXT("Members"), Home.Members.Num(), 2);
    TestTrue(TEXT("Me flag"), Home.Members[0].bMe && Home.Members[0].bOwner && !Home.Members[1].bOwner);
    TestEqual(TEXT("Goals"), Home.Goals.Num(), 3);
    TestEqual(TEXT("Week end"), Home.WeekEndsAtMs, int64(1796421600000));
    TestEqual(TEXT("No cooldown"), Home.CooldownUntilMs, int64(0));

    FDominoClubHome NoClub;
    TestTrue(TEXT("No-club home parses"), ParseHome(DominoClubsTestData::NoClubJson, NoClub));
    TestFalse(TEXT("No club"), NoClub.bHasClub);
    TestEqual(TEXT("Cooldown"), NoClub.CooldownUntilMs, int64(1796400000000));
    FDominoClubHome Untouched = Home;
    TestFalse(TEXT("Error body rejected"), ParseHome(TEXT(R"({"error":"club_auth_required"})"), Untouched));
    TestFalse(TEXT("Garbage rejected"), ParseHome(TEXT("not json"), Untouched));
    TestTrue(TEXT("Rejected parse keeps old state"), Untouched.bHasClub);

    TArray<FDominoClubCard> List;
    TestTrue(TEXT("List parses"), ParseList(DominoClubsTestData::ListJson, List));
    TestEqual(TEXT("Rows without id are dropped"), List.Num(), 2);
    TestEqual(TEXT("Out-of-range emblem clamps"), List[0].Emblem, EmblemCount - 1);
    TestEqual(TEXT("Out-of-range colour clamps"), List[0].Color, 0);
    TestEqual(TEXT("List rank"), List[1].Rank, 2);
    TestFalse(TEXT("List error rejected"), ParseList(TEXT(R"({"error":"club_name_invalid"})"), List));

    TestEqual(TEXT("Error code"), ErrorCode(TEXT(R"({"error":"club_full"})")), FString(TEXT("club_full")));
    for (const TCHAR* Code : { TEXT("club_auth_required"), TEXT("club_already_member"), TEXT("club_cooldown"), TEXT("club_kicked"),
        TEXT("club_full"), TEXT("club_not_found"), TEXT("club_name_invalid"), TEXT("club_name_taken"), TEXT("club_owner_required"),
        TEXT("club_not_member"), TEXT("unknown") })
        TestTrue(*FString::Printf(TEXT("%s has an Azerbaijani message"), Code), DominoText::HasTranslation(ErrorMessage(Code)));

    TestEqual(TEXT("Sixteen cities"), CityKeys().Num(), 16);
    for (const FString& City : CityKeys()) TestTrue(*(City + TEXT(" translated")), DominoText::HasTranslation(CityLabel(City)));
    for (int32 Index = 0; Index < MottoCount; ++Index) TestTrue(TEXT("Motto translated"), DominoText::HasTranslation(MottoLabel(Index)));
    for (const TCHAR* Kind : { TEXT("gold"), TEXT("silver"), TEXT("bronze"), TEXT("city"), TEXT("samovar_1"), TEXT("samovar_2"),
        TEXT("samovar_3"), TEXT("full_table"), TEXT("mvp") })
        TestTrue(*FString::Printf(TEXT("%s trophy translated"), Kind), DominoText::HasTranslation(TrophyLabel(Kind)));

    TestEqual(TEXT("Normalize"), NormalizeName(TEXT("  Yasamal   Ustaları ")), FString(TEXT("Yasamal Ustaları")));
    TestTrue(TEXT("Valid name"), IsValidName(TEXT("  Yasamal   Ustaları ")));
    TestTrue(TEXT("Apostrophe"), IsValidName(TEXT("Gəncə Nar'ı")));
    for (const TCHAR* Bad : { TEXT("ab"), TEXT("123"), TEXT("Admin Klub"), TEXT("Bad<script>"), TEXT("abcdefghijklmnopqrstuvwxy") })
        TestFalse(*FString::Printf(TEXT("Invalid name %s"), Bad), IsValidName(Bad));

    const TArray<int32> Goals = { 25, 75, 150 };
    TestEqual(TEXT("Next goal at 0"), NextGoal(Goals, 0), 25);
    TestEqual(TEXT("Next goal at 25"), NextGoal(Goals, 25), 75);
    TestEqual(TEXT("All goals"), NextGoal(Goals, 200), 0);
    TestEqual(TEXT("Goals reached"), GoalsReached(Goals, 80), 2);

    TSharedPtr<FJsonObject> Body;
    FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(CreateBody(TEXT(" Bakı  Çayçıları "), TEXT("baku"), 1, 2, 3)), Body);
    TestTrue(TEXT("Create body"), Body.IsValid() && Body->GetStringField(TEXT("p_name")) == TEXT("Bakı Çayçıları")
        && Body->GetStringField(TEXT("p_city")) == TEXT("baku") && Body->GetNumberField(TEXT("p_motto")) == 3);
    TestEqual(TEXT("Empty list body"), ListBody(FString(), TEXT("  ")), FString(TEXT("{}")));

    TestEqual(TEXT("Home endpoint"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::ClubHome, FString()),
        FString(TEXT("/rest/v1/rpc/get_club_home")));
    TestEqual(TEXT("Kick endpoint"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::ClubKick, FString()),
        FString(TEXT("/rest/v1/rpc/kick_club_member")));
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominoClubsSubsystem.h"
#include "DominoClubsWidget.h"
#include "DominoPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "UObject/StrongObjectPtr.h"

namespace DominoClubsTestData
{
    // Shape produced by public.get_club_memories() (20261206110000_club_memories.sql), worst-case lengths.
    const TCHAR* MemoriesJson = TEXT(R"({"club":{"id":"a","name":"Yasamal Ustaları"},"totals":{"matches":1234,"wins":987},
        "plaque":{"user_id":"u1","name":"Əhməd Şükürov Məmmədoğlu","games":1234},
        "frames":[{"match_id":"m1","at":1796400000000,"winners":["Əhməd Şükürov Məmmədoğlu","Rəşad Qəhrəmanlı Bəşiroğlu"],"opponents":["Şəhriyar Ələkbərov","Gülnarə Məmmədzadə"]},
                  {"match_id":"m2","at":1796300000000,"winners":["Əhməd Şükürov Məmmədoğlu"],"opponents":["Kamran","Nigar"]},
                  {"match_id":"m3","at":1796200000000,"winners":["Rəşad"],"opponents":[]},
                  {"match_id":"m4","at":1796100000000,"winners":["too many"],"opponents":[]}],
        "trophies":[{"kind":"mvp","week_start":"2026-11-23","name":"Əhməd Şükürov Məmmədoğlu","points":150},
                    {"kind":"gold","week_start":"2026-11-23","name":null,"points":400},{"kind":"city","week_start":"2026-11-16","name":null,"points":90},
                    {"kind":"samovar_3","week_start":"2026-11-16","name":null,"points":160},{"kind":"full_table","week_start":"2026-11-09","name":null,"points":60},
                    {"kind":"silver","week_start":"2026-11-02","name":null,"points":300},{"kind":"bronze","week_start":"2026-10-26","name":null,"points":200},
                    {"kind":"bogus","week_start":"2026-10-19","name":null,"points":1},
                    {"kind":"samovar_1","week_start":"2026-10-19","name":null,"points":30}]})");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoClubMemoriesProtocolTest, "Dominonline.Clubs.Memories",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoClubMemoriesProtocolTest::RunTest(const FString&)
{
    FDominoClubMemories M;
    TestTrue(TEXT("memories parse"), DominoClubsProtocol::ParseMemories(DominoClubsTestData::MemoriesJson, M));
    TestTrue(TEXT("has club"), M.bValid && M.bHasClub && M.ClubName == TEXT("Yasamal Ustaları"));
    TestTrue(TEXT("totals"), M.Matches == 1234 && M.Wins == 987);
    TestTrue(TEXT("plaque"), M.bHasPlaque && M.PlaqueGames == 1234);
    if (!TestEqual(TEXT("at most three frames"), M.Frames.Num(), 3)) return false;
    TestEqual(TEXT("frame names"), M.Frames[0].Opponents.Num(), 2);
    if (!TestEqual(TEXT("unknown trophy kinds skipped, eight kept"), M.Trophies.Num(), 8)) return false;
    TestEqual(TEXT("mvp name"), M.Trophies[0].Name, FString(TEXT("Əhməd Şükürov Məmmədoğlu")));
    TestEqual(TEXT("short date"), DominoClubsProtocol::ShortDate(TEXT("2026-11-23")), FString(TEXT("23.11.2026")));
    FDominoClubMemories None;
    TestTrue(TEXT("no club parses"), DominoClubsProtocol::ParseMemories(TEXT(R"({"club":null})"), None) && None.bValid && !None.bHasClub);
    FDominoClubMemories Kept = M;
    TestFalse(TEXT("error rejected"), DominoClubsProtocol::ParseMemories(TEXT(R"({"error":"club_auth_required"})"), Kept));
    TestEqual(TEXT("error keeps prior memories"), Kept.Matches, 1234);
    for (const TCHAR* Key : { TEXT("The cafe remembers"), TEXT("Plaque on the favourite chair"), TEXT("Framed on the wall"), TEXT("Trophy wall"),
        TEXT("Club matches: %d · wins: %d"), TEXT("%d games for the club"), TEXT("Won") })
        TestTrue(TEXT("memories text translated"), DominoText::HasTranslation(Key));
    return true;
}

struct FDominoClubsTestAccessor
{
    static void Resize(UDominoClubsWidget& W, FIntPoint Size) { W.UpdateResponsiveLayout(Size); }
    static UDominoClubsWidget::EView View(const UDominoClubsWidget& W) { return W.View; }
    static const FString& PendingKick(const UDominoClubsWidget& W) { return W.PendingKick; }
    static bool ConfirmLeave(const UDominoClubsWidget& W) { return W.bConfirmLeave; }
    static FString Page(const UDominoClubsWidget& W) { return W.PageLabel->GetText().ToString(); }
    static void Next(UDominoClubsWidget& W) { W.NextPage(); }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoClubsWidgetTest, "Dominonline.Clubs.WidgetFitsAndFlows",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoClubsWidgetTest::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> Instance(NewObject<UGameInstance>(GEngine));
    Instance->InitializeForMinimalNetRPC(FName(*(TEXT("/Temp/DominoClubs_") + FGuid::NewGuid().ToString(EGuidFormats::Digits))));
    UWorld* World = Instance->GetWorld();
    auto* Player = NewObject<ULocalPlayer>(GEngine);
    Instance->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0));
    auto* Controller = World->SpawnActor<ADominoPlayerController>();
    Controller->Player = Player; Player->PlayerController = Controller; Controller->SetAsLocalPlayerController();
    UDominoClubsSubsystem* Clubs = Instance->GetSubsystem<UDominoClubsSubsystem>();
    if (!TestNotNull(TEXT("Clubs subsystem"), Clubs)) return false;

    // Worst case: 30 members with long names, 20 listed clubs, a long club name.
    FDominoClubHome Home;
    Clubs->ApplyHomeForTest(DominoClubsTestData::HomeJson);
    Home = Clubs->GetHome();
    Home.Club.Name = TEXT("Şüvəlan Çayçıları Ocağı");
    Home.Club.Members = 30;
    Home.LastWeekTrophies = { TEXT("gold"), TEXT("city"), TEXT("samovar_3"), TEXT("full_table"), TEXT("mvp") };
    Home.Members.Reset();
    for (int32 I = 0; I < 30; ++I)
        Home.Members.Add({ FString::Printf(TEXT("00000000-0000-4000-8000-%012d"), I + 1),
            FString::Printf(TEXT("Əhməd Şükürov Məmmədoğlu %d"), I), I == 0, I == 0, 150 - I });
    TArray<FDominoClubCard> List;
    for (int32 I = 0; I < 20; ++I)
    {
        FDominoClubCard Card; Card.Id = FString::FromInt(I); Card.Name = FString::Printf(TEXT("Mingəçevir Ustaları %02d"), I);
        Card.City = DominoClubsProtocol::CityKeys()[I % 16]; Card.Emblem = I % 8; Card.Color = I % 8; Card.Members = I == 3 ? 30 : 12;
        Card.WeekPoints = 300 - I; Card.Rank = I + 1; Card.Trophies.Gold = I % 3; List.Add(Card);
    }
    Clubs->SetStateForTest(Home, List);

    auto* Sheet = CreateWidget<UDominoClubsWidget>(Controller);
    TArray<TSharedRef<SWidget>> Live; Live.Add(Sheet->TakeWidget());
    Sheet->Configure(Clubs);
    FWidgetRenderer Renderer(true);
    auto CheckFits = [&](FIntPoint Size, const TCHAR* Screen)
    {
        TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
        const auto Slate = Sheet->TakeWidget();
        for (int32 Frame = 0; Frame < 4; ++Frame) { Renderer.DrawWidget(Target.Get(), Slate, FVector2D(Size), .1f); FlushRenderingCommands(); }
        int32 Scrolls = 0;
        Sheet->WidgetTree->ForEachWidget([&](UWidget* Child)
        {
            if (auto* Scroll = Cast<UScrollBox>(Child))
            {
                ++Scrolls;
                TestTrue(*FString::Printf(TEXT("%s %dx%d fits (scroll extent %.2f)"), Screen, Size.X, Size.Y, Scroll->GetScrollOffsetOfEnd()),
                    Scroll->GetScrollOffsetOfEnd() < 1.f);
            }
        });
        TestTrue(TEXT("Retained scroll container checked"), Scrolls > 0);
    };
    for (const FIntPoint Size : { FIntPoint(1280, 720), FIntPoint(720, 1280) })
    {
        FDominoClubsTestAccessor::Resize(*Sheet, Size);
        Clubs->SetStateForTest(Home, List);
        CheckFits(Size, TEXT("Club home"));
        TestEqual(TEXT("Members are paged"), FDominoClubsTestAccessor::Page(*Sheet), FString(Size.X > Size.Y ? TEXT("1 / 5") : TEXT("1 / 6")));
        FDominoClubsTestAccessor::Next(*Sheet); CheckFits(Size, TEXT("Club home page 2"));
        Sheet->Act(TEXT("kick"), Home.Members[1].UserId);
        TestEqual(TEXT("First tap only arms the kick"), FDominoClubsTestAccessor::PendingKick(*Sheet), Home.Members[1].UserId);
        Sheet->Act(TEXT("leave"));
        TestTrue(TEXT("First tap only arms leaving"), FDominoClubsTestAccessor::ConfirmLeave(*Sheet));
        TestTrue(TEXT("Another action disarms the kick"), FDominoClubsTestAccessor::PendingKick(*Sheet).IsEmpty());
        CheckFits(Size, TEXT("Leave confirmation"));
        Sheet->Act(TEXT("browse"));
        TestTrue(TEXT("Browse view"), FDominoClubsTestAccessor::View(*Sheet) == UDominoClubsWidget::EView::Browse);
        TestFalse(TEXT("Browse disarms leaving"), FDominoClubsTestAccessor::ConfirmLeave(*Sheet));
        Clubs->SetStateForTest(Home, List);
        CheckFits(Size, TEXT("Club table"));
        Sheet->Act(TEXT("filter_city"), TEXT("1"));
        Clubs->SetStateForTest(Home, List);
        CheckFits(Size, TEXT("Club table filtered"));
        Sheet->Act(TEXT("back"));
        TestTrue(TEXT("Back returns home"), FDominoClubsTestAccessor::View(*Sheet) == UDominoClubsWidget::EView::Home);
        Sheet->Act(TEXT("memories"));
        TestTrue(TEXT("Memories view"), FDominoClubsTestAccessor::View(*Sheet) == UDominoClubsWidget::EView::Memories);
        Clubs->ApplyMemoriesForTest(DominoClubsTestData::MemoriesJson);
        CheckFits(Size, TEXT("The cafe remembers"));
        Sheet->Act(TEXT("back"));
        TestTrue(TEXT("Back from memories returns home"), FDominoClubsTestAccessor::View(*Sheet) == UDominoClubsWidget::EView::Home);

        FDominoClubHome NoClub; Clubs->ApplyHomeForTest(DominoClubsTestData::NoClubJson); NoClub = Clubs->GetHome();
        Clubs->SetStateForTest(NoClub, List);
        CheckFits(Size, TEXT("Club intro"));
        Sheet->Act(TEXT("browse")); Clubs->SetStateForTest(NoClub, List);
        CheckFits(Size, TEXT("Club table with join buttons"));
        Sheet->Act(TEXT("create_view"));
        for (const TCHAR* Cycle : { TEXT("form_city"), TEXT("form_emblem"), TEXT("form_color"), TEXT("form_motto") }) Sheet->Act(Cycle, TEXT("-1"));
        CheckFits(Size, TEXT("Create club"));
        // A successful create/join refreshes into a club and lands on the club home.
        Clubs->SetStateForTest(Home, List);
        TestTrue(TEXT("Joining lands on home"), FDominoClubsTestAccessor::View(*Sheet) == UDominoClubsWidget::EView::Home);
    }
    Sheet->RemoveFromParent();
    FlushRenderingCommands();
    Instance->Shutdown();
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
