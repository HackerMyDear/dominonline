-- Premium show hookah (two hoses, ruby crystal, gold filigree) for the hookah slot.
begin;
insert into public.cosmetic_items(item_key,display_name,description,category,rarity,required_level,coin_price,is_purchasable_with_coins,is_giftable,sort_order,metadata) values
 ('prop_hookah_royal','Şah qəlyanı','Yaqut kristal, qızılı naxış, iki hörmə şlanq və daş-qaşlı müştüklər.','smoking_prop','legendary',20,12000,true,true,53,'{"slot":"hookah","mesh":"SM_TP_Hookah_Royal"}')
on conflict (item_key) do nothing;
commit;
