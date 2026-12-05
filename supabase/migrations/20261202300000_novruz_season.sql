-- Item 12 of OYUN_YENILIKLER_PLANI.md: data-driven cosmetic seasons, starting with Novruz 2027.
--   * Seasons, tiers and community stages are rows: a future season ("Bakı gecələri") is only new data.
--   * Progress (XP) comes from finished online matches, finished computer matches and claimed daily tasks,
--     through AFTER triggers on private tables. public.record_online_match_result is NOT redefined.
--   * Rewards are cosmetics only. The premium track unlocks by owning the season's pass item, bought through the
--     existing purchase_cosmetic_with_coins flow (coins move only inside apply_coins there).
--   * The community goal counts finished matches of every player; when a stage fills, everyone who played in the
--     season can claim its cosmetic.
begin;

insert into public.cosmetic_categories(category, display_name, sort_order) values
    ('tile_back', 'Daş arxası', 70), ('table_cloth', 'Süfrə', 80),
    ('table_decor', 'Masa bəzəyi', 90), ('season_pass', 'Mövsüm keçidi', 100)
on conflict (category) do nothing;

create table public.season_definitions (
    season_key text primary key check (season_key ~ '^[a-z][a-z0-9_]{2,47}$'),
    title text not null check (length(title) between 1 and 80),
    subtitle text check (length(subtitle) <= 200),
    starts_at timestamptz not null,
    ends_at timestamptz not null,
    claim_until timestamptz not null,
    tier_xp integer not null check (tier_xp between 10 and 10000),
    max_tier integer not null check (max_tier between 1 and 100),
    xp_online_finish integer not null default 20 check (xp_online_finish between 0 and 1000),
    xp_online_win integer not null default 15 check (xp_online_win between 0 and 1000),
    xp_offline_finish integer not null default 10 check (xp_offline_finish between 0 and 1000),
    xp_offline_win integer not null default 5 check (xp_offline_win between 0 and 1000),
    xp_daily_task integer not null default 25 check (xp_daily_task between 0 and 1000),
    daily_match_xp_cap integer not null default 300 check (daily_match_xp_cap between 0 and 100000),
    -- ISO weekday (1 = Monday) whose match XP and cap are multiplied; null = no bonus day.
    bonus_weekday smallint check (bonus_weekday between 1 and 7),
    bonus_multiplier smallint not null default 1 check (bonus_multiplier between 1 and 5),
    premium_item_key text references public.cosmetic_items(item_key),
    -- Presentation-only data for the client: chapters, palette, music cue.
    theme jsonb not null default '{}'::jsonb check (jsonb_typeof(theme) = 'object' and octet_length(theme::text) <= 8192),
    is_enabled boolean not null default true,
    check (starts_at < ends_at and ends_at <= claim_until)
);
-- Two enabled seasons may not earn XP at the same moment.
create function dominonline_private.season_no_overlap() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    if new.is_enabled and exists (select 1 from public.season_definitions s where s.is_enabled
        and s.season_key <> new.season_key and s.starts_at < new.ends_at and new.starts_at < s.ends_at) then
        raise exception 'season_overlap';
    end if;
    return new;
end $$;
revoke all on function dominonline_private.season_no_overlap() from public, anon, authenticated, service_role;
create trigger season_no_overlap before insert or update on public.season_definitions
    for each row execute function dominonline_private.season_no_overlap();

