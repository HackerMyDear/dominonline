-- Wave 6 / S-K2: Self-service account deletion must never fail on tournament or economy FKs.
-- Anonymizes tournament_participants (user_id -> NULL) so brackets, matches and champions remain
-- intact, relaxes NO ACTION FKs on coin_transaction_id in receipts/gifts to ON DELETE SET NULL,
-- and scrubs the deleted user's UUID from online_match_results.rating_changes.
begin;

-- 1. Allow tournament_participants.user_id to be NULL and switch its auth.users FK to ON DELETE SET NULL.
alter table public.tournament_participants alter column user_id drop not null;

do $$
declare c record;
begin
    for c in
        select con.conname
        from pg_catalog.pg_constraint con
        where con.conrelid = 'public.tournament_participants'::regclass
          and con.confrelid = 'auth.users'::regclass
          and con.contype = 'f'
    loop
        execute format('alter table public.tournament_participants drop constraint %I', c.conname);
    end loop;
end $$;

alter table public.tournament_participants
    add constraint tournament_participants_user_id_fkey
    foreign key (user_id) references auth.users(id) on delete set null;

-- 2. Prevent cascade-order FK failures when auth.users -> profiles -> coin_transactions deletes
--    before cosmetic_purchase_receipts or gift_transactions.
do $$
declare c record;
begin
    for c in
        select con.conrelid::regclass as tbl, con.conname
        from pg_catalog.pg_constraint con
        where con.conrelid in ('dominonline_private.cosmetic_purchase_receipts'::regclass, 'public.gift_transactions'::regclass)
          and con.confrelid = 'public.coin_transactions'::regclass
          and con.contype = 'f'
    loop
        execute format('alter table %s drop constraint %I', c.tbl, c.conname);
    end loop;
end $$;

alter table dominonline_private.cosmetic_purchase_receipts
    add constraint cosmetic_purchase_receipts_coin_transaction_id_fkey
    foreign key (coin_transaction_id) references public.coin_transactions(id) on delete set null;

alter table public.gift_transactions
    add constraint gift_transactions_coin_transaction_id_fkey
    foreign key (coin_transaction_id) references public.coin_transactions(id) on delete set null;

-- 3. Keep tournament read models and reward finalization resilient to anonymized participants.
create or replace function dominonline_private.foundation_get_tournament_details(tournament_id uuid, page_offset integer default 0)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    t public.tournaments;
    result jsonb;
    who uuid := auth.uid();
begin
    if who is null or page_offset is null or page_offset < 0 then
        raise exception 'tournament_auth_required';
    end if;
    select * into t from public.tournaments x
    where x.id = tournament_id and ((x.is_visible and x.status <> 'draft') or dominonline_private.tournament_admin());
    if t.id is null then raise exception 'tournament_unavailable'; end if;
    result := jsonb_build_object(
        'tournament', dominonline_private.tournament_json(t),
        'own_registration', (
            select to_jsonb(p) || jsonb_build_object('fee_paid', coalesce(r.fee_paid, 0), 'refund_paid', coalesce(r.refund_paid, 0))
            from public.tournament_participants p
            left join dominonline_private.tournament_registration_receipts r on r.participant_id = p.id
            where p.tournament_id = t.id and p.user_id = who
        ),
        'participants', coalesce((
            select jsonb_agg(j order by rank nulls last, score desc, id)
            from (
                select p.rank, p.score, p.id,
                    jsonb_build_object(
                        'id', p.id,
                        'username', coalesce(v.username, 'deleted_player'),
                        'display_name', coalesce(v.display_name, 'Silinmiş oyunçu'),
                        'team_id', p.team_id,
                        'registration_status', p.registration_status,
                        'rank', p.rank,
                        'score', p.score,
                        'wins', p.wins,
                        'losses', p.losses,
                        'seed', p.seed
                    ) j
                from public.tournament_participants p
                left join public.profiles v on v.id = p.user_id
                where p.tournament_id = t.id
                order by p.rank nulls last, p.score desc, p.id
                limit 100 offset page_offset
            ) rows
        ), '[]'),
        'matches', coalesce((select jsonb_agg(to_jsonb(m) order by round_number, match_number) from public.tournament_matches m where m.tournament_id = t.id), '[]'),
        'teams', coalesce((select jsonb_agg(to_jsonb(a) order by a.id) from public.tournament_teams a where a.tournament_id = t.id), '[]'),
        'own_rewards', coalesce((select jsonb_agg(to_jsonb(g) order by granted_at, id) from public.tournament_reward_grants g where g.tournament_id = t.id and g.user_id = who), '[]'),
        'page_offset', page_offset,
        'has_more', (select count(*) > page_offset + 100 from public.tournament_participants p where p.tournament_id = t.id)
    );
    return result;
end;
$$;

create or replace function dominonline_private.get_tournament_details(tournament_id uuid, page_offset integer default 0)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare r jsonb;
begin
    r := dominonline_private.foundation_get_tournament_details(tournament_id, page_offset);
    return r || jsonb_build_object(
        'participant_labels', coalesce((
            select jsonb_object_agg(
                p.id::text,
                case when v.id is not null then v.display_name || ' (@' || v.username || ')' else 'Silinmiş oyunçu' end
            )
            from public.tournament_participants p
            left join public.profiles v on v.id = p.user_id
            where p.tournament_id = get_tournament_details.tournament_id
        ), '{}'),
        'match_audit', case when dominonline_private.tournament_admin() then coalesce((
            select jsonb_agg(j)
            from (
                select to_jsonb(a) j
                from public.tournament_match_result_audit a
                join public.tournament_matches m on m.id = a.tournament_match_id
                where m.tournament_id = get_tournament_details.tournament_id
                order by a.created_at desc, a.id
                limit 100
            ) q
        ), '[]') else '[]'::jsonb end
    );
