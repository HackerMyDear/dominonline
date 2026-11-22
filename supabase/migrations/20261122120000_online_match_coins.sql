-- Audit 2026-11-22 (1.2): online matches paid neither coins nor XP.
-- claim_own_match_reward needs both the XP rule and the coin rule enabled, and the
-- online_match_complete coin rule was still disabled at 0/0.
-- Every online seat (winner or loser) uses the online_match_complete coin rule; the
-- XP rule differs (online_match_complete 10 XP, online_match_win 15 XP).
-- 10 coins per online match, confirmed by the user on 2026-11-22.
-- (Superseded the same day by 20261122120010_match_coin_amounts.sql: online 5, vs computer 10.)
-- Ad coins come from the rewarded-ads grants (20261105150000_rewarded_ads.sql), not from
-- the match-reward "rewarded" choice, so that choice stays off here, as it is for vs_computer.
begin;
update public.coin_reward_rules
set normal_amount = 10, rewarded_total_amount = 10, enabled = true, rewarded_enabled = false
where source = 'online_match_complete';
do $$
begin
    if not exists (select 1 from public.coin_reward_rules
                   where source = 'online_match_complete' and enabled and normal_amount = 10) then
        raise exception 'online_match_complete coin rule missing';
    end if;
end $$;
commit;