create table public.season_tiers (
    season_key text not null references public.season_definitions(season_key) on delete cascade,
    track text not null check (track in ('free', 'premium')),
    tier integer not null check (tier >= 1),
    item_key text not null references public.cosmetic_items(item_key),
    primary key (season_key, track, tier)
);
create table public.season_community_stages (
    season_key text not null references public.season_definitions(season_key) on delete cascade,
    stage integer not null check (stage between 1 and 20),
    target bigint not null check (target >= 1),
    title text not null check (length(title) between 1 and 120),
    item_key text not null references public.cosmetic_items(item_key),
    primary key (season_key, stage)
);
create table dominonline_private.season_progress (
    season_key text not null references public.season_definitions(season_key) on delete cascade,
    user_id uuid not null references public.profiles(id) on delete cascade,
    xp integer not null default 0 check (xp >= 0),
    matches integer not null default 0 check (matches >= 0),
    wins integer not null default 0 check (wins >= 0),
    xp_day date,
    day_match_xp integer not null default 0 check (day_match_xp >= 0),
    updated_at timestamptz not null default now(),
    primary key (season_key, user_id)
);
create table dominonline_private.season_xp_events (
    season_key text not null references public.season_definitions(season_key) on delete cascade,
    user_id uuid not null references public.profiles(id) on delete cascade,
    source text not null check (source in ('online', 'offline', 'task')),
    reference text not null check (length(reference) between 1 and 128),
    xp integer not null check (xp >= 0),
    created_at timestamptz not null default now(),
    primary key (season_key, user_id, source, reference)
);
create table dominonline_private.season_community (
    season_key text primary key references public.season_definitions(season_key) on delete cascade,
    progress bigint not null default 0 check (progress >= 0)
);
create table dominonline_private.season_claims (
    season_key text not null references public.season_definitions(season_key) on delete cascade,
    user_id uuid not null references public.profiles(id) on delete cascade,
    kind text not null check (kind in ('free', 'premium', 'community')),
    tier integer not null,
    item_key text not null,
    claimed_at timestamptz not null default now(),
    primary key (season_key, user_id, kind, tier)
);
create index season_xp_events_user on dominonline_private.season_xp_events(user_id);
create index season_claims_user on dominonline_private.season_claims(user_id);
create index season_progress_user on dominonline_private.season_progress(user_id);

alter table public.season_definitions enable row level security;
alter table public.season_tiers enable row level security;
alter table public.season_community_stages enable row level security;
alter table dominonline_private.season_progress enable row level security;
alter table dominonline_private.season_xp_events enable row level security;
alter table dominonline_private.season_community enable row level security;
alter table dominonline_private.season_claims enable row level security;
revoke all on public.season_definitions, public.season_tiers, public.season_community_stages from public, anon, authenticated;
revoke all on dominonline_private.season_progress, dominonline_private.season_xp_events,
    dominonline_private.season_community, dominonline_private.season_claims from public, anon, authenticated, service_role;
grant select on public.season_definitions, public.season_tiers, public.season_community_stages to authenticated;
grant all on public.season_definitions, public.season_tiers, public.season_community_stages to service_role;
create policy season_definitions_read on public.season_definitions for select to authenticated using (is_enabled);
create policy season_tiers_read on public.season_tiers for select to authenticated using (true);
create policy season_community_stages_read on public.season_community_stages for select to authenticated using (true);

