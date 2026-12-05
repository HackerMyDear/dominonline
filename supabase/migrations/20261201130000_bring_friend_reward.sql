-- One new player, one inviter, and independently claimable rewards for both sides.
begin;
create table dominonline_private.bring_friend_relations (
    -- Keep lifetime limits after account deletion without blocking profile deletion.
    new_user uuid primary key,
    inviter uuid not null,
    created_at timestamptz not null default now(),
    check (new_user <> inviter)
);
create index bring_friend_relations_inviter on dominonline_private.bring_friend_relations(inviter);
create table dominonline_private.bring_friend_claims (
    new_user uuid not null references dominonline_private.bring_friend_relations(new_user),
    user_id uuid not null,
    claimed_at timestamptz not null default now(),
    primary key (new_user, user_id)
);
alter table dominonline_private.bring_friend_relations enable row level security;
alter table dominonline_private.bring_friend_claims enable row level security;
revoke all on dominonline_private.bring_friend_relations, dominonline_private.bring_friend_claims from public, anon, authenticated, service_role;

-- The older profile is the inviter. With no shared game yet, show a possible
-- relation only while the newer profile is still in its initial 14-day window.
create function dominonline_private.bring_friend_candidate(p_caller uuid, p_friend uuid)
returns table(new_user uuid, inviter uuid, shared_matches bigint)
language sql stable security definer set search_path = '' as $$
    with shared as (
        select count(*) as games, min(r.completed_at) as first_match
        from dominonline_private.online_match_participants a
        join dominonline_private.online_match_participants b on b.match_id = a.match_id and b.user_id = p_friend
        join dominonline_private.online_match_results r on r.match_id = a.match_id
        where a.user_id = p_caller
    ), pair as (
        select case when a.created_at < b.created_at then b.id else a.id end as new_id,
            case when a.created_at < b.created_at then a.id else b.id end as inviter_id,
            greatest(a.created_at, b.created_at) as new_created
        from public.profiles a join public.profiles b on b.id = p_friend
        where a.id = p_caller and a.id <> b.id and a.created_at <> b.created_at
    )
    select p.new_id, p.inviter_id, s.games
    from pair p cross join shared s
    left join dominonline_private.bring_friend_relations r on r.new_user = p.new_id
    where not dominonline_private.is_user_anonymous(p_caller)
        and not dominonline_private.is_user_anonymous(p_friend)
        and not dominonline_private.is_user_banned(p_caller)
        and not dominonline_private.is_user_banned(p_friend)
        and exists (select 1 from public.friendships f where f.status = 'accepted'
            and ((f.requester = p_caller and f.addressee = p_friend)
                or (f.addressee = p_caller and f.requester = p_friend)))
        and ((r.inviter = p.inviter_id) or (r.new_user is null
            and p.new_created between coalesce(s.first_match, now()) - interval '14 days' and coalesce(s.first_match, now())))
$$;
revoke all on function dominonline_private.bring_friend_candidate(uuid,uuid) from public, anon, authenticated, service_role;

create function public.get_bring_friend_rewards()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare caller uuid := auth.uid(); result jsonb;
begin
    if caller is null then raise exception 'unauthenticated'; end if;
    if dominonline_private.social_caller() is null then raise exception 'bring_friend_not_eligible'; end if;
    select coalesce(jsonb_agg(jsonb_build_object('friend_id', f.id, 'shared_matches', c.shared_matches,
        'needed', 3, 'claimable', c.shared_matches >= 3 and not claimed.done, 'claimed', claimed.done) order by f.id), '[]'::jsonb)
    into result
    from (select case when requester = caller then addressee else requester end as id
        from public.friendships where status = 'accepted' and caller in (requester, addressee)) f
    cross join lateral dominonline_private.bring_friend_candidate(caller, f.id) c
    cross join lateral (select exists (select 1 from dominonline_private.bring_friend_claims x
        where x.new_user = c.new_user and x.user_id = caller) as done) claimed
    where exists (select 1 from dominonline_private.bring_friend_relations r where r.new_user = c.new_user and r.inviter = c.inviter)
        or (select count(*) from dominonline_private.bring_friend_relations r where r.inviter = c.inviter) < 5;
    return result;
end $$;

create function public.claim_bring_friend_reward(p_friend_id uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare caller uuid := auth.uid(); candidate record; balance bigint; related boolean;
begin
    if caller is null then return jsonb_build_object('error', 'unauthenticated'); end if;
    if dominonline_private.social_caller() is null then return jsonb_build_object('error', 'bring_friend_not_eligible'); end if;
    -- Deterministic row locks serialize both the new-user uniqueness and inviter cap,
    -- including competing pairs sharing either participant. apply_coins uses the same lock.
    perform 1 from public.profiles p where p.id in (caller, p_friend_id) order by p.id for update;
    select * into candidate from dominonline_private.bring_friend_candidate(caller, p_friend_id);
    if not found then return jsonb_build_object('error', 'bring_friend_not_eligible'); end if;
    if exists (select 1 from dominonline_private.bring_friend_claims c where c.new_user = candidate.new_user and c.user_id = caller) then
        return jsonb_build_object('already_claimed', true);
    end if;
    if candidate.shared_matches < 3 then return jsonb_build_object('error', 'bring_friend_not_eligible'); end if;
    related := exists (select 1 from dominonline_private.bring_friend_relations r where r.new_user = candidate.new_user);
    if not related then
        if (select count(*) from dominonline_private.bring_friend_relations r where r.inviter = candidate.inviter) >= 5 then
            return jsonb_build_object('error', 'bring_friend_limit');
        end if;
        insert into dominonline_private.bring_friend_relations(new_user, inviter) values(candidate.new_user, candidate.inviter);
    end if;
    insert into dominonline_private.bring_friend_claims(new_user, user_id) values(candidate.new_user, caller);
    -- achievement is already an allowed apply_coins / coin_transactions source.
    select a.coin_balance into balance from dominonline_private.apply_coins(caller, 100, 'achievement',
        'bring_friend:' || candidate.new_user::text || ':' || candidate.inviter::text || ':' ||
        case when caller = candidate.new_user then 'new' else 'inviter' end) a;
    return jsonb_build_object('claimed', true, 'coins', 100, 'coin_balance', balance);
end $$;
revoke all on function public.get_bring_friend_rewards(), public.claim_bring_friend_reward(uuid) from public, anon, authenticated, service_role;
grant execute on function public.get_bring_friend_rewards(), public.claim_bring_friend_reward(uuid) to authenticated;
notify pgrst, 'reload schema';
commit;
