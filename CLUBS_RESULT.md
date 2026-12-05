# Məhəllə klubları + həftəlik klub döyüşü: result (item 10)

**Qısa (sahib üçün):** Oyunçu öz şəhərindən kluba qoşulur və ya klub açır. Hər bitən onlayn oyun klubuna xal qazandırır. Hər həftə (bazar ertəsi, Bakı vaxtı) ən yaxşı klublar kubok və bayraq qazanır. Bunlar yalnız bəzəkdir: pul yoxdur, qumar yoxdur. Kiçik klublar üçün də hədəf var: hər həftə samovarları doldurmaq.

Status:
- SQL and PGlite tests: done and green.
- Client C++ and tests: written, **not built** (the main session builds).
- The `SendClubRequest` bridge is now in `DominonlineAccountSubsystem.h/.cpp` (added with the main session's OK).
- Nothing was committed, pushed, `db push`ed or deployed.

## Design

### Clubs
- **Membership:** only a signed-in player (not a guest, not banned) can join. One club per player.
- **Club card:** a city (16 options, from Bakı to Digər), an emblem (8), a banner colour (8) and a motto (8 preset Azerbaijani mottos, so there is no free text to moderate beyond the name).
- **Name rules:** 3–24 letters, digits, spaces or `.'-`. Names are unique ignoring case. Names that impersonate staff (admin, moderator, dominonline, support, official) are blocked.
- **Size:** at most 30 members. Opening a club is free.
- **Club head:** the creator. The head can remove a member, who is then barred from that club for 7 days. When the head leaves (or deletes their account), the longest-serving member becomes head. When the last member leaves, the club is dissolved.
- **Anti club-hopping:** after leaving a club, a player must wait 12 hours before joining or opening another.
- **Moderation:** an admin can delete a club with `public.admin_remove_club(id)`. There is no in-app admin UI for this yet.

### Points
Points come from a statement trigger on `dominonline_private.online_match_participants`, so `record_online_match_result` is untouched. A match scores only when there are humans on **both** teams; friends-vs-bots and matches against bots only never score. For each player in a club:

| Event | Points |
|---|---|
| Finished game | 1 |
| Win | +2 |
| "Məhəllə cütlüyü": your partner is from your own club | +1 |
| "Derbi": you beat a member of another club | +1 |

Limits:
- Playing against your own club-mate scores **0** for both, so a club cannot farm itself.
- At most 20 scored matches per player per Baku day.
- Points stay with the club where they were earned, even if the player leaves later.
- If the scorer ever fails, it only logs a warning. The match result is still recorded (this is tested).

### Weekly war
Weeks run from Monday 00:00 Asia/Baku. Past weeks are finalized lazily and idempotently the first time anyone opens the clubs screen. Each week can award these cosmetic trophies:
- **Podium:** gold, silver and bronze cups for the overall top 3 (minimum 10 points).
- **City champion flag:** the top club in each city (minimum 10 points; "Digər" is excluded). This lets small cities win something.
- **Samovar goals** (for small clubs): copper at 25 points, silver at 75 and golden at 150. Three active players reach copper easily.
- **"Tam stol":** 4 or more different members scored that week.
- **"Həftənin ustası":** each club's top scorer (minimum 5 points).

### Screens
- **Entry:** a "Məhəllə klubları / Həftəlik klub döyüşü" button on the right side of the "Your record" card in the Klub hub (`BuildClubControls`, Achievements panel). It adds no extra height. Guests are told to sign in.
- **Clubs sheet** (`UDominoClubsWidget`), with three views. Each view is paged to fit 1280×720 and 720×1280 without scrolling:
  1. **My club:**
     - a banner (emblem disc, name, city, members, motto);
     - rank chips (overall and city);
     - this week's points;
     - the next samovar goal and time left;
     - the three samovar chips;
     - the trophy shelf;
     - last week's result;
     - a one-line rules reminder;
     - a paged member list with weekly points (the head sees Remove → "Sure?");
     - a two-tap "Leave club" button.
  2. **Club table / browse:** search by name, a city filter (◀ ▶), and paged rows (rank, emblem, name, city, members, points, trophies) with **Join** buttons.
  3. **Create:** a name box, ◀ ▶ selectors for city, emblem, colour and motto, and a live banner preview.

### Extra ideas I added
- The "Məhəllə cütlüyü" and "derbi" bonuses reward playing together and playing other clubs.
- A city champion flag every week, so Gəncə or Şəki can win without beating Bakı.
- Samovar goals: fixed, achievable weekly targets for small clubs.
- The "Tam stol" badge for getting 4 different members to play.
- "Həftənin ustası" (MVP) per club.
- Preset Azerbaijani mottos instead of free text, so there is less to moderate.
- Two-tap confirmations for leaving and for removing a member.

## Files

New:
- `supabase/migrations/20261202100000_neighbourhood_clubs.sql`: tables, trigger, finalizer and RPCs. The RPCs are `get_club_home`, `list_clubs`, `create_club`, `join_club`, `leave_club`, `kick_club_member` and `admin_remove_club`.
- `supabase/tests/run-local-clubs.cjs`
- `Source/Dominonline/DominoClubsTypes.h/.cpp`: protocol, parsing, validation, cities and mottos.
- `Source/Dominonline/DominoClubsSubsystem.h/.cpp`: game-instance subsystem (state, requests, show/hide).
- `Source/Dominonline/DominoClubsWidget.h/.cpp`: the sheet.
- `Source/Dominonline/DominoClubsTest.cpp`: `Dominonline.Clubs.Protocol` and `Dominonline.Clubs.WidgetFitsAndFlows`.

Edited:
- `Source/Dominonline/DominonlineAccountServices.h`: appended `ClubHome, ClubList, ClubCreate, ClubJoin, ClubLeave, ClubKick` before `ProfileRename`.
- `Source/Dominonline/DominonlineAccountServices.cpp`: added their RPC paths.
- `Source/Dominonline/DominoClubMenu.cpp`: entry button and `HandleNeighbourhoodClubsClicked`.
- `Source/Dominonline/DominoMainMenuWidget.h`: `HandleNeighbourhoodClubsClicked` and `NeighbourhoodClubsButton`.
- `Source/Dominonline/DominonlineAccountSubsystem.h/.cpp`: `SendClubRequest` (whitelist `ClubHome`..`ClubKick`).
- `Source/Dominonline/DominoTextCatalogUi.inl`: 101 new strings with Azerbaijani translations. I checked that none of them collides with an existing key.

## How to test

```
node supabase/tests/run-local-clubs.cjs Saved/GoogleSignin/pglite-deps
node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
node supabase/tests/run-local-social.cjs Saved/GoogleSignin/pglite-deps
node supabase/tests/run-local-friend-rivalry.cjs Saved/GoogleSignin/pglite-deps
```

Results on 2026-12-01:
- clubs: 13/13 PASS groups;
- economy-audit: 418 passed, 0 failed (it applies every migration, including this one);
- social: 250 passed, 0 failed;
- friend-rivalry: all PASS.

Unreal (after the build): `Automation RunTests Dominonline.Clubs`.

## Needs the main session

1. **Bridge: DONE** (added with the main session's OK; the header was edited once). For reference, this is what was added.

   In `DominonlineAccountSubsystem.h`, next to `SendPushRequest`:
   ```cpp
   /** Məhəllə klubları: home, list, create, join, leave, kick (DominoClubsSubsystem). */
   TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendClubRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
   ```
   In `DominonlineAccountSubsystem.cpp`:
   ```cpp
   TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendClubRequest(
       EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
   {
       const bool bAllowed=Kind>=EDominonlineAccountRequest::ClubHome && Kind<=EDominonlineAccountRequest::ClubKick;
       if (!bAllowed || !IsReady() || IsBusy() || !Transport.IsValid() || Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
       { Completion({false,0,FString()}); return nullptr; }
       const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
       return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,
           [Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& Result)
           { if(Weak.IsValid() && Weak->Generation==Stamp) Completion(Result); });
   }
   ```
2. **Build** and run `Dominonline.Clubs.*`, `Dominonline.UI.NoScrollPages` and the existing main-menu and account tests.
3. **Rendered checks** (phone and PIE, landscape and portrait):
   - the clubs sheet with long Azerbaijani names;
   - the **Achievements panel**, which now has a 220 px button beside the stats text. In portrait the stats lines wrap more, so check that the panel still fits without scrolling.
4. **Recommended follow-ups (owned by others):**
   - a home tile in `DominoCafeMenu.cpp`, because the Klub hub entry is easy to miss;
   - the club emblem on the HUD and seat badges, and a "+5 for Yasamal Ustaları" line on the match-end screen (HUD and match-end are not mine to edit);
   - a push notification when weekly trophies are awarded;
   - admin UI for `admin_remove_club`.
5. **Owner OK needed** for `supabase db push` of `20261202100000_neighbourhood_clubs.sql` and for commit.