-- ---------------------------------------------------------------- Novruz 2027 catalog
-- Season rewards are never sold for coins (is_purchasable_with_coins=false); only the pass is.
-- metadata.base_mesh lets the client draw a seasonal drink/snack with an existing table-prop mesh until art lands.
insert into public.cosmetic_items(item_key, display_name, description, category, rarity, required_level, coin_price,
    is_purchasable_with_coins, is_giftable, sort_order, metadata) values
 ('season_novruz_2027_pass', 'Novruz keçidi 2027', 'Novruz mövsümünün bəzəkli yolunu açır. Yalnız görünüş verir, oyuna təsir etmir.', 'season_pass', 'epic', 1, 2500, true, false, 1000,
  '{"season":"novruz_2027","season_pass":true,"sale_from":"2027-02-23T00:00:00+04:00","sale_to":"2027-03-31T23:59:59+04:00"}'),
 -- free track
 ('badge_novruz_2027', 'Novruz 2027', 'Novruz mövsümündə oynayanların nişanı.', 'badge', 'common', 1, null, false, false, 1001,
  '{"season":"novruz_2027","tint":"#7FB548"}'),
 ('name_novruz_semeni', 'Səməni yaşılı', 'Təzə səməni rəngində ad.', 'name_style', 'uncommon', 1, null, false, false, 1002,
  '{"season":"novruz_2027","text_color":"#9BD46A","outline_color":"#1E3311","outline_strength":1,"glow_strength":0,"animated":false}'),
 ('drink_novruz_armudu', 'Bayram armudusu', 'Qırmızı lentli armudu stəkanda bayram çayı.', 'drink', 'uncommon', 1, null, false, false, 1003,
  '{"season":"novruz_2027","base_mesh":"drink_classic_tea","tint":"#C8352B"}'),
 ('snack_novruz_shekerbura', 'Şəkərbura boşqabı', 'Naxışı əllə vurulmuş şəkərbura.', 'snack', 'uncommon', 1, null, false, false, 1004,
  '{"season":"novruz_2027","base_mesh":"snack_sugar_bowl","tint":"#E9C98B"}'),
 ('tile_back_novruz_su', 'Su çərşənbəsi daşları', 'Daşların arxasında axar su naxışı.', 'tile_back', 'rare', 1, null, false, false, 1005,
  '{"season":"novruz_2027","pattern":"su","tint":"#2F7FB8"}'),
 ('decor_novruz_semeni', 'Səməni', 'Qırmızı lentli səməni masanın ortasında.', 'table_decor', 'rare', 1, null, false, false, 1006,
  '{"season":"novruz_2027","prop":"semeni","tint":"#6FBF3A"}'),
 ('snack_novruz_qogal', 'Qoğal boşqabı', 'İsti, zirəli qoğal.', 'snack', 'rare', 1, null, false, false, 1007,
  '{"season":"novruz_2027","base_mesh":"snack_lokum","tint":"#D9A45B"}'),
 ('tile_back_novruz_od', 'Od çərşənbəsi daşları', 'Daşların arxasında tonqal alovu.', 'tile_back', 'rare', 1, null, false, false, 1008,
  '{"season":"novruz_2027","pattern":"od","tint":"#E0622B"}'),
 ('cloth_novruz_kelaghayi', 'Kəlağayı süfrə', 'Buta naxışlı ipək kəlağayı masanın üstündə.', 'table_cloth', 'epic', 1, null, false, false, 1009,
  '{"season":"novruz_2027","cloth":"kelaghayi","tint":"#8E1F2F"}'),
 ('title_novruz_bahar', 'Baharın müjdəçisi', 'Novruz yolunu sona çatdıranların titulu.', 'title', 'epic', 1, null, false, false, 1010,
  '{"season":"novruz_2027"}'),
 ('decor_novruz_tonqal', 'Kiçik tonqal', 'Masanın kənarında yanan kiçik bayram tonqalı.', 'table_decor', 'legendary', 1, null, false, false, 1011,
  '{"season":"novruz_2027","prop":"tonqal","tint":"#F08A24"}'),
 -- premium track
 ('decor_novruz_xoncha', 'Bayram xonçası', 'Səməni, şam, boyanmış yumurta və şirniyyatla dolu xonça.', 'table_decor', 'epic', 1, null, false, false, 1101,
  '{"season":"novruz_2027","prop":"xoncha","tint":"#C9A227"}'),
 ('tile_back_novruz_yel', 'Yel çərşənbəsi daşları', 'Daşların arxasında yaz küləyi.', 'tile_back', 'rare', 1, null, false, false, 1102,
  '{"season":"novruz_2027","pattern":"yel","tint":"#9FC7D9"}'),
 ('drink_novruz_naxish_glass', 'Naxışlı bayram stəkanı', 'Qızılı xətli, naxışlı armudu stəkan.', 'drink', 'epic', 1, null, false, false, 1103,
  '{"season":"novruz_2027","base_mesh":"drink_lemon_tea","tint":"#D8B04A"}'),
 ('name_novruz_tonqal', 'Tonqal adı', 'Alov kimi parlayan ad.', 'name_style', 'epic', 1, null, false, false, 1104,
  '{"season":"novruz_2027","text_color":"#FFB347","outline_color":"#5A1A08","outline_strength":2,"glow_strength":0.6,"animated":true}'),
 ('snack_novruz_paxlava', 'Bayram paxlavası', 'Badamlı, ballı Bakı paxlavası.', 'snack', 'epic', 1, null, false, false, 1105,
  '{"season":"novruz_2027","base_mesh":"snack_lokum","tint":"#C98A3A"}'),
 ('decor_novruz_shamlar', 'Xonça şamları', 'Hər oyunçu üçün bir şam yanır.', 'table_decor', 'epic', 1, null, false, false, 1106,
  '{"season":"novruz_2027","prop":"shamlar","tint":"#FFE3A3"}'),
 ('tile_back_novruz_torpaq', 'Torpaq çərşənbəsi daşları', 'Daşların arxasında oyanan torpaq və cücərti.', 'tile_back', 'epic', 1, null, false, false, 1107,
  '{"season":"novruz_2027","pattern":"torpaq","tint":"#8A5A2B"}'),
 ('badge_novruz_kosa', 'Kosa', 'Kosa-kosa oyununun şən nişanı.', 'badge', 'epic', 1, null, false, false, 1108,
  '{"season":"novruz_2027","tint":"#B9852F"}'),
 ('cloth_novruz_tirme', 'Tirmə süfrə', 'Qırmızı-qızılı tirmə parça.', 'table_cloth', 'legendary', 1, null, false, false, 1109,
  '{"season":"novruz_2027","cloth":"tirme","tint":"#6E1420"}'),
 ('title_novruz_xoncha_ustasi', 'Xonça ustası', 'Bayram yolunun tam sahibi.', 'title', 'legendary', 1, null, false, false, 1110,
  '{"season":"novruz_2027"}'),
 ('tile_back_novruz_qizil', 'Qızıl Novruz daşları', 'Dörd çərşənbənin naxışı bir yerdə, qızılı parıltı ilə.', 'tile_back', 'legendary', 1, null, false, false, 1111,
  '{"season":"novruz_2027","pattern":"qizil","tint":"#E8BE62","animated":true}'),
 -- community stages
 ('badge_novruz_birlik', 'Birlik səmənisi', 'Çayxananı birlikdə bəzəyənlərin nişanı.', 'badge', 'rare', 1, null, false, false, 1201,
  '{"season":"novruz_2027","community":true,"tint":"#7FB548"}'),
 ('decor_novruz_samovar', 'Birlik samovarı', 'Bütün çayxananın birlikdə qazandığı mis samovar.', 'table_decor', 'epic', 1, null, false, false, 1202,
  '{"season":"novruz_2027","community":true,"prop":"samovar","tint":"#B87333"}'),
 ('tile_back_novruz_birlik', 'Birlik naxışı', 'Hamının əl izi olan daş arxası.', 'tile_back', 'legendary', 1, null, false, false, 1203,
  '{"season":"novruz_2027","community":true,"pattern":"birlik","tint":"#C9A227"}');