end;
$$;

create or replace function dominonline_private.finalize_tournament_rewards(tournament_id uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    t public.tournaments;
    p record;
    r public.tournament_reward_definitions;
    k record;
    ref text;
    gid uuid;
    items jsonb;
    new_count integer := 0;
begin
    if not dominonline_private.tournament_admin() and not dominonline_private.tournament_server() then
        raise exception using errcode = '42501', message = 'tournament_admin_denied';
    end if;
    select * into t from public.tournaments x where x.id = tournament_id for update;
    if t.id is null or t.status <> 'completed' then raise exception 'tournament_not_completed'; end if;
    if t.rewards_finalized_at is not null then
        return jsonb_build_object('tournament_id', t.id, 'new_grants', 0, 'duplicate', true);
    end if;
    if exists(select 1 from public.tournament_participants x where x.tournament_id = t.id and x.registration_status in ('active', 'eliminated') and x.rank is null and x.placement_from is null) then
        raise exception 'tournament_placements_missing';
    end if;
    -- Prelock all remaining profiles in stable order; anonymized (deleted) participants are skipped.
    perform v.id from public.profiles v
    join public.tournament_participants x on x.user_id = v.id
    where x.tournament_id = t.id
    order by v.id for update of v;
    for p in
        select * from public.tournament_participants x
        where x.tournament_id = t.id and x.registration_status in ('active', 'eliminated') and x.user_id is not null
        order by x.user_id
    loop
        for r in
            select * from public.tournament_reward_definitions x
            where x.tournament_id = t.id
              and coalesce(p.placement_from, p.rank) >= x.placement_from
              and coalesce(p.placement_to, p.rank) <= x.placement_to
            order by x.id
        loop
            ref := 'tour:' || t.id::text || ':' || r.id::text || ':' || p.user_id::text;
            gid := gen_random_uuid();
            items := '[]';
            if exists(select 1 from public.tournament_reward_grants g where g.user_id = p.user_id and g.reward_definition_id = r.id) then continue; end if;
            if r.coin_reward > 0 then perform dominonline_private.apply_coins(p.user_id, r.coin_reward, 'match_reward', ref); end if;
            if r.xp_reward > 0 then perform dominonline_private.apply_xp(p.user_id, r.xp_reward, 'tournament', ref); end if;
            for k in select i.item_key from public.cosmetic_items i where i.id = r.cosmetic_item_id or i.item_key in (r.title_reward, r.badge_key) order by i.id loop
                items := items || jsonb_build_array(dominonline_private.grant_cosmetic(p.user_id, k.item_key, 'tournament_reward', gid::text || ':' || k.item_key, 1, null));
            end loop;
            insert into public.tournament_reward_grants(id, tournament_id, user_id, reward_definition_id, coin_amount, xp_amount, cosmetic_item_id, reference_id, item_grants)
            values (gid, t.id, p.user_id, r.id, r.coin_reward, r.xp_reward, r.cosmetic_item_id, ref, items);
            new_count := new_count + 1;
        end loop;
    end loop;
    update public.tournaments set rewards_finalized_at = clock_timestamp(), updated_at = clock_timestamp() where id = t.id;
    insert into dominonline_private.tournament_admin_audit(tournament_id, actor_id, action, payload)
    values (t.id, auth.uid(), 'finalize', jsonb_build_object('new_grants', new_count));
    return jsonb_build_object('tournament_id', t.id, 'new_grants', new_count, 'duplicate', false);
end;
$$;

-- 4. Redefine delete_my_account: anonymize tournament participants and scrub online_match_results UUIDs before Auth delete.
create or replace function public.delete_my_account(confirmation text)
returns jsonb
language plpgsql
security definer
set search_path = ''
as $$
declare
    caller uuid := auth.uid();
begin
    if caller is null then
        raise exception 'not_authenticated' using errcode = '28000';
    end if;
    if confirmation is distinct from 'DELETE_MY_ACCOUNT' then
        raise exception 'confirmation_required' using errcode = '22023';
    end if;
    -- Operators are removed by another admin, so the project never loses its last admin by a mis-tap.
    if exists (select 1 from public.user_roles where user_id = caller and role = 'admin') then
        raise exception 'admin_account' using errcode = '42501';
    end if;

    -- Anonymize tournament entries so brackets, match references and champions stay intact.
    update public.tournament_participants
    set user_id = null,
        metadata = coalesce(metadata, '{}'::jsonb) || jsonb_build_object('deleted_account', true)
    where user_id = caller;

    -- Scrub the deleted account UUID from stored online match rating_changes JSONB.
    update dominonline_private.online_match_results r
    set rating_changes = (
        select coalesce(jsonb_agg(
            case when elem ->> 'user_id' = caller::text
                 then (elem - 'user_id') || jsonb_build_object('user_id', null, 'deleted', true)
                 else elem end
        ), '[]'::jsonb)
        from jsonb_array_elements(r.rating_changes) elem
    )
    where r.rating_changes @> jsonb_build_array(jsonb_build_object('user_id', caller::text));

    delete from auth.users where id = caller;
    return jsonb_build_object('deleted', true);
end;
$$;

revoke all on function public.delete_my_account(text) from public, anon, service_role;
grant execute on function public.delete_my_account(text) to authenticated;

notify pgrst, 'reload schema';
commit;
