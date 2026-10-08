do $$ begin
 if to_regclass('public.xp_transactions') is null or to_regclass('public.user_roles') is null then raise exception 'Progression foundation missing'; end if;
 if to_regclass('public.coin_transactions') is not null or to_regclass('public.match_reward_events') is not null then raise exception 'Existing economy objects need review'; end if;
 if has_column_privilege('authenticated','public.profiles','coins','UPDATE') then raise exception 'Unsafe client economy privilege'; end if;
end $$;
select jsonb_build_object('profiles',(select count(*) from public.profiles),'compatible',true,
 'coins_total',(select coalesce(sum(coins::numeric),0) from public.profiles),
 'xp_total',(select coalesce(sum(xp::numeric),0) from public.profiles),
 'preview_accounts',(select count(*) from public.profiles where username like 'preview_%')) as preflight;