-- Dates are Baku time (+04). XP earns from the first Tuesday (Su çərşənbəsi) to the end of March;
-- claims stay open two more weeks.
insert into public.season_definitions(season_key, title, subtitle, starts_at, ends_at, claim_until, tier_xp, max_tier,
    daily_match_xp_cap, bonus_weekday, bonus_multiplier, premium_item_key, theme) values
 ('novruz_2027', 'Novruz', 'Çərşənbələrdən bayrama: çayxananı birlikdə bəzəyək.',
  '2027-02-23T00:00:00+04:00', '2027-04-01T00:00:00+04:00', '2027-04-15T00:00:00+04:00',
  120, 30, 300, 2, 2, 'season_novruz_2027_pass',
  '{"palette":{"primary":"#7FB548","accent":"#C8352B","gold":"#E8BE62"},
    "music":"novruz_cafe",
    "chapters":[
      {"key":"su","title":"Su çərşənbəsi","starts_at":"2027-02-23T00:00:00+04:00"},
      {"key":"od","title":"Od çərşənbəsi","starts_at":"2027-03-02T00:00:00+04:00"},
      {"key":"yel","title":"Yel çərşənbəsi","starts_at":"2027-03-09T00:00:00+04:00"},
      {"key":"torpaq","title":"Torpaq çərşənbəsi","starts_at":"2027-03-16T00:00:00+04:00"},
      {"key":"bayram","title":"Novruz bayramı","starts_at":"2027-03-20T00:00:00+04:00"}]}');
