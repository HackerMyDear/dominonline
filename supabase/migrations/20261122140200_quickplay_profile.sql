-- Wave 4 / O10: Quick Play profile for the Worker matchmaker (service_role only).
--   dominonline_private.get_quickplay_profile(p_user uuid) -> {rating, matches, banned}
--   public.get_quickplay_profile(p_user uuid)              -> same (PostgREST wrapper)
-- rating/matches come from player_ratings (1000 / 0 before the first rated match).
-- banned is true for an active admin ban (player_bans) or an Auth ban (auth.users.banned_until);
-- the Worker must not queue a banned player. Unknown players get {"error": "quickplay_unknown_player"}.
begin;

create function dominonline_private.get_quickplay_profile(p_user uuid)
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    mine public.player_ratings;
begin
    if p_user is null or not exists (select 1 from public.profiles p where p.id = p_user) then
        return jsonb_build_object('error', 'quickplay_unknown_player');
    end if;
    select r.* into mine from public.player_ratings r where r.user_id = p_user;
    return jsonb_build_object(
        'rating', coalesce(mine.rating, 1000),
        'matches', coalesce(mine.matches, 0),
        'banned', exists (select 1 from dominonline_private.player_bans b where b.user_id = p_user and b.banned_until > now())
               or exists (select 1 from auth.users u where u.id = p_user and u.banned_until > now()));
end;
$$;

create function public.get_quickplay_profile(p_user uuid) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.get_quickplay_profile(p_user); $$;

revoke all on function dominonline_private.get_quickplay_profile(uuid), public.get_quickplay_profile(uuid)
    from public, anon, authenticated, service_role;
grant execute on function dominonline_private.get_quickplay_profile(uuid), public.get_quickplay_profile(uuid) to service_role;
notify pgrst, 'reload schema';
commit;
