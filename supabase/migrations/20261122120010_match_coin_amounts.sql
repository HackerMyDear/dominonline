-- Match coin amounts, decided 2026-11-22 by the main session on the user's behalf: everyone
-- earns coins, offline players too. Replaces the online amount set in 20261122120000.
--   vs_computer_complete  10 coins (paid only through finish_offline_match, 20261122120050:
--                         3 minutes minimum, 15 paid matches = 150 coins per Baku day)
--   online_match_complete  5 coins (winner and loser; XP 15 / 10)
-- rewarded_total_amount equals normal_amount and the match-reward ad choice stays off: ad coins
-- come from the rewarded-ads grants (20261105150000_rewarded_ads.sql).
begin;
update public.coin_reward_rules
set normal_amount = 10, rewarded_total_amount = 10, enabled = true, rewarded_enabled = false
where source = 'vs_computer_complete';
update public.coin_reward_rules
set normal_amount = 5, rewarded_total_amount = 5, enabled = true, rewarded_enabled = false
where source = 'online_match_complete';
do $$
begin
    if (select count(*) from public.coin_reward_rules
        where enabled and not rewarded_enabled and rewarded_total_amount = normal_amount
          and ((source = 'vs_computer_complete' and normal_amount = 10)
            or (source = 'online_match_complete' and normal_amount = 5))) <> 2 then
        raise exception 'match coin rules missing';
    end if;
end $$;
commit;