insert into dominonline_private.season_community(season_key) values ('novruz_2027');
insert into public.season_tiers(season_key, track, tier, item_key) values
 ('novruz_2027','free',1,'badge_novruz_2027'), ('novruz_2027','free',3,'name_novruz_semeni'),
 ('novruz_2027','free',5,'drink_novruz_armudu'), ('novruz_2027','free',8,'snack_novruz_shekerbura'),
 ('novruz_2027','free',11,'tile_back_novruz_su'), ('novruz_2027','free',14,'decor_novruz_semeni'),
 ('novruz_2027','free',17,'snack_novruz_qogal'), ('novruz_2027','free',20,'tile_back_novruz_od'),
 ('novruz_2027','free',24,'cloth_novruz_kelaghayi'), ('novruz_2027','free',27,'title_novruz_bahar'),
 ('novruz_2027','free',30,'decor_novruz_tonqal'),
 ('novruz_2027','premium',1,'decor_novruz_xoncha'), ('novruz_2027','premium',4,'tile_back_novruz_yel'),
 ('novruz_2027','premium',7,'drink_novruz_naxish_glass'), ('novruz_2027','premium',10,'name_novruz_tonqal'),
 ('novruz_2027','premium',13,'snack_novruz_paxlava'), ('novruz_2027','premium',16,'decor_novruz_shamlar'),
 ('novruz_2027','premium',19,'tile_back_novruz_torpaq'), ('novruz_2027','premium',22,'badge_novruz_kosa'),
 ('novruz_2027','premium',25,'cloth_novruz_tirme'), ('novruz_2027','premium',28,'title_novruz_xoncha_ustasi'),
 ('novruz_2027','premium',30,'tile_back_novruz_qizil');
-- "Kafeni birlikdə bərpa edək": one unit per finished match by any player. Tune targets with an UPDATE.
insert into public.season_community_stages(season_key, stage, target, title, item_key) values
 ('novruz_2027', 1, 5000, 'Qapıya səməni qoyuldu', 'badge_novruz_birlik'),
 ('novruz_2027', 2, 15000, 'Samovar yenidən qaynadı', 'decor_novruz_samovar'),
 ('novruz_2027', 3, 40000, 'Çayxana bayram işıqlarına büründü', 'tile_back_novruz_birlik');

-- ---------------------------------------------------------------- engine
create function dominonline_private.season_earning_at(p_at timestamptz)
returns public.season_definitions language sql stable security definer set search_path = '' as $$
    select s.* from public.season_definitions s
    where s.is_enabled and s.starts_at <= p_at and p_at < s.ends_at
    order by s.starts_at desc limit 1
$$;

-- Idempotent per (season, user, source, reference). Match XP obeys the daily cap (Baku day);
-- the bonus weekday multiplies both the XP and the cap. Returns the XP actually added.
create function dominonline_private.season_award(p_user uuid, p_source text, p_reference text, p_won boolean)
returns integer language plpgsql security definer set search_path = '' as $$
declare
    s public.season_definitions; p dominonline_private.season_progress;
    today date := (now() at time zone 'Asia/Baku')::date; mult integer := 1; base integer; cap integer; award integer;
    is_match boolean := p_source in ('online', 'offline');
