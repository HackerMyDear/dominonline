-- Second data-driven season: Yeni il 2027 (15 December 2026 - 10 January 2027, Baku time).
-- Reuses the engine from 20261202300000_novruz_season.sql: only catalog rows, one season row, tiers and
-- community stages are added here. No function, trigger or RPC is redefined.
--   * Cosmetics only. Season rewards are never sold for coins; only the pass is (through
--     purchase_cosmetic_with_coins, so coins move only inside apply_coins).
--   * Earning ends 2027-01-11 00:00 (+04); claims stay open until 2027-01-25, well before Novruz starts
--     (2027-02-23), so the two seasons never overlap, not even in their claim windows.
--   * theme carries presentation-only data the client reads: chapters, palette, the 31 December midnight
--     countdown, the win flourish and which cafe decorations appear at each community stage.
begin;

insert into public.cosmetic_items(item_key, display_name, description, category, rarity, required_level, coin_price,
    is_purchasable_with_coins, is_giftable, sort_order, metadata) values
 ('season_new_year_2027_pass', 'Yeni il keçidi 2027', 'Yeni il mövsümünün bəzəkli yolunu açır. Yalnız görünüş verir, oyuna təsir etmir.', 'season_pass', 'epic', 1, 2000, true, false, 2000,
  '{"season":"new_year_2027","season_pass":true,"sale_from":"2026-12-15T00:00:00+04:00","sale_to":"2027-01-10T23:59:59+04:00"}'),
 -- free track
 ('badge_new_year_2027', 'Yeni il 2027', 'Yeni il mövsümündə oynayanların nişanı.', 'badge', 'common', 1, null, false, false, 2001,
  '{"season":"new_year_2027","tint":"#5FA8E8"}'),
 ('name_new_year_qar', 'Qar ağı', 'Təzə yağmış qar kimi ağ ad.', 'name_style', 'uncommon', 1, null, false, false, 2002,
  '{"season":"new_year_2027","text_color":"#F2F8FF","outline_color":"#1F4A78","outline_strength":1,"glow_strength":0.2,"animated":false}'),
 ('drink_new_year_mandarin_tea', 'Naringi çayı', 'Naringi qabığı ilə dəmlənmiş qış çayı.', 'drink', 'uncommon', 1, null, false, false, 2003,
  '{"season":"new_year_2027","base_mesh":"drink_lemon_tea","tint":"#F28C28"}'),
 ('snack_new_year_naringi', 'Naringi boşqabı', 'Yeni il süfrəsinin ilk qonağı: təzə naringi.', 'snack', 'uncommon', 1, null, false, false, 2004,
  '{"season":"new_year_2027","base_mesh":"snack_nuts","tint":"#F5901E"}'),
 ('tile_back_new_year_qar', 'Qar dənəsi daşları', 'Daşların arxasında qar dənələri.', 'tile_back', 'rare', 1, null, false, false, 2005,
  '{"season":"new_year_2027","pattern":"qar","tint":"#8FC3EE"}'),
 ('decor_new_year_chelenk', 'Masa çələngi', 'Masanın kənarında yanıb-sönən kiçik işıqlar.', 'table_decor', 'rare', 1, null, false, false, 2006,
  '{"season":"new_year_2027","prop":"chelenk","tint":"#FFD966"}'),
 ('snack_new_year_shekerbura', 'Yeni il şəkərburası', 'Yeni il süfrəsi üçün qozlu şəkərbura.', 'snack', 'rare', 1, null, false, false, 2007,
  '{"season":"new_year_2027","base_mesh":"snack_sugar_bowl","tint":"#E9C98B"}'),
 ('cloth_new_year_qar', 'Qarlı süfrə', 'Ağ-mavi, qar naxışlı qış süfrəsi.', 'table_cloth', 'epic', 1, null, false, false, 2008,
  '{"season":"new_year_2027","cloth":"qar","tint":"#CFE3F5"}'),
 ('title_new_year_qish', 'Qış nağılçısı', 'Yeni il yolunun böyük hissəsini gedənlərin titulu.', 'title', 'epic', 1, null, false, false, 2009,
  '{"season":"new_year_2027"}'),
 ('decor_new_year_yolka', 'Kiçik yolka', 'Masanın küncündə işıqlı kiçik yolka.', 'table_decor', 'legendary', 1, null, false, false, 2010,
  '{"season":"new_year_2027","prop":"yolka","tint":"#2E7D4F"}'),
 -- premium track
 ('drink_new_year_shaxta', 'Şaxta Baba stəkanı', 'Qırmızı-ağ naxışlı armudu stəkan.', 'drink', 'epic', 1, null, false, false, 2101,
  '{"season":"new_year_2027","base_mesh":"drink_classic_tea","tint":"#C8352B"}'),
 ('tile_back_new_year_chelenk', 'Çələng daşları', 'Daşların arxasında rəngli çələng işıqları.', 'tile_back', 'rare', 1, null, false, false, 2102,
  '{"season":"new_year_2027","pattern":"chelenk","tint":"#E84855"}'),
 ('name_new_year_ishiq', 'Çələng adı', 'Bayram işıqları kimi yanıb-sönən ad.', 'name_style', 'epic', 1, null, false, false, 2103,
  '{"season":"new_year_2027","text_color":"#FFE08A","outline_color":"#7A1020","outline_strength":2,"glow_strength":0.7,"animated":true}'),
 ('drink_new_year_qarqiz', 'Qar Qız stəkanı', 'Mavi-gümüşü naxışlı armudu stəkan.', 'drink', 'epic', 1, null, false, false, 2104,
  '{"season":"new_year_2027","base_mesh":"drink_classic_tea","tint":"#7FB8E6"}'),
 ('snack_new_year_tort', 'Bayram tortu', 'Gecəyarısı kəsilən kiçik Yeni il tortu.', 'snack', 'epic', 1, null, false, false, 2105,
  '{"season":"new_year_2027","base_mesh":"snack_lokum","tint":"#F3E2C7"}'),
 ('decor_new_year_hediyye', 'Hədiyyə qutuları', 'Masanın yanında lentli hədiyyə qutuları.', 'table_decor', 'epic', 1, null, false, false, 2106,
  '{"season":"new_year_2027","prop":"hediyye","tint":"#C8352B"}'),
 ('tile_back_new_year_fishenq', 'Fişəng daşları', 'Daşların arxasında gecə səmasında fişənglər.', 'tile_back', 'epic', 1, null, false, false, 2107,
  '{"season":"new_year_2027","pattern":"fishenq","tint":"#3B3F8F"}'),
 ('cloth_new_year_bayram', 'Bayram süfrəsi', 'Qırmızı-qızılı Yeni il süfrəsi.', 'table_cloth', 'legendary', 1, null, false, false, 2108,
  '{"season":"new_year_2027","cloth":"bayram","tint":"#8E1F2F"}'),
 ('tile_back_new_year_qizil', 'Qızıl gecəyarısı daşları', 'Saat 12-ni vuranda parlayan qızılı naxış.', 'tile_back', 'legendary', 1, null, false, false, 2109,
  '{"season":"new_year_2027","pattern":"qizil_gece","tint":"#E8BE62","animated":true}'),
 ('title_new_year_shaxta', 'Çayxananın Şaxta Babası', 'Yeni il yolunun tam sahibi.', 'title', 'legendary', 1, null, false, false, 2110,
  '{"season":"new_year_2027"}'),
 -- community stages
 ('badge_new_year_birlik', 'Qar naxışı', 'Çayxananın pəncərələrini birlikdə bəzəyənlərin nişanı.', 'badge', 'rare', 1, null, false, false, 2201,
  '{"season":"new_year_2027","community":true,"tint":"#8FC3EE"}'),
 ('name_new_year_birlik', 'Yolka işığı', 'Birlikdə yandırılan yolkanın yaşıl-qızılı rəngi.', 'name_style', 'epic', 1, null, false, false, 2202,
  '{"season":"new_year_2027","community":true,"text_color":"#7FD39A","outline_color":"#5A4410","outline_strength":2,"glow_strength":0.4,"animated":false}'),
 ('tile_back_new_year_birlik', 'Birlik çələngi', 'Hər oyunçunun bir işığı olan çələng naxışı.', 'tile_back', 'epic', 1, null, false, false, 2203,
  '{"season":"new_year_2027","community":true,"pattern":"birlik_chelenk","tint":"#FFD966"}'),
 ('decor_new_year_qar_qlobusu', 'Qar qlobusu', 'İçində kiçik çayxana olan qar qlobusu. Bütün oyunçuların birlikdə qazandığı hədiyyə.', 'table_decor', 'legendary', 1, null, false, false, 2204,
  '{"season":"new_year_2027","community":true,"prop":"qar_qlobusu","tint":"#BFE0FF"}');

