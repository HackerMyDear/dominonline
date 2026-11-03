-- Table props v1: drink / snack / hookah catalog for the per-seat table slots,
-- plus a level curve to 20 so Level 6+ items are reachable.
-- One equipped item per category is already enforced by player_equipped_cosmetics(user_id,category).
-- Brands are original names (no real trademarks).
begin;

update public.cosmetic_categories set display_name='Qəlyan' where category='smoking_prop';

-- Existing rows keep their keys and ids (owned inventory stays valid).
update public.cosmetic_items set display_name='Çay dəsti', description='Armudu stəkan, nəlbəki və kiçik çaynik.',
 required_level=1, coin_price=250, sort_order=20, metadata='{"slot":"drink","mesh":"SM_TP_Drink_TeaSet"}'
 where item_key='drink_classic_tea';
update public.cosmetic_items set display_name='Qara Kola', description='Soyuq şüşə butulka, tünd qırmızı etiket.',
 required_level=5, coin_price=500, sort_order=25, metadata='{"slot":"drink","mesh":"SM_TP_Drink_Cola"}'
 where item_key='drink_cola';
update public.cosmetic_items set display_name='Tum qabı', description='Mis qabda qovrulmuş tum.',
 rarity='uncommon', required_level=6, coin_price=600, sort_order=40, metadata='{"slot":"snack","mesh":"SM_TP_Snack_Semichka"}'
 where item_key='snack_semichka';
update public.cosmetic_items set display_name='Klassik qəlyan', description='Yaşıl şüşə, mis gövdə. Kreslonun yanında durur.',
 required_level=10, coin_price=2500, sort_order=50, metadata='{"slot":"hookah","mesh":"SM_TP_Hookah_Classic"}'
 where item_key='prop_hookah_classic';

insert into public.cosmetic_items(item_key,display_name,description,category,rarity,required_level,coin_price,is_purchasable_with_coins,is_giftable,sort_order,metadata) values
 ('drink_lemon_tea','Limonlu çay','Armudu stəkanda çay, nəlbəkidə limon dilimi.','drink','common',2,150,true,true,21,'{"slot":"drink","mesh":"SM_TP_Drink_LemonTea"}'),
 ('drink_ayran','Ayran','Hündür stəkanda köpüklü ayran, nanə yarpağı ilə.','drink','common',2,200,true,true,22,'{"slot":"drink","mesh":"SM_TP_Drink_Ayran"}'),
 ('drink_turkish_coffee','Türk qəhvəsi','Fincanda qəhvə və yanında lokum.','drink','uncommon',3,300,true,true,23,'{"slot":"drink","mesh":"SM_TP_Drink_TurkishCoffee"}'),
 ('drink_orange_soda','Portağal','Portağal dadlı qazlı içki, banka.','drink','uncommon',5,500,true,true,26,'{"slot":"drink","mesh":"SM_TP_Drink_OrangeSoda"}'),
 ('drink_energy','Şimşək','Enerji içkisi, ildırım zolaqlı nazik banka.','drink','rare',8,900,true,true,27,'{"slot":"drink","mesh":"SM_TP_Drink_Energy"}'),
 ('snack_sugar_bowl','Qənd qabı','Qapaqlı mis qənd qabı.','snack','common',1,100,true,true,39,'{"slot":"snack","mesh":"SM_TP_Snack_SugarBowl"}'),
 ('snack_nuts','Fındıq-qoz','Taxta qabda qarışıq fındıq və qoz.','snack','uncommon',7,700,true,true,41,'{"slot":"snack","mesh":"SM_TP_Snack_Nuts"}'),
 ('snack_lokum','Lokum','Boşqabda qızılgül və südlü lokum.','snack','rare',9,900,true,true,42,'{"slot":"snack","mesh":"SM_TP_Snack_Lokum"}'),
 ('prop_hookah_copper','Mis qəlyan','Qırmızı şüşə, mis gövdə.','smoking_prop','epic',14,4000,true,true,51,'{"slot":"hookah","mesh":"SM_TP_Hookah_Copper"}'),
 ('prop_hookah_gold','Qızılı qəlyan','Gecə mavisi şüşə, qızılı gövdə.','smoking_prop','legendary',18,7500,true,true,52,'{"slot":"hookah","mesh":"SM_TP_Hookah_Gold"}')
on conflict (item_key) do nothing;

-- Levels 6..20, step grows by 10-30 XP per level (Level 5 stays at 400).
insert into public.level_definitions(level,xp_required) values
 (6,520),(7,650),(8,790),(9,940),(10,1100),(11,1270),(12,1450),(13,1640),(14,1840),
 (15,2050),(16,2270),(17,2500),(18,2740),(19,2990),(20,3250)
on conflict (level) do nothing;

-- Cached levels were capped at 5; recompute through the existing derive trigger.
update public.profiles set level=level where xp>=520;

commit;