begin
    if p_user is null or dominonline_private.is_user_anonymous(p_user) or dominonline_private.is_user_banned(p_user)
       or not exists (select 1 from public.profiles where id = p_user) then return 0; end if;
    s := dominonline_private.season_earning_at(now());
    if s.season_key is null then return 0; end if;
    if s.bonus_weekday is not null and extract(isodow from today)::int = s.bonus_weekday then mult := s.bonus_multiplier; end if;
    base := case p_source
        when 'online' then s.xp_online_finish + case when p_won then s.xp_online_win else 0 end
        when 'offline' then s.xp_offline_finish + case when p_won then s.xp_offline_win else 0 end
        else s.xp_daily_task end;
    insert into dominonline_private.season_progress(season_key, user_id) values (s.season_key, p_user) on conflict do nothing;
    select * into p from dominonline_private.season_progress where season_key = s.season_key and user_id = p_user for update;
    if p.xp_day is distinct from today then p.day_match_xp := 0; end if;
    if is_match then
        cap := s.daily_match_xp_cap * mult;
        award := least(base * mult, greatest(cap - p.day_match_xp, 0));
    else
        award := base;
    end if;
    insert into dominonline_private.season_xp_events(season_key, user_id, source, reference, xp)
    values (s.season_key, p_user, p_source, p_reference, award) on conflict do nothing;
    if not found then return 0; end if;
    update dominonline_private.season_progress set
        xp = least(xp + award, 1000000),
        matches = matches + case when is_match then 1 else 0 end,
        wins = wins + case when is_match and p_won then 1 else 0 end,
        xp_day = today,
        day_match_xp = p.day_match_xp + case when is_match then award else 0 end,
        updated_at = now()
    where season_key = s.season_key and user_id = p_user;
    -- Capped matches still finish, but only XP-earning ones fill the community meter (anti-farm).
    if is_match and award > 0 then
        update dominonline_private.season_community set progress = progress + 1 where season_key = s.season_key;
    end if;
    return award;
end $$;

create function dominonline_private.season_on_online_participant() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    perform dominonline_private.season_award(new.user_id, 'online', new.match_id::text, new.won);
    return null;
end $$;
create trigger season_online_participant after insert on dominonline_private.online_match_participants
    for each row execute function dominonline_private.season_on_online_participant();

create function dominonline_private.season_on_offline_finish() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    perform dominonline_private.season_award(new.user_id, 'offline', new.id::text, coalesce(new.won, false));
    return null;
end $$;
create trigger season_offline_finish after update of status on dominonline_private.offline_matches
    for each row when (old.status is distinct from 'finished' and new.status = 'finished')
    execute function dominonline_private.season_on_offline_finish();

create function dominonline_private.season_on_daily_task() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    perform dominonline_private.season_award(new.user_id, 'task', new.task_day::text || ':' || new.task_key, false);
    return null;
end $$;
create trigger season_daily_task after insert on dominonline_private.daily_task_claims
    for each row execute function dominonline_private.season_on_daily_task();

-- A season pass can only be bought while its season earns XP. The purchase RPC rolls back (coins included).
create function dominonline_private.season_pass_sale_guard() returns trigger
language plpgsql security definer set search_path = '' as $$
declare item public.cosmetic_items;
begin
    if new.acquisition_source <> 'coin_purchase' then return new; end if;
    select * into item from public.cosmetic_items where id = new.item_id;
    if coalesce((item.metadata ->> 'season_pass')::boolean, false) and not exists (
        select 1 from public.season_definitions s
        where s.premium_item_key = item.item_key and s.is_enabled and s.starts_at <= now() and now() < s.ends_at) then
        raise exception 'cosmetic_purchase_restricted';
    end if;
    return new;
end $$;
create trigger season_pass_sale_guard before insert or update on public.player_inventory
    for each row execute function dominonline_private.season_pass_sale_guard();

