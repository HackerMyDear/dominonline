# Player-hosted friend room directory

The migration `supabase/migrations/20261013140000_player_hosted_friend_rooms.sql` adds a small authenticated Supabase directory. A player's device still runs the Unreal listen server and owns its gameplay. These rooms do not grant rewards, alter player economy, allocate a dedicated server, or authorize tournament results.

Every RPC uses an authenticated access token over HTTPS. The database derives the caller from `auth.uid()`; the client cannot supply an owner. The private room and attempt tables have RLS enabled and direct table access revoked for `anon`, `authenticated`, and `service_role`. Only authenticated callers can execute the public RPC functions.

## RPC contract

- `create_friend_room(p_name text, p_password text, p_host text, p_port integer, p_encryption_reference text, p_encryption_key text)` returns `{id,name,code,expires_at}`. Names are trimmed and contain 1–40 characters. Passwords contain 4–32 characters, at most 72 UTF-8 bytes, with no control characters; a simple password such as `1234` is allowed. The password is stored as bcrypt at cost 10. The host is an IPv4 address or DNS hostname, the port is 1024–65535, the reference is 32 lowercase hexadecimal characters, and the AES key is 64 lowercase hexadecimal characters (32 bytes).
- `list_friend_rooms(p_search text default '')` returns `{rooms:[{id,name,code,host_display_name,player_count,status,expires_at}]}`. Search matches literal case-insensitive substrings of name or short code and accepts up to 64 characters. At most 50 current rooms are returned, newest first. Summaries expose no host address, password hash, encryption reference or AES key.
- `join_friend_room(p_code text, p_password text)` accepts a case-insensitive, trimmed six-character code. After checking the password it returns `{id,name,code,host,port,encryption_reference,encryption_key,expires_at}`. The endpoint and key should be held in memory and passed into the encrypted Unreal travel path. Never display them in an invitation, print the response, write it to analytics, or put the key in a travel URL.
- `update_friend_room(p_room_id uuid, p_player_count integer, p_status text)` is available only to the owner. It accepts 1–4 players and `open` or `playing`, refreshes the room's lease, and returns `{id,player_count,status,expires_at}`. The host should call it after the listen driver starts, every 20–30 seconds, and immediately on a player count or match status change.
- `close_friend_room(p_room_id uuid)` removes the owner's room, AES key, password hash and join-attempt rows. It returns `{id,closed:true}` and is idempotent after removal. Close when the host leaves its room, returns to the menu, or shuts down normally.

Create uses private status `starting`: the advertisement is hidden and cannot be joined until the host's first successful `update_friend_room(...,'open')` after its network driver starts. The public status values are `open` and `playing`. Full (four players) and playing rooms can be listed but cannot release a join key. Host occupancy is the listen server's reported count; a join RPC does not reserve a seat. The Unreal server must still reject excess simultaneous connections.

The room lease expires after 90 seconds without an owner heartbeat. Expired rooms cannot be revived; make a new room after a timeout. Heartbeats are capped at eight hours after creation to match the host's transport-key lifetime. Expired rows are removed opportunistically during listing and on the owner's next creation, and an expired owner update also deletes its row. A host can advertise only one room at a time.

The code uses six independently random characters from `ABCDEFGHJKLMNPQRSTUVWXYZ23456789`, avoiding ambiguous `0`, `1`, `I` and `O`. It identifies the room and contains no credential. Invitations can say `Otaq: Dostlar masası. Kod: ABC234. Oyunda Dost otaqları bölməsindən qoşul.` The host shares the room password directly with friends.

## Errors and throttling

RPC application failures are JSON objects such as `{"error":"friend_room_wrong_password"}` returned with HTTP 200. The client must inspect `error` before parsing success fields. Standard PostgREST errors still apply to missing authorization, unavailable RPCs, and network failures.

