-- Weekly friend newspaper ("Həftəlik dost qəzeti"): up to six headline facts from the caller's
-- circle (caller + accepted friends) over the last 7 days. First draft by Gemini, reviewed by Claude.
-- The client turns each {kind, a, b, n, m} item into an Azerbaijani headline.
begin;

create or replace function public.get_friend_newspaper()
returns jsonb
language plpgsql
security definer
set search_path = ''
as $$
declare
  v_caller uuid := auth.uid();
  v_cutoff timestamptz := now() - interval '7 days';
  v_items jsonb;
begin
  if v_caller is null then
    raise exception 'unauthenticated';
  end if;

  with circle as (
    select v_caller as user_id
    union
    select case when f.requester = v_caller then f.addressee else f.requester end as user_id
    from public.friendships f
    where f.status = 'accepted'
      and (f.requester = v_caller or f.addressee = v_caller)
  ),
  circle_profiles as (
    select c.user_id, coalesce(nullif(p.display_name, ''), p.username) as name
    from circle c
    left join public.profiles p on p.id = c.user_id
  ),
  -- Only matches where at least two people of the circle sat at the table.
  week_matches as (
    select r.match_id, r.completed_at
    from dominonline_private.online_match_results r
    join dominonline_private.online_match_participants mp on mp.match_id = r.match_id
    join circle c on c.user_id = mp.user_id
    where r.completed_at >= v_cutoff
    group by r.match_id, r.completed_at
    having count(*) >= 2
  ),
  circle_plays as (
    select wm.match_id, wm.completed_at, mp.user_id, mp.team, mp.won
    from week_matches wm
    join dominonline_private.online_match_participants mp on mp.match_id = wm.match_id
    join circle c on c.user_id = mp.user_id
  ),
  member_stats as (
    select user_id, count(*) filter (where won)::int as wins, count(*)::int as games
    from circle_plays
    group by user_id
  ),
  -- (1) master_of_week
  master_of_week as (
    select 1 as ord, 'master_of_week'::text as kind, ms.user_id as a_id, null::uuid as b_id, ms.wins as n, ms.games as m
    from member_stats ms
    where ms.wins >= 2
    order by ms.wins desc, ms.games desc, ms.user_id asc
    limit 1
  ),
  -- (2) best_pair: same team most often, at least two wins together
  best_pair as (
    select 2 as ord, 'best_pair'::text as kind, p1.user_id as a_id, p2.user_id as b_id,
      count(*) filter (where p1.won and p2.won)::int as n, count(*)::int as m
    from circle_plays p1
    join circle_plays p2 on p2.match_id = p1.match_id and p2.team = p1.team and p1.user_id < p2.user_id
    group by p1.user_id, p2.user_id
    having count(*) filter (where p1.won and p2.won) >= 2
    order by count(*) desc, count(*) filter (where p1.won and p2.won) desc, p1.user_id asc, p2.user_id asc
    limit 1
  ),
  -- Caller vs friend on opposite teams
  h2h_meetings as (
    select pf.user_id as friend_id, pc.completed_at, pc.match_id, pc.won as caller_won, pf.won as friend_won,
      row_number() over (partition by pf.user_id order by pc.completed_at desc, pc.match_id desc) as rn_desc
    from circle_plays pc
    join circle_plays pf on pf.match_id = pc.match_id and pf.user_id <> v_caller and pf.team <> pc.team
    where pc.user_id = v_caller
  ),
  h2h_summary as (
    select friend_id, count(*)::int as meetings,
      count(*) filter (where caller_won)::int as caller_wins,
      count(*) filter (where friend_won)::int as friend_wins,
      bool_or(rn_desc = 1 and caller_won) as caller_won_latest
    from h2h_meetings
    group by friend_id
  ),
  -- (3) revenge: the friend had beaten the caller this week, the caller won the latest meeting
  revenge as (
    select 3 as ord, 'revenge'::text as kind, v_caller as a_id, hs.friend_id as b_id, hs.caller_wins as n, hs.friend_wins as m
    from h2h_summary hs
    where hs.caller_won_latest and hs.friend_wins >= 1
    order by hs.meetings desc, hs.caller_wins desc, hs.friend_id asc
    limit 1
  ),
  -- (4) streak: longest run of consecutive wins (gaps-and-islands)
  win_runs as (
    select user_id, won,
      row_number() over (partition by user_id order by completed_at asc, match_id asc)
        - row_number() over (partition by user_id, won order by completed_at asc, match_id asc) as grp
    from circle_plays
  ),
  streak as (
    select 4 as ord, 'streak'::text as kind, user_id as a_id, null::uuid as b_id, max(run_len)::int as n, 0::int as m
    from (select user_id, count(*)::int as run_len from win_runs where won group by user_id, grp) r
    group by user_id
    having max(run_len) >= 3
    order by max(run_len) desc, user_id asc
    limit 1
  ),
  -- (5) my_rivalry: the friend the caller faced most, unless already the revenge story
  my_rivalry as (
    select 5 as ord, 'my_rivalry'::text as kind, v_caller as a_id, hs.friend_id as b_id, hs.caller_wins as n, hs.friend_wins as m
    from h2h_summary hs
    where hs.meetings >= 1
      and hs.friend_id not in (select b_id from revenge)
    order by hs.meetings desc, hs.caller_wins desc, hs.friend_id asc
    limit 1
  ),
  -- (6) most_active
  most_active as (
    select 6 as ord, 'most_active'::text as kind, ms.user_id as a_id, null::uuid as b_id, ms.games as n, 0::int as m
    from member_stats ms
    where ms.games >= 5
    order by ms.games desc, ms.wins desc, ms.user_id asc
    limit 1
  ),
  combined as (
    select * from master_of_week
    union all select * from best_pair
    union all select * from revenge
    union all select * from streak
    union all select * from my_rivalry
    union all select * from most_active
  )
  select coalesce(
    jsonb_agg(
      jsonb_build_object(
        'kind', c.kind,
        'a', jsonb_build_object('id', c.a_id, 'name', pa.name),
        'b', case when c.b_id is null then null else jsonb_build_object('id', c.b_id, 'name', pb.name) end,
        'n', c.n,
        'm', c.m
      )
      order by c.ord
    ),
    '[]'::jsonb
  )
  into v_items
  from combined c
  left join circle_profiles pa on pa.user_id = c.a_id
  left join circle_profiles pb on pb.user_id = c.b_id;

  return jsonb_build_object('week_start', v_cutoff::date, 'items', v_items);
end;
$$;

revoke all on function public.get_friend_newspaper() from public, anon, authenticated, service_role;
grant execute on function public.get_friend_newspaper() to authenticated;
notify pgrst, 'reload schema';

commit;