-- The season shown to players: the one earning now, else the one still in its claim window, else null.
create function dominonline_private.season_visible_at(p_at timestamptz)
returns public.season_definitions language sql stable security definer set search_path = '' as $$
    select s.* from public.season_definitions s
    where s.is_enabled and s.starts_at <= p_at and p_at < s.claim_until
    order by s.starts_at desc limit 1
$$;

create function dominonline_private.season_status_for(p_user uuid)
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    s public.season_definitions; p dominonline_private.season_progress; nxt public.season_definitions;
    my_tier integer := 0; premium boolean := false; guest boolean; community bigint := 0; played boolean := false;
    today date := (now() at time zone 'Asia/Baku')::date; mult integer := 1;
begin
    guest := p_user is null or dominonline_private.is_user_anonymous(p_user);
    s := dominonline_private.season_visible_at(now());
    if s.season_key is null then
        select * into nxt from public.season_definitions x where x.is_enabled and x.starts_at > now() order by x.starts_at limit 1;
        return jsonb_build_object('server_time', now(), 'season', null, 'next', case when nxt.season_key is null then null
            else jsonb_build_object('season_key', nxt.season_key, 'title', nxt.title, 'starts_at', nxt.starts_at) end);
    end if;
    select * into p from dominonline_private.season_progress x where x.season_key = s.season_key and x.user_id = p_user;
    played := found and p.matches + (select count(*) from dominonline_private.season_xp_events e
        where e.season_key = s.season_key and e.user_id = p_user) > 0;
    my_tier := least(coalesce(p.xp, 0) / s.tier_xp, s.max_tier);
    premium := s.premium_item_key is not null and exists (select 1 from public.player_inventory v
        join public.cosmetic_items i on i.id = v.item_id
        where v.user_id = p_user and i.item_key = s.premium_item_key and v.quantity > 0);
    select c.progress into community from dominonline_private.season_community c where c.season_key = s.season_key;
    if s.bonus_weekday is not null and extract(isodow from today)::int = s.bonus_weekday then mult := s.bonus_multiplier; end if;
    return jsonb_build_object(
        'server_time', now(),
        'season', jsonb_build_object('season_key', s.season_key, 'title', s.title, 'subtitle', s.subtitle,
            'starts_at', s.starts_at, 'ends_at', s.ends_at, 'claim_until', s.claim_until,
            'earning', now() < s.ends_at, 'tier_xp', s.tier_xp, 'max_tier', s.max_tier,
            'bonus_weekday', s.bonus_weekday, 'bonus_multiplier', s.bonus_multiplier, 'bonus_today', mult > 1,
            'premium_item_key', s.premium_item_key,
            'premium_price', (select i.coin_price from public.cosmetic_items i where i.item_key = s.premium_item_key),
            'theme', s.theme),
        'me', jsonb_build_object('guest', guest, 'xp', coalesce(p.xp, 0), 'tier', my_tier,
            'matches', coalesce(p.matches, 0), 'wins', coalesce(p.wins, 0),
            'today_match_xp', case when p.xp_day = today then p.day_match_xp else 0 end,
            'daily_match_xp_cap', s.daily_match_xp_cap * mult, 'premium', premium, 'played', played),
        'tiers', coalesce((select jsonb_agg(jsonb_build_object('track', t.track, 'tier', t.tier, 'item_key', t.item_key,
                'display_name', i.display_name, 'category', i.category, 'rarity', i.rarity,
                'reached', t.tier <= my_tier,
                'claimed', exists (select 1 from dominonline_private.season_claims c where c.season_key = s.season_key
                    and c.user_id = p_user and c.kind = t.track and c.tier = t.tier))
            order by t.tier, t.track)
            from public.season_tiers t join public.cosmetic_items i on i.item_key = t.item_key
            where t.season_key = s.season_key), '[]'::jsonb),
        'community', jsonb_build_object('progress', coalesce(community, 0),
            'stages', coalesce((select jsonb_agg(jsonb_build_object('stage', g.stage, 'target', g.target, 'title', g.title,
                    'item_key', g.item_key, 'display_name', i.display_name, 'reached', coalesce(community, 0) >= g.target,
                    'claimed', exists (select 1 from dominonline_private.season_claims c where c.season_key = s.season_key
                        and c.user_id = p_user and c.kind = 'community' and c.tier = g.stage))
                order by g.stage)
                from public.season_community_stages g join public.cosmetic_items i on i.item_key = g.item_key
                where g.season_key = s.season_key), '[]'::jsonb)));