-- Sunday (isodow 7) is the family day: double XP and a double match cap. 25 tiers of 100 XP fit a short season:
-- about four matches a day reach the end.
insert into public.season_definitions(season_key, title, subtitle, starts_at, ends_at, claim_until, tier_xp, max_tier,
    daily_match_xp_cap, bonus_weekday, bonus_multiplier, premium_item_key, theme) values
 ('new_year_2027', 'Yeni il', 'Qar yağır, çay dəmlənir: çayxananı birlikdə bəzəyək.',
  '2026-12-15T00:00:00+04:00', '2027-01-11T00:00:00+04:00', '2027-01-25T00:00:00+04:00',
  100, 25, 300, 7, 2, 'season_new_year_2027_pass',
  '{"palette":{"primary":"#2F6FB3","accent":"#C8352B","gold":"#E8BE62"},
    "music":"new_year_cafe",
    "community_title":"Çayxananı birlikdə bəzəyək",
    "countdown_at":"2027-01-01T00:00:00+04:00",
    "win_flourish":"fireworks",
    "cafe_decor":[
      {"key":"snowfall","stage":0},
      {"key":"frost_windows","stage":1},
      {"key":"yolka","stage":2},
      {"key":"garland","stage":3},
      {"key":"snow_globe","stage":4}],
    "chapters":[
      {"key":"ilk_qar","title":"İlk qar","starts_at":"2026-12-15T00:00:00+04:00"},
      {"key":"yolka","title":"Yolka bəzənir","starts_at":"2026-12-22T00:00:00+04:00"},
      {"key":"hemreylik","title":"Həmrəylik və bayram gecəsi","starts_at":"2026-12-31T00:00:00+04:00"},
      {"key":"yeni_il","title":"Yeni ilin ilk günləri","starts_at":"2027-01-01T00:00:00+04:00"}]}');