Errors are `friend_room_auth_required`, `friend_room_name_invalid`, `friend_room_password_invalid`, `friend_room_address_invalid`, `friend_room_transport_invalid`, `friend_room_already_hosting`, `friend_room_create_failed`, `friend_room_search_invalid`, `friend_room_code_invalid`, `friend_room_unavailable`, `friend_room_playing`, `friend_room_full`, `friend_room_wrong_password`, `friend_room_rate_limited`, `friend_room_update_invalid`, and `friend_room_owner_required`. A rate limit response also contains `retry_after_seconds`.

Five wrong passwords within a 60-second window block that account's attempts on that room for 60 seconds. The counter is committed on a wrong password response. Raising a PostgreSQL exception here would roll back the counter, so these errors intentionally return JSON. A correct password after the block/window expires clears the counter. Multiple accounts can bypass an account-level limit; this is a casual friend-room directory, with no claim of strict per-device or global abuse prevention.

## Network limits

Supabase transfers room metadata and encryption material over HTTPS. Game packets still travel directly to the host's Unreal UDP endpoint. The supplied host address must be reachable by each invited player. A LAN address works for peers on the same Wi-Fi. For another network, configure a reachable public host/address and UDP forwarding (usually port 7777); CGNAT may require an external relay or VPN. The directory does not infer a public IP from unverified HTTP forwarding headers or supply NAT traversal.

Room passwords gate acquisition of the shared transport key. They are not individually signed gameplay admission tickets. A friend who received the key can reuse or share it while the host still accepts it. Starting a new room creates a new transport key; closing the directory entry alone is not a replacement for shutting down the listen server.

## Local validation

Run `node supabase/tests/run-local-friend-rooms.cjs Saved/GoogleSignin/pglite-deps` from the project directory when the existing PGlite 0.5.8 dependency is available. This applies the exact SQL migration to an isolated PostgreSQL database with real `pgcrypto`, then checks privileges, identity guards, validation, startup publication, bcrypt storage, secret-free listing, persisted password throttling, host ownership, full/playing rejection, expiry and closure. No hosted database is touched. Multi-connection contention and real Supabase HTTP/proxy behavior require a separate live validation before rollout.

After applying the migration, an administrator can run `supabase/tests/friend_rooms.sql` against the linked hosted database. It uses the existing `dominonline.dost1@example.com` and `dominonline.dost2@example.com` identities, creates a transient room, checks real database privileges and the password/lifecycle contract, and rolls back the entire transaction. Auth users, profile data and account passwords are untouched. Run it before those accounts are hosting a real room. Record the migration in the Supabase migration ledger as part of deployment; executing raw SQL alone does not update that ledger. A separate authenticated HTTP check is still needed to confirm PostgREST schema exposure and the Unreal client request shape.

`supabase/tests/test_friend_rooms_live.cjs` provides that HTTPS check. Set the four existing accounts' password in the process environment variable `DOMINONLINE_FRIEND_ACCOUNT_PASSWORD` and run the script from the project directory. It signs in all four test users, creates one transient room, verifies the RPC contract through real Auth/PostgREST requests, and closes the room in `finally`. Its saved evidence contains success/failure status only, with no access tokens, passwords, hashes or encryption material.

## Deployment evidence, 13 October 2026

Version `20261013140000` was applied to linked project `cgrwidizrbruqaturueb` together with its `supabase_migrations.schema_migrations` record in one transaction. The ledger's recorded source was verified against the exact local migration body. Only this migration was applied.

The isolated PostgreSQL test passed ten contract groups. The hosted rollback SQL passed. Real HTTPS checks passed for all four existing test accounts, including anonymous denial, starting-state hiding, owner-only updates, secret-free list/search, password-gated matching AES material for all three friends, persisted throttling, and full/playing rejection. The transient room was closed. A final database query confirmed zero room rows, zero join-attempt rows, and exactly one ledger record for the migration version.

Safe evidence is saved under `Saved/FriendRoomsValidation/`: `deployment-result.json`, `hosted-rollback-result.json`, `live-rest-result.json`, and `post-rest-cleanup-result.json`. These checks cover the backend directory; they do not establish live Unreal UDP connectivity between phones or across routers.