end $$;

create function public.get_season_status()
returns jsonb language plpgsql stable security definer set search_path = '' as $$
begin
    if auth.uid() is null then raise exception 'unauthenticated'; end if;
    return dominonline_private.season_status_for(auth.uid());
end $$;

-- Grants every reached, unclaimed reward in one call. Cosmetics only; coins are never touched.
create function public.claim_season_rewards()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid(); s public.season_definitions; p dominonline_private.season_progress;
    my_tier integer; premium boolean; community bigint; played boolean; granted jsonb := '[]'::jsonb; r record;
begin
    if caller is null then raise exception 'unauthenticated'; end if;
    if dominonline_private.is_user_anonymous(caller) or dominonline_private.is_user_banned(caller) then
        return jsonb_build_object('error', 'season_auth_required');
    end if;
    perform 1 from public.profiles where id = caller for update;
    if not found then return jsonb_build_object('error', 'season_auth_required'); end if;
    s := dominonline_private.season_visible_at(now());
    if s.season_key is null then return jsonb_build_object('error', 'season_closed'); end if;
    select * into p from dominonline_private.season_progress x where x.season_key = s.season_key and x.user_id = caller;
    my_tier := least(coalesce(p.xp, 0) / s.tier_xp, s.max_tier);
    played := found and (p.matches > 0 or exists (select 1 from dominonline_private.season_xp_events e
        where e.season_key = s.season_key and e.user_id = caller));
    premium := s.premium_item_key is not null and exists (select 1 from public.player_inventory v
        join public.cosmetic_items i on i.id = v.item_id
        where v.user_id = caller and i.item_key = s.premium_item_key and v.quantity > 0);
    select c.progress into community from dominonline_private.season_community c where c.season_key = s.season_key;
    for r in
        select t.track as kind, t.tier as step, t.item_key from public.season_tiers t
        where t.season_key = s.season_key and t.tier <= my_tier and (t.track = 'free' or premium)
        union all
        select 'community', g.stage, g.item_key from public.season_community_stages g
        where g.season_key = s.season_key and played and coalesce(community, 0) >= g.target
        order by 1, 2
    loop
        insert into dominonline_private.season_claims(season_key, user_id, kind, tier, item_key)
        values (s.season_key, caller, r.kind, r.step, r.item_key) on conflict do nothing;
        if found then
            perform dominonline_private.grant_cosmetic(caller, r.item_key, 'level_reward',
                'season:' || s.season_key || ':' || r.kind || ':' || r.step::text, 1, null);
            granted := granted || jsonb_build_array(jsonb_build_object('kind', r.kind, 'tier', r.step, 'item_key', r.item_key));
        end if;
    end loop;
    return jsonb_build_object('granted', granted, 'status', dominonline_private.season_status_for(caller));
end $$;

revoke all on function dominonline_private.season_earning_at(timestamptz), dominonline_private.season_visible_at(timestamptz),
    dominonline_private.season_award(uuid,text,text,boolean), dominonline_private.season_status_for(uuid),
    dominonline_private.season_on_online_participant(), dominonline_private.season_on_offline_finish(),
    dominonline_private.season_on_daily_task(), dominonline_private.season_pass_sale_guard()
    from public, anon, authenticated, service_role;
revoke all on function public.get_season_status(), public.claim_season_rewards() from public, anon, authenticated, service_role;
grant execute on function public.get_season_status(), public.claim_season_rewards() to authenticated;
notify pgrst, 'reload schema';
commit;
