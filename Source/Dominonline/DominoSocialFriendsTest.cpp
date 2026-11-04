#if WITH_DEV_AUTOMATION_TESTS
#include "DominonlineSocialTypes.h"
#include "DominonlineSocialSubsystem.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/GameInstance.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialFriendsTest, "Dominonline.Social.FriendProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialFriendsTest::RunTest(const FString&)
{
    const FString Row = TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\",\"friend_id\":\"22222222-2222-4222-8222-222222222222\",\"display_name\":\"Əli\",\"level\":4,\"online\":true,\"status\":\"pending\",\"direction\":\"incoming\"}");
    TArray<FDominonlineSocialFriend> Friends;
    TestTrue(TEXT("incoming request identity and direction"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[") + Row + TEXT("]}"), Friends) && Friends.Num() == 1 && Friends[0].Direction == TEXT("incoming") && Friends[0].Level == 4 && Friends[0].bOnline);
    TestFalse(TEXT("duplicate identity rejected atomically"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[") + Row + TEXT(",") + Row + TEXT("]}"), Friends));
    TestFalse(TEXT("null row rejected"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[null]}"), Friends));
    TestFalse(TEXT("wrong direction cannot be actionable"), DominonlineSocialProtocol::ParseFriends((TEXT("{\"friends\":[") + Row + TEXT("]}")).Replace(TEXT("incoming"), TEXT("admin")), Friends));
    TestFalse(TEXT("string level rejected"), DominonlineSocialProtocol::ParseFriends((TEXT("{\"friends\":[") + Row + TEXT("]}")).Replace(TEXT("\"level\":4"), TEXT("\"level\":\"4\"")), Friends));
    TestTrue(TEXT("empty friend list valid"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[]}"), Friends) && Friends.IsEmpty());
    TArray<FDominonlineSocialInvite> Invites;
    TestTrue(TEXT("empty invite list valid"), DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[]}"), Invites));
    TestFalse(TEXT("malformed invite rejected"), DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[{}]}"), Invites));
    TestTrue(TEXT("existing account display names support 64 characters"), DominonlineSocialProtocol::ValidName(FString::ChrN(64, TEXT('A'))));
    TestFalse(TEXT("names above the account contract rejected"), DominonlineSocialProtocol::ValidName(FString::ChrN(65, TEXT('A'))));
    // Game-instance subsystems must be outered to a game instance.
    TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(GameInstance.Get()));
    TestFalse(TEXT("uninitialized/guest cannot send account social actions"), Social->IsAvailable());
    return true;
}
#endif