insert into dominonline_private.season_community(season_key) values ('new_year_2027');
insert into public.season_tiers(season_key, track, tier, item_key) values
 ('new_year_2027','free',1,'badge_new_year_2027'), ('new_year_2027','free',3,'name_new_year_qar'),
 ('new_year_2027','free',5,'drink_new_year_mandarin_tea'), ('new_year_2027','free',7,'snack_new_year_naringi'),
 ('new_year_2027','free',9,'tile_back_new_year_qar'), ('new_year_2027','free',12,'decor_new_year_chelenk'),
 ('new_year_2027','free',15,'snack_new_year_shekerbura'), ('new_year_2027','free',18,'cloth_new_year_qar'),
 ('new_year_2027','free',21,'title_new_year_qish'), ('new_year_2027','free',25,'decor_new_year_yolka'),
 ('new_year_2027','premium',1,'drink_new_year_shaxta'), ('new_year_2027','premium',4,'tile_back_new_year_chelenk'),
 ('new_year_2027','premium',7,'name_new_year_ishiq'), ('new_year_2027','premium',10,'drink_new_year_qarqiz'),
 ('new_year_2027','premium',13,'snack_new_year_tort'), ('new_year_2027','premium',16,'decor_new_year_hediyye'),
 ('new_year_2027','premium',19,'tile_back_new_year_fishenq'), ('new_year_2027','premium',22,'cloth_new_year_bayram'),
 ('new_year_2027','premium',24,'tile_back_new_year_qizil'), ('new_year_2027','premium',25,'title_new_year_shaxta');
-- One unit per XP-earning finished match by any player. The player base is still small, so the targets are
-- reachable; raise them with an UPDATE (the owner's stretch idea: 100 000 for the snow globe).
insert into public.season_community_stages(season_key, stage, target, title, item_key) values
 ('new_year_2027', 1, 2500, 'Pəncərələrə qar naxışı düşdü', 'badge_new_year_birlik'),
 ('new_year_2027', 2, 8000, 'Çayxananın yolkası işıqlandı', 'name_new_year_birlik'),
 ('new_year_2027', 3, 20000, 'Hər masanın üstünə çələng asıldı', 'tile_back_new_year_birlik'),
 ('new_year_2027', 4, 50000, 'Qar qlobusu hamıya', 'decor_new_year_qar_qlobusu');

notify pgrst, 'reload schema';
commit;
