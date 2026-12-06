-- "Kafe xatırlayır" (the cafe remembers): souvenirs of a club's real matches.
-- A brass plaque for the member who sat at the club's tables most often, framed scores of the latest
-- memorable wins (won with a club-mate or against another club) and the trophy wall. Read-only.
begin;

create or replace function public.get_club_memories()
returns jsonb
language plpgsql
stable
security definer
set search_path = ''
as $$
declare
  v_caller uuid := dominonline_private.social_caller();
  v_club uuid;
  v_name text;
begin
  if v_caller is null then
    return jsonb_build_object('error', 'club_auth_required');
  end if;
  select m.club_id, c.name into v_club, v_name
  from dominonline_private.club_members m
  join dominonline_private.clubs c on c.id = m.club_id
  where m.user_id = v_caller;
  if v_club is null then
    return jsonb_build_object('club', null);
  end if;

  return jsonb_build_object(
    'club', jsonb_build_object('id', v_club, 'name', v_name),
    'totals', (
      select jsonb_build_object(
        'matches', count(distinct e.match_id),
        'wins', count(distinct e.match_id) filter (where e.won))
      from dominonline_private.club_point_events e
      where e.club_id = v_club),
    -- Current members only: a plaque never names someone who left.
    'plaque', (
      select jsonb_build_object(
        'user_id', m.user_id,
        'name', coalesce(nullif(btrim(p.display_name), ''), p.username, 'Oyunçu'),
        'games', g.games)
      from (select e.user_id, count(*)::int as games
            from dominonline_private.club_point_events e
            where e.club_id = v_club
            group by e.user_id) g
      join dominonline_private.club_members m on m.user_id = g.user_id and m.club_id = v_club
      left join public.profiles p on p.id = g.user_id
      order by g.games desc, m.joined_at asc
      limit 1),
    'frames', coalesce((
      select jsonb_agg(f.frame order by f.at desc, f.match_id desc)
      from (
        select w.match_id, w.at,
          jsonb_build_object(
            'match_id', w.match_id,
            'at', floor(extract(epoch from w.at) * 1000)::bigint,
            'winners', coalesce((
              select jsonb_agg(n.name order by n.name)
              from (select coalesce(nullif(btrim(p.display_name), ''), p.username, 'Oyunçu') as name
                    from dominonline_private.club_point_events e
                    left join public.profiles p on p.id = e.user_id
                    where e.match_id = w.match_id and e.club_id = v_club and e.won) n), '[]'::jsonb),
            'opponents', coalesce((
              select jsonb_agg(n.name order by n.name)
              from (select coalesce(nullif(btrim(p.display_name), ''), p.username, 'Oyunçu') as name
                    from dominonline_private.online_match_participants o
                    left join public.profiles p on p.id = o.user_id
                    where o.match_id = w.match_id and not o.won) n), '[]'::jsonb)) as frame
        from (
          select e.match_id, max(e.created_at) as at
          from dominonline_private.club_point_events e
          where e.club_id = v_club and e.won and e.points >= 4
          group by e.match_id
          order by max(e.created_at) desc, e.match_id desc
          limit 3) w
      ) f), '[]'::jsonb),
    'trophies', coalesce((
      select jsonb_agg(t.item order by t.week_start desc, t.kind)
      from (
        select tr.week_start, tr.kind,
          jsonb_build_object(
            'kind', tr.kind,
            'week_start', tr.week_start,
            'name', case when tr.user_id is null then null
                         else coalesce(nullif(btrim(p.display_name), ''), p.username, 'Oyunçu') end,
            'points', tr.points) as item
        from dominonline_private.club_trophies tr
        left join public.profiles p on p.id = tr.user_id
        where tr.club_id = v_club
        order by tr.week_start desc, tr.kind
        limit 8) t), '[]'::jsonb));
end;
$$;

revoke all on function public.get_club_memories() from public, anon, authenticated, service_role;
grant execute on function public.get_club_memories() to authenticated;
notify pgrst, 'reload schema';

commit;
