(() => {
  // Every write here is checked on the server: admin RPCs call dominonline_private.require_admin() and
  // site tables use row-level security against the account's 'admin' role. Hiding the page from
  // non-admins is only presentation. Contract for the GM RPCs: Docs/ADMIN_GM_PLAN.md.
  //
  // Server text is always rendered as plain text: every element is built with h() below, which only
  // ever sets textContent / attributes, never innerHTML.
  const { client, $, say } = site;

  // DOM helpers -----------------------------------------------------------------------------------
  function h(tag, props, ...kids) {
    const el = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {})) {
      if (v === undefined || v === null || v === false) continue;
      if (k === "class") el.className = v;
      else if (k === "text") el.textContent = String(v);
      else if (k === "data") Object.entries(v).forEach(([dk, dv]) => { el.dataset[dk] = String(dv); });
      else if (k.startsWith("on")) el.addEventListener(k.slice(2), v);
      else if (k === "checked" || k === "value" || k === "disabled" || k === "hidden") el[k] = v;
      else el.setAttribute(k, v === true ? "" : String(v));
    }
    for (const kid of kids.flat(Infinity)) {
      if (kid === null || kid === undefined || kid === false) continue;
      el.append(kid instanceof Node ? kid : document.createTextNode(String(kid)));
    }
    return el;
  }
  const fill = (el, nodes, empty) => {
    const list = (nodes || []).filter(Boolean);
    el.replaceChildren(...(list.length ? list : [h("li", { class: "muted", text: empty || "Boşdur." })]));
  };
  const btn = (label, onclick, cls) => h("button", { type: "button", class: "btn" + (cls ? " " + cls : ""), text: label, onclick });
  const li = (...kids) => h("li", null, ...kids);
  const grow = (title, ...smalls) => h("div", { class: "grow" }, h("b", { text: title }),
    ...smalls.filter(s => s !== null && s !== undefined && s !== "").map(s => h("small", { text: s })));
  const badge = (text, cls) => h("span", { class: "badge" + (cls ? " " + cls : ""), text });

  const fmt = n => (n === null || n === undefined || n === "") ? "—" : Number(n).toLocaleString("az-AZ");
  const signed = n => (Number(n) > 0 ? "+" : "") + fmt(n);
  const when = t => t ? new Date(t).toLocaleString("az-AZ", { dateStyle: "short", timeStyle: "short" }) : "";
  const ago = t => {
    if (!t) return "heç vaxt";
    const s = (Date.now() - new Date(t).getTime()) / 1000;
    if (s < 120) return "indi";
    if (s < 3600) return Math.round(s / 60) + " dəq əvvəl";
    if (s < 86400) return Math.round(s / 3600) + " saat əvvəl";
    return Math.round(s / 86400) + " gün əvvəl";
  };
  const forever = t => t && new Date(t).getFullYear() > new Date().getFullYear() + 50;
  const banUntil = t => forever(t) ? "həmişəlik" : when(t) + "-dək";
  const isBanned = p => p?.banned_until && new Date(p.banned_until) > new Date();
  // datetime-local <-> ISO, in the admin's local time zone.
  const toLocalInput = t => {
    if (!t) return "";
    const d = new Date(t);
    return new Date(d.getTime() - d.getTimezoneOffset() * 60000).toISOString().slice(0, 16);
  };
  const fromLocalInput = v => v ? new Date(v).toISOString() : null;
  const today = () => new Date().toISOString().slice(0, 10);
  const slugify = t => t.toLowerCase()
    .replace(/[əä]/g, "e").replace(/ı/g, "i").replace(/ö/g, "o").replace(/ü/g, "u")
    .replace(/ş/g, "s").replace(/ç/g, "c").replace(/ğ/g, "g")
    .replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "").slice(0, 64);

  // Server calls ----------------------------------------------------------------------------------
  // Admin RPCs answer {error: "admin_..."} or raise (admin_required, invalid input). Both end up here
  // and are shown in Azerbaijani; an unknown code is shown as-is so nothing fails silently.
  const ERR = {
    admin_required: "Admin hüququ yoxdur. Yenidən daxil ol.",
    price_editor_required: "Qiymət dəyişmək hüququn yoxdur. Yenidən daxil ol.",
    price_invalid: "Qiymət 0–10 000 000 arası tam ədəd olmalıdır.",
    club_admin_required: "Admin hüququ yoxdur.",
    admin_self_ban: "Özünü bloklaya bilməzsən.",
    admin_self_demote: "Özünü adminlikdən çıxara bilməzsən.",
    admin_self: "Bunu öz hesabına edə bilməzsən.",
    admin_self_coins: "Özündən coin götürə bilməzsən.",
    admin_target_is_admin: "Admini bloklamaq olmaz. Əvvəlcə adminlikdən çıxar.",
    admin_ban_reason_required: "Səbəb yaz (3–200 simvol).",
    admin_ban_days_invalid: "Gün sayı 1–3650 olmalıdır.",
    admin_player_not_found: "Oyunçu tapılmadı.",
    admin_rule_invalid: "Yanlış dəyər: coin 0–1000, reklamla 0–5000, XP 0–1000; açıq qayda 0 coin ola bilməz.",
    admin_rule_unknown: "Belə qayda yoxdur.",
    admin_amount_invalid: "Miqdar 1 ilə 1 000 000 arasında olmalıdır (mənfi də ola bilər).",
    admin_delta_invalid: "Miqdar 1 ilə 1 000 000 arasında olmalıdır (mənfi də ola bilər).",
    admin_reason_required: "Səbəb yaz (3–200 simvol).",
    admin_reason_invalid: "Səbəb yaz (3–200 simvol).",
    admin_balance_negative: "Oyunçunun balansı bu qədər deyil — balans 0-dan aşağı düşə bilməz.",
    admin_dates_invalid: "Bitmə vaxtı başlamadan sonra olmalı və ən çox 60 gün davam etməlidir.",
    admin_invalid_request: "Sorğu yanlışdır (boş və ya səhv dəyər).",
    admin_item_grant_failed: "Əşya verilmədi (bəlkə artıq var və ya deaktivdir).",
    admin_patch_rejected: "Bu sahəni dəyişmək olmaz və ya dəyər icazəli aralıqda deyil.",
    admin_style_invalid: "Elan növü yanlışdır.",
    admin_text_invalid: "Mətn uzunluğu yanlışdır: başlıq 1–80, mətn ən çox 500 simvol.",
    admin_insufficient_balance: "Oyunçunun balansı bu qədər deyil — balans 0-dan aşağı düşə bilməz.",
    insufficient_coins: "Oyunçunun balansı bu qədər deyil — balans 0-dan aşağı düşə bilməz.",
    admin_item_not_found: "Belə əşya yoxdur.",
    admin_item_unknown: "Belə əşya yoxdur.",
    admin_item_not_owned: "Oyunçuda bu əşya yoxdur.",
    admin_item_already_owned: "Oyunçuda bu əşya artıq var.",
    admin_item_protected: "Bu əşya götürülə bilməz (standart ad).",
    admin_name_invalid: "Ad 1–64 simvol olmalıdır.",
    admin_display_name_invalid: "Ad 1–64 simvol olmalıdır.",
    admin_message_invalid: "Başlıq 1–80, mətn ən çox 500 simvol olmalıdır.",
    admin_title_invalid: "Başlıq 1–80 simvol olmalıdır.",
    admin_body_invalid: "Mətn ən çox 500 simvol olmalıdır.",
    admin_announcement_invalid: "Elan yanlışdır: başlıq 1–80, mətn ≤500, bitmə başlamadan sonra, ən çox 60 gün.",
    admin_announcement_dates_invalid: "Bitmə vaxtı başlamadan sonra olmalı və ən çox 60 gün davam etməlidir.",
    admin_announcement_style_invalid: "Elan növü yanlışdır.",
    admin_announcement_not_found: "Elan tapılmadı (bəlkə artıq bitib).",
    admin_cosmetic_not_found: "Əşya tapılmadı.",
    admin_patch_invalid: "Yanlış dəyər və ya icazəsiz sahə.",
    admin_patch_empty: "Heç nə dəyişməyib.",
    admin_season_not_found: "Mövsüm tapılmadı.",
    admin_report_not_found: "Şikayət tapılmadı (bəlkə artıq həll olunub).",
    admin_config_missing: "Ayar tapılmadı.",
    flag_not_open: "Bu qeyd artıq baxılıb.",
    club_not_found: "Klub tapılmadı.",
    invalid_status: "Yanlış status.",
  };
  function errText(code) {
    const c = String(code || "").trim();
    if (ERR[c]) return ERR[c];
    const hit = Object.keys(ERR).find(k => c.includes(k));
    if (hit) return ERR[hit];
    if (/Could not find the function|does not exist|PGRST202/i.test(c))
      return "Bu funksiya serverdə hələ yoxdur (miqrasiya tətbiq olunmayıb).";
    if (/violates check constraint|invalid input syntax|out of range/i.test(c)) return "Yanlış dəyər — server qəbul etmədi.";
    if (/JWT|session|not authenticated/i.test(c)) return "Sessiya bitib. Səhifəni yenilə və yenidən daxil ol.";
    if (/Failed to fetch|NetworkError|network/i.test(c)) return "Şəbəkə xətası. İnterneti yoxla.";
    return "Alınmadı: " + c;
  }
  async function call(name, args, msgEl) {
    let data, error;
    try { ({ data, error } = await client.rpc(name, args || {})); }
    catch (e) { error = { message: e?.message || String(e) }; }
    const code = error?.message || (data && typeof data === "object" && !Array.isArray(data) ? data.error : null);
    if (code) {
      if (msgEl) say(msgEl, errText(code) + (code === "admin_balance_negative" && data?.coins !== undefined ? ` (indiki balans: ${fmt(data.coins)})` : ""));
      return null;
    }
    return data ?? {};
  }
  // Every destructive action goes through this native confirm dialog.
  const sure = text => window.confirm(text);

  // Labels ----------------------------------------------------------------------------------------
  const SOURCE = {
    admin_grant: "Admin hədiyyəsi", correction: "Admin düzəlişi", purchase: "Alış", shop_purchase: "Alış",
    vs_computer_complete: "Kompüterə qarşı matç", online_match_complete: "Online matç", online_match_win: "Online qələbə",
    tournament_match_complete: "Turnir matçı", tournament_win: "Turnir qələbəsi", tournament_entry: "Turnir girişi",
    tournament_refund: "Turnir qaytarması", rewarded_ad: "Reklam", daily_reward: "Gündəlik hədiyyə", daily_tea: "Pulsuz çay",
    signup_bonus: "Qeydiyyat bonusu", bring_friend: "Dost dəvəti", season_reward: "Mövsüm mükafatı",
    weekly_cup: "Həftəlik kubok", club_reward: "Klub mükafatı", computer_level: "Kompüter səviyyəsi",
  };
  const src = s => SOURCE[s] || s || "";
  const RULE = { vs_computer_complete: "Kompüterə qarşı matç", online_match_complete: "Online matç",
                 online_match_win: "Online qələbə", tournament_match_complete: "Turnir matçı",
                 tournament_win: "Turnir qələbəsi", admin_grant: "Admin hədiyyəsi" };
  const MODE = { team_2v2: "2x2", duel_1v1: "1x1", "1v1": "1x1", "2v2": "2x2", bazar: "Bazar", klassik: "Klassik",
                 classic_block: "Klassik blok", besler: "Beşlər", master96: "Master 96", tournament: "Turnir" };
  const mode = m => MODE[m] || m || "";
  const ANN_STYLE = { info: "Məlumat", event: "Tədbir", warning: "Xəbərdarlıq", maintenance: "Texniki iş" };
  const FLAG_KIND = { win_trading: "Qələbə alveri", collusion: "Sövdələşmə", leaver: "Oyundan qaçma",
                      afk: "Passiv oyun", smurf: "İkinci hesab" };

  // Tabs ------------------------------------------------------------------------------------------
  const loaders = {};
  let salesMode = false;
  const loaded = new Set();
  function showTab(name, force) {
    document.querySelectorAll("[data-tab]").forEach(x => x.setAttribute("aria-selected", String(x.dataset.tab === name)));
    document.querySelectorAll("[data-pane]").forEach(p => { p.hidden = p.dataset.pane !== name; });
    document.querySelector(`[data-tab="${name}"]`)?.scrollIntoView({ block: "nearest", inline: "center" });
    if (loaders[name] && (force || !loaded.has(name))) { loaded.add(name); loaders[name](); }
  }
  document.querySelectorAll("[data-tab]").forEach(b => { b.onclick = () => showTab(b.dataset.tab, true); });

  // Dashboard -------------------------------------------------------------------------------------
  const TILES = [
    ["online_now", "İndi oyunda", "players"], ["online_15m", "Son 15 dəqiqədə"], ["players_total", "Bütün oyunçular", "players"],
    ["players_new_24h", "Yeni (24 saat)"], ["matches_24h", "Matçlar (24 saat)", "matches"], ["coins_total", "Dövriyyədə coin", "shop"],
    ["open_reports_7d", "Şikayətlər (7 gün)", "reports", true], ["open_fair_play_flags", "Açıq fair play qeydi", "reports", true],
    ["active_bans", "Bloklananlar", "players"], ["active_announcements", "Aktiv oyun elanı", "ann"],
  ];
  async function loadDash() {
    const d = await call("admin_dashboard", {}, $("dash-msg"));
    if (!d) return;
    say($("dash-msg"), "");
    $("dash-tiles").replaceChildren(...TILES.map(([k, label, tab, alertWhenAny]) => {
      const cls = "tile" + (alertWhenAny && Number(d[k]) > 0 ? " alert" : "");
      const kids = [h("b", { text: fmt(d[k]) }), h("span", { text: label })];
      return tab ? h("button", { type: "button", class: cls, onclick: () => showTab(tab, true) }, kids) : h("div", { class: cls }, kids);
    }));
    $("dash-time").textContent = d.server_time ? "Server vaxtı: " + when(d.server_time) : "";
    $("rp-count").textContent = Number(d.open_reports_7d) > 0 ? `(${d.open_reports_7d})` : "";
  }
  loaders.dash = loadDash;
  $("dash-refresh").onclick = loadDash;

  // Players: search + bans ------------------------------------------------------------------------
  // Ban length: "" -> null (permanent), "1".."3650" -> that number, anything else -> undefined
  // (refused). A bad answer must never reach the server as NaN -> null -> permanent.
  function parseBanDays(text) {
    const t = String(text ?? "").trim();
    if (t === "") return null;
    if (!/^\d+$/.test(t)) return undefined;
    const n = Number(t);
    return Number.isInteger(n) && n >= 1 && n <= 3650 ? n : undefined;
  }
  const playerTitle = p => `${p.display_name || p.username || "?"}${p.username ? " (@" + p.username + ")" : ""}`;
  const openLink = (label, userId) => userId
    ? h("button", { type: "button", class: "linkish", text: label, onclick: () => openPlayer(userId) })
    : h("span", { text: label });

  async function loadBans() {
    const bans = await call("admin_list_bans", {}, $("pl-msg"));
    if (!bans) return;
    fill($("ban-list"), bans.map(b => li(
      grow(playerTitle(b), [b.reason, banUntil(b.banned_until), b.banned_by].filter(Boolean).join(" · ")),
      btn("Kart", () => openPlayer(b.user_id)),
      btn("Blokdan çıxar", () => unban(b.user_id, playerTitle(b), $("pl-msg"))),
    )), "Bloklanmış oyunçu yoxdur.");
  }
  async function unban(userId, name, msgEl) {
    if (!sure(`${name} blokdan çıxarılsın?`)) return;
    if (await call("admin_set_player_ban", { p_user: userId, p_banned: false, p_reason: "" }, msgEl)) {
      say(msgEl, "Blok götürüldü.", true);
      afterPlayerChange(userId);
    }
  }
  $("pl-form").onsubmit = async e => {
    e.preventDefault();
    const q = $("pl-q").value.trim();
    // A pasted UUID opens the card straight away.
    if (/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i.test(q)) return openPlayer(q);
    const rows = await call("admin_find_players", { p_query: q }, $("pl-msg"));
    if (!rows) return;
    say($("pl-msg"), rows.length ? "" : "Heç kim tapılmadı (ən azı 2 simvol).");
    fill($("pl-list"), rows.map(p => li(
      grow(playerTitle(p), [`Səviyyə ${p.level}`, `${fmt(p.coins)} coin`, `${fmt(p.online_matches)} online matç`,
        when(p.created_at), isBanned(p) ? "bloklu: " + (p.ban_reason || "") : ""].filter(Boolean).join(" · ")),
      p.is_admin ? badge("Admin", "on") : null,
      btn("Aç", () => openPlayer(p.id), "primary"),
    )), "");
  };

  // Player card -----------------------------------------------------------------------------------
  let cur = null;          // last admin_get_player result
  let curId = null;
  let myId = null;
  async function openPlayer(userId, scroll = true) {
    if (!userId) return;
    showTab("players");
    if (userId !== curId) say($("gm-out"), "");
    curId = userId;
    $("card").hidden = false;
    say($("pc-msg"), "Yüklənir…", true);
    const r = await call("admin_get_player", { p_user: userId }, $("pc-msg"));
    if (curId !== userId) return;   // another card was opened meanwhile
    if (!r) { cur = null; return; }
    cur = r;
    say($("pc-msg"), "");
    renderCard();
    ensureItemOptions();
    if (scroll) $("card").scrollIntoView({ behavior: "smooth", block: "start" });
  }
  function afterPlayerChange(userId) {
    loadBans();
    if (userId && userId === curId) openPlayer(userId, false);
    loaded.delete("dash");
  }
  $("pc-reload").onclick = () => openPlayer(curId);
  $("pc-close").onclick = () => { $("card").hidden = true; cur = null; curId = null; };

  function renderCard() {
    const p = cur.profile || {};
    $("pc-name").textContent = p.display_name || p.username || "?";
    $("pc-sub").textContent = [p.username ? "@" + p.username : "", "ID: " + (p.id || curId)].filter(Boolean).join(" · ");
    const club = cur.club;
    $("pc-badges").replaceChildren(...[
      p.is_admin ? badge("Admin", "on") : null,
      isBanned(p) ? badge("Bloklu: " + banUntil(p.banned_until) + (p.ban_reason ? " — " + p.ban_reason : ""), "bad") : null,
      club ? badge("Klub: " + (club.name || club.title || club.id || "")) : null,
    ].filter(Boolean));
    const rating = cur.rating && typeof cur.rating === "object" ? (cur.rating.rating ?? cur.rating.elo ?? cur.rating.points) : cur.rating;
    $("pc-tiles").replaceChildren(...[
      ["Səviyyə", fmt(p.level)], ["XP", fmt(p.xp)], ["Coin", fmt(p.coins)], ["Reytinq", fmt(rating)],
      ["Qeydiyyat", p.created_at ? new Date(p.created_at).toLocaleDateString("az-AZ") : "—"], ["Son görünmə", ago(p.last_seen_at)],
    ].map(([label, v]) => h("div", { class: "tile" }, h("b", { text: v }), h("span", { text: label }))));

    // GM form state that depends on the player.
    $("gm-rename-n").value = p.display_name || "";
    const banned = isBanned(p);
    $("gm-ban-fields").hidden = banned;
    $("gm-ban-btn").textContent = banned ? "Blokdan çıxar" : "Blokla";
    $("gm-ban-btn").className = "btn block " + (banned ? "" : "danger");
    $("gm-admin-btn").textContent = p.is_admin ? "Adminlikdən çıxar" : "Admin et";
    $("gm-admin-btn").className = "btn block " + (p.is_admin ? "danger" : "");
    $("gm-admin-btn").disabled = !!(p.is_admin && myId && p.id === myId);
    const clubId = club && (club.id || club.club_id);
    $("gm-club-btn").hidden = !clubId;
    $("gm-sales-btn").hidden = !!p.is_admin;
    $("gm-sales-btn").textContent = "Satış mütəxəssisi…";
    curRole = null;
    call("admin_get_role", { p_user: p.id }).then(role => {
      if (cur?.profile?.id !== p.id) return;
      curRole = typeof role === "string" ? role : null;
      $("gm-sales-btn").textContent = curRole === "sales" ? "Satış mütəxəssisliyindən çıxar" : "Satış mütəxəssisi et";
      $("gm-sales-btn").className = "btn block " + (curRole === "sales" ? "danger" : "");
    });

    const inv = cur.inventory || [];
    $("pc-inv-n").textContent = `(${inv.length})`;
    fill($("pc-inv"), inv.map(i => li(
      grow(i.display_name || i.item_key, [i.category, i.item_key, i.quantity > 1 ? "×" + i.quantity : "", src(i.source),
        when(i.acquired_at), i.expires_at ? "bitir: " + when(i.expires_at) : ""].filter(Boolean).join(" · ")),
      i.item_key === "name_standard" ? null : btn("Götür", () => revokeItem(i), "danger"),
    )), "Əşya yoxdur.");

    const tx = rows => rows.map(t => li(
      h("span", { class: "num " + (Number(t.amount) < 0 ? "minus" : "plus"), text: signed(t.amount) }),
      grow(src(t.source), [when(t.created_at), t.balance_after !== undefined && t.balance_after !== null ? "sonra: " + fmt(t.balance_after) : "",
        t.reference_id ? String(t.reference_id) : ""].filter(Boolean).join(" · ")),
    ));
    fill($("pc-coins"), tx(cur.coin_tx || []), "Coin hərəkəti yoxdur.");
    fill($("pc-xp"), tx(cur.xp_tx || []), "XP hərəkəti yoxdur.");

    fill($("pc-matches"), (cur.matches || []).map(m => {
      const won = m.won === true || m.result === "win" || m.result === "won";
      const lost = m.won === false || m.result === "loss" || m.result === "lost";
      return li(
        badge(won ? "Qələbə" : lost ? "Məğlubiyyət" : (m.result || "—"), won ? "on" : lost ? "bad" : ""),
        grow(m.mode ? mode(m.mode) : "Matç", [when(m.created_at || m.finished_at), m.coins ? signed(m.coins) + " coin" : "", m.xp ? signed(m.xp) + " XP" : ""]
          .filter(Boolean).join(" · ")),
      );
    }), "Matç yoxdur.");

    $("pc-rep-made").textContent = cur.reports_made_count ? `· özü ${cur.reports_made_count} şikayət edib` : "";
    fill($("pc-reports"), (cur.reports_against || []).map(r => li(
      grow(r.reason || "Şikayət", r.details, [when(r.created_at), r.reporter_name || r.reporter ? "kimdən: " + (r.reporter_name || r.reporter) : ""]
        .filter(Boolean).join(" · ")),
    )), "Şikayət yoxdur.");
    fill($("pc-flags"), (cur.fair_play_flags || []).map(f => li(
      grow(FLAG_KIND[f.kind] || f.kind || "Qeyd", [`ağırlıq ${f.severity ?? "—"}`, `${f.hits ?? 0} dəfə`, f.status, when(f.updated_at || f.created_at), f.note]
        .filter(Boolean).join(" · ")),
    )), "Qeyd yoxdur.");
  }

  const curName = () => cur?.profile ? playerTitle(cur.profile) : "oyunçu";
  const reasonOk = v => v.trim().length >= 3 && v.trim().length <= 200;
  function parseDelta(v) {
    const t = String(v).trim();
    if (!/^-?\d+$/.test(t)) return null;
    const n = Number(t);
    return n !== 0 && Math.abs(n) <= 1000000 ? n : null;
  }

  $("gm-coins").onsubmit = async e => {
    e.preventDefault();
    if (!curId) return;
    const n = parseDelta($("gm-coins-n").value), reason = $("gm-coins-r").value;
    if (n === null) return say($("gm-out"), ERR.admin_amount_invalid);
    if (!reasonOk(reason)) return say($("gm-out"), ERR.admin_reason_required);
    if (n < 0 && !sure(`${curName()} hesabından ${fmt(-n)} coin GÖTÜRÜLSÜN?\nSəbəb: ${reason.trim()}`)) return;
    if (n > 0 && n >= 100000 && !sure(`${curName()} hesabına ${fmt(n)} coin verilsin?`)) return;
    const r = await call("admin_adjust_coins", { p_user: curId, p_delta: n, p_reason: reason.trim() }, $("gm-out"));
    if (!r) return;
    say($("gm-out"), `${signed(n)} coin tətbiq olundu.` + (r.coins !== undefined ? ` Yeni balans: ${fmt(r.coins)}.` : ""), true);
    $("gm-coins").reset();
    afterPlayerChange(curId);
  };
  $("gm-xp").onsubmit = async e => {
    e.preventDefault();
    if (!curId) return;
    const n = parseDelta($("gm-xp-n").value), reason = $("gm-xp-r").value;
    if (n === null) return say($("gm-out"), ERR.admin_amount_invalid);
    if (!reasonOk(reason)) return say($("gm-out"), ERR.admin_reason_required);
    if (n < 0 && !sure(`${curName()} hesabından ${fmt(-n)} XP GÖTÜRÜLSÜN?\nSəbəb: ${reason.trim()}`)) return;
    const r = await call("admin_adjust_xp", { p_user: curId, p_delta: n, p_reason: reason.trim() }, $("gm-out"));
    if (!r) return;
    say($("gm-out"), `${signed(n)} XP tətbiq olundu.` + (r.level !== undefined ? ` İndi: səviyyə ${r.level}, ${fmt(r.xp)} XP.` : ""), true);
    $("gm-xp").reset();
    afterPlayerChange(curId);
  };
  $("gm-item").onsubmit = async e => {
    e.preventDefault();
    if (!curId) return;
    const key = $("gm-item-k").value, reason = $("gm-item-r").value;
    if (!key) return say($("gm-out"), "Əşya seç.");
    if (!reasonOk(reason)) return say($("gm-out"), ERR.admin_reason_required);
    const r = await call("admin_grant_item", { p_user: curId, p_item_key: key, p_reason: reason.trim() }, $("gm-out"));
    if (!r) return;
    say($("gm-out"), "Əşya verildi: " + ($("gm-item-k").selectedOptions[0]?.textContent || key), true);
    $("gm-item-r").value = "";
    afterPlayerChange(curId);
  };
  async function revokeItem(i) {
    const reason = window.prompt(`"${i.display_name || i.item_key}" ${curName()} hesabından götürülsün.\nSəbəb (3–200 simvol):`);
    if (reason === null) return;
    if (!reasonOk(reason)) return say($("gm-out"), ERR.admin_reason_required);
    if (!sure(`Əminsən? "${i.display_name || i.item_key}" GÖTÜRÜLƏCƏK (taxılıbsa çıxarılacaq).`)) return;
    if (await call("admin_revoke_item", { p_user: curId, p_item_key: i.item_key, p_reason: reason.trim() }, $("gm-out"))) {
      say($("gm-out"), "Əşya götürüldü.", true);
      afterPlayerChange(curId);
    }
  }
  $("gm-unlock").onclick = async () => {
    if (!curId || !sure(`${curName()} üçün mağazadakı BÜTÜN əşyalar açılsın?`)) return;
    const r = await call("admin_unlock_all_cosmetics_for", { p_user: curId }, $("gm-out"));
    if (!r) return;
    say($("gm-out"), "Bütün əşyalar açıldı." + (r.granted !== undefined ? ` Yeni: ${fmt(r.granted)}.` : ""), true);
    afterPlayerChange(curId);
  };
  $("gm-rename").onsubmit = async e => {
    e.preventDefault();
    if (!curId) return;
    const name = $("gm-rename-n").value.trim(), reason = $("gm-rename-r").value;
    if (name.length < 1 || name.length > 64) return say($("gm-out"), ERR.admin_name_invalid);
    if (!reasonOk(reason)) return say($("gm-out"), ERR.admin_reason_required);
    if (!sure(`Ad "${cur?.profile?.display_name || ""}" → "${name}" olsun?`)) return;
    if (await call("admin_rename_player", { p_user: curId, p_display_name: name, p_reason: reason.trim() }, $("gm-out"))) {
      say($("gm-out"), "Ad dəyişdirildi.", true);
      $("gm-rename-r").value = "";
      afterPlayerChange(curId);
    }
  };
  $("gm-msg").onsubmit = async e => {
    e.preventDefault();
    if (!curId) return;
    const title = $("gm-msg-t").value.trim(), body = $("gm-msg-b").value.trim();
    if (title.length < 1 || title.length > 80 || body.length > 500) return say($("gm-out"), ERR.admin_message_invalid);
    if (await call("admin_send_message", { p_user: curId, p_title: title, p_body: body }, $("gm-out"))) {
      say($("gm-out"), "Mesaj göndərildi — oyunçu oyunda görəcək.", true);
      $("gm-msg").reset();
    }
  };
  $("gm-ban").onsubmit = async e => {
    e.preventDefault();
    if (!curId || !cur) return;
    const p = cur.profile || {};
    if (isBanned(p)) return unban(curId, curName(), $("gm-out"));
    const reason = $("gm-ban-r").value;
    if (!reasonOk(reason)) return say($("gm-out"), ERR.admin_ban_reason_required);
    const days = parseBanDays($("gm-ban-d").value);
    if (days === undefined) return say($("gm-out"), "Gün sayı 1–3650 arası tam ədəd olmalıdır. Blok tətbiq olunmadı.");
    if (!sure(`${curName()} ${days === null ? "HƏMİŞƏLİK" : days + " günlük"} bloklansın?\nBütün cihazlardan çıxarılacaq.\nSəbəb: ${reason.trim()}`)) return;
    const r = await call("admin_set_player_ban", { p_user: curId, p_banned: true, p_reason: reason.trim(), p_days: days }, $("gm-out"));
    if (!r) return;
    say($("gm-out"), "Bloklandı: " + banUntil(r.banned_until), true);
    $("gm-ban-r").value = "";
    afterPlayerChange(curId);
  };
  $("gm-admin-btn").onclick = async () => {
    if (!curId || !cur) return;
    const make = !cur.profile?.is_admin;
    if (make && !sure(`${curName()} ADMİN edilsin? O, bu paneldəki hər şeyi edə biləcək.`)) return;
    if (!make && !sure(`${curName()} adminlikdən ÇIXARILSIN?`)) return;
    if (await call("admin_set_admin", { p_user: curId, p_is_admin: make }, $("gm-out"))) {
      say($("gm-out"), make ? "Admin edildi." : "Adminlikdən çıxarıldı.", true);
      afterPlayerChange(curId);
    }
  };
  let curRole = null;
  $("gm-sales-btn").onclick = async () => {
    if (!curId || !cur || !curRole || cur.profile?.is_admin) return;
    const make = curRole !== "sales";
    if (make && !sure(`${curName()} SATIŞ MÜTƏXƏSSİSİ edilsin? O, yalnız mağaza qiymətlərini dəyişə biləcək.`)) return;
    if (!make && !sure(`${curName()} satış mütəxəssisliyindən çıxarılsın?`)) return;
    if (await call("admin_set_sales", { p_user: curId, p_is_sales: make }, $("gm-out"))) {
      say($("gm-out"), make ? "Satış mütəxəssisi edildi. Qiymətləri bu paneldə dəyişə biləcək." : "Satış mütəxəssisliyindən çıxarıldı.", true);
      afterPlayerChange(curId);
    }
  };
  $("gm-club-btn").onclick = async () => {
    const club = cur?.club;
    const clubId = club && (club.id || club.club_id);
    if (!clubId) return;
    if (!sure(`"${club.name || club.title || clubId}" klubu tamamilə SİLİNSİN? Bütün üzvlər klubsuz qalacaq. Geri qaytarmaq olmur.`)) return;
    if (await call("admin_remove_club", { p_club_id: clubId }, $("gm-out"))) {
      say($("gm-out"), "Klub silindi.", true);
      afterPlayerChange(curId);
    }
  };

  // Cosmetics (shared by the shop tab and the grant-item select) ----------------------------------
  let cosmetics = null;
  async function fetchCosmetics(msgEl) {
    const r = await call(salesMode ? "sales_list_prices" : "admin_list_cosmetics", {}, msgEl);
    if (r) cosmetics = Array.isArray(r) ? r : [];
    return cosmetics;
  }
  async function ensureItemOptions() {
    if (!cosmetics) await fetchCosmetics($("gm-out"));
    const sel = $("gm-item-k");
    const keep = sel.value;
    const owned = new Set((cur?.inventory || []).map(i => i.item_key));
    const groups = {};
    (cosmetics || []).forEach(c => { (groups[c.category || "digər"] ||= []).push(c); });
    sel.replaceChildren(h("option", { value: "", text: cosmetics ? "Əşya seç…" : "Əşyalar yüklənmədi" }),
      ...Object.keys(groups).sort().map(cat => h("optgroup", { label: cat },
        groups[cat].map(c => h("option", { value: c.item_key, disabled: owned.has(c.item_key),
          text: `${c.display_name || c.item_key}${owned.has(c.item_key) ? " (var)" : ""}${c.is_active === false ? " (deaktiv)" : ""}` })))));
    if (keep && !owned.has(keep)) sel.value = keep;
  }

  // Shop tab --------------------------------------------------------------------------------------
  async function loadShop() {
    say($("sh-msg"), "Yüklənir…", true);
    if (!await fetchCosmetics($("sh-msg"))) return;
    say($("sh-msg"), "");
    const cats = [...new Set(cosmetics.map(c => c.category).filter(Boolean))].sort();
    const selCat = $("sh-cat").value;
    $("sh-cat").replaceChildren(h("option", { value: "", text: "Hamısı" }), ...cats.map(c => h("option", { value: c, text: c })));
    $("sh-cat").value = cats.includes(selCat) ? selCat : "";
    renderShop();
  }
  function renderShop() {
    const q = $("sh-filter").value.trim().toLowerCase(), cat = $("sh-cat").value;
    const rows = (cosmetics || []).filter(c => (!cat || c.category === cat)
      && (!q || String(c.display_name || "").toLowerCase().includes(q) || String(c.item_key).toLowerCase().includes(q)));
    fill($("sh-list"), rows.map(shopRow), "Əşya yoxdur.");
  }
  function shopRow(c) {
    if (salesMode) return priceRow(c);
    const field = (key, label, type, attrs) => h("div", null, h("label", { text: label }),
      h("input", { type, value: c[key] ?? "", "data-k": key, "aria-label": label, ...attrs }));
    const box = (key, label) => h("label", { class: "check" }, h("input", { type: "checkbox", checked: !!c[key], "data-k": key }), label);
    const row = h("li", null,
      h("div", { class: "row-actions" },
        grow(c.display_name || c.item_key, [c.item_key, c.category, c.rarity, `${fmt(c.owners)} sahib`].filter(Boolean).join(" · ")),
        c.is_active === false ? badge("Deaktiv", "bad") : badge("Aktiv", "on")),
      h("div", { class: "edit-grid" },
        h("div", { class: "wide" }, h("label", { text: "Görünən ad" }),
          h("input", { type: "text", value: c.display_name ?? "", maxlength: 100, "data-k": "display_name" })),
        field("coin_price", "Qiymət (coin)", "number", { min: 0, max: 10000000, step: 1 }),
        field("required_level", "Lazım səviyyə", "number", { min: 1, max: 200, step: 1 }),
        field("sort_order", "Sıra", "number", { step: 1 }),
        box("is_active", "Aktiv"),
        box("is_purchasable_with_coins", "Coinlə alınır")),
    );
    const save = btn("Saxla", () => saveCosmetic(c, row), "primary");
    save.disabled = true;
    row.append(h("div", { class: "row-actions" }, h("span", { class: "grow" }), save));
    row.addEventListener("input", () => { const dirty = Object.keys(cosmeticPatch(c, row)).length > 0; save.disabled = !dirty; row.classList.toggle("dirty", dirty); });
    return row;
  }
  function cosmeticPatch(c, row) {
    const patch = {};
    row.querySelectorAll("[data-k]").forEach(inp => {
      const k = inp.dataset.k;
      let v;
      if (inp.type === "checkbox") v = inp.checked;
      else if (inp.type === "number") { if (inp.value.trim() === "") return; v = Number(inp.value); }
      else v = inp.value.trim();
      const old = inp.type === "checkbox" ? !!c[k] : inp.type === "number" ? Number(c[k]) : String(c[k] ?? "");
      if (v !== old) patch[k] = v;
    });
    return patch;
  }
  async function saveCosmetic(c, row) {
    const patch = cosmeticPatch(c, row);
    if (!Object.keys(patch).length) return;
    if ("coin_price" in patch && (!Number.isInteger(patch.coin_price) || patch.coin_price < 0 || patch.coin_price > 10000000))
      return say($("sh-msg"), "Qiymət 0–10 000 000 tam ədəd olmalıdır.");
    if ("required_level" in patch && (!Number.isInteger(patch.required_level) || patch.required_level < 1 || patch.required_level > 200))
      return say($("sh-msg"), "Səviyyə 1–200 olmalıdır.");
    if ("sort_order" in patch && !Number.isInteger(patch.sort_order)) return say($("sh-msg"), "Sıra tam ədəd olmalıdır.");
    if ("display_name" in patch && (patch.display_name.length < 1 || patch.display_name.length > 100))
      return say($("sh-msg"), "Ad 1–100 simvol olmalıdır.");
    if (patch.is_active === false && !sure(`"${c.display_name || c.item_key}" mağazadan GİZLƏDİLSİN (deaktiv)?`)) return;
    const r = await call("admin_update_cosmetic", { p_item_key: c.item_key, p_patch: patch }, $("sh-msg"));
    if (!r) return;
    Object.assign(c, patch, r && typeof r === "object" && r.item ? r.item : {});
    say($("sh-msg"), `"${c.display_name || c.item_key}" yadda saxlandı.`, true);
    row.replaceWith(shopRow(c));
  }
  // Sales specialist: only the price can be changed.
  function priceRow(c) {
    const input = h("input", { type: "number", value: c.coin_price ?? "", min: 0, max: 10000000, step: 1, "aria-label": "Qiymət (coin)" });
    const row = h("li", null,
      h("div", { class: "row-actions" },
        grow(c.display_name || c.item_key, [c.item_key, c.category, c.rarity].filter(Boolean).join(" · ")),
        c.is_active === false ? badge("Deaktiv", "bad") : badge("Aktiv", "on")),
      h("div", { class: "edit-grid" }, h("div", null, h("label", { text: "Qiymət (coin)" }), input)));
    const save = btn("Saxla", async () => {
      const v = Number(input.value);
      if (input.value.trim() === "" || !Number.isInteger(v) || v < 0 || v > 10000000)
        return say($("sh-msg"), ERR.price_invalid);
      if (!sure(`"${c.display_name || c.item_key}" qiyməti ${fmt(c.coin_price)} → ${fmt(v)} coin olsun?`)) return;
      const r = await call("sales_set_price", { p_item_key: c.item_key, p_coin_price: v }, $("sh-msg"));
      if (!r) return;
      c.coin_price = v;
      say($("sh-msg"), `"${c.display_name || c.item_key}" qiyməti ${fmt(v)} coin oldu.`, true);
      row.replaceWith(priceRow(c));
    }, "primary");
    save.disabled = true;
    row.append(h("div", { class: "row-actions" }, h("span", { class: "grow" }), save));
    input.addEventListener("input", () => { const dirty = input.value.trim() !== "" && Number(input.value) !== Number(c.coin_price); save.disabled = !dirty; row.classList.toggle("dirty", dirty); });
    return row;
  }
  loaders.shop = loadShop;
  $("sh-refresh").onclick = loadShop;
  $("sh-filter").oninput = renderShop;
  $("sh-cat").onchange = renderShop;
  $("sh-unlock-me").onclick = async () => {
    if (!sure("Bütün əşyalar SƏNİN hesabında açılsın?")) return;
    const r = await call("admin_unlock_all_cosmetics", {}, $("sh-msg"));
    if (r) say($("sh-msg"), "Bütün əşyalar sənin üçün açıldı." + (r.granted !== undefined ? ` Yeni: ${fmt(r.granted)}.` : ""), true);
  };

  // Reports + fair play flags ---------------------------------------------------------------------
  async function loadReports() {
    const rows = await call("admin_list_reports", { p_limit: 100 }, $("rp-msg"));
    if (rows) {
      say($("rp-msg"), "");
      $("rp-count").textContent = rows.length ? `(${rows.length})` : "";
      fill($("rp-list"), rows.map(r => li(
        h("div", { class: "grow" },
          h("b", { text: r.reason || "Şikayət" }),
          r.details ? h("small", { class: "preline", text: r.details }) : null,
          h("small", null, "Kimə: ", openLink(r.target_name || r.target || "?", r.target),
            r.target_report_count > 1 ? ` (cəmi ${r.target_report_count} şikayət)` : "",
            " · Kimdən: ", openLink(r.reporter_name || r.reporter || "?", r.reporter),
            " · ", when(r.created_at))),
        Number(r.target_report_count) >= 3 ? badge(`${r.target_report_count}×`, "bad") : null,
        btn("Həll et", () => resolveReport(r)),
      )), "Açıq şikayət yoxdur.");
    }
    loadFlags();
  }
  async function resolveReport(r) {
    const note = window.prompt(`Şikayət həll olunsun və siyahıdan silinsin (jurnalda qalır).\nQeyd (istəyə görə):`, "");
    if (note === null) return;
    if (await call("admin_resolve_report", { p_report: r.id, p_note: note.trim() }, $("rp-msg"))) {
      say($("rp-msg"), "Şikayət həll olundu.", true);
      loadReports();
    }
  }
  async function loadFlags() {
    const rows = await call("admin_list_fair_play_flags", { p_status: $("fp-status").value, p_limit: 100 }, $("fp-msg"));
    if (!rows) return;
    say($("fp-msg"), "");
    const open = $("fp-status").value === "open";
    fill($("fp-list"), rows.map(f => li(
      h("div", { class: "grow" },
        h("b", null, openLink(f.display_name || f.username || "?", f.user_id), " — ", FLAG_KIND[f.kind] || f.kind || ""),
        h("small", { text: [`ağırlıq ${f.severity ?? "—"}`, `${f.hits ?? 0} dəfə`, f.reliability !== undefined && f.reliability !== null ? `etibar ${f.reliability}` : "",
          "son: " + when(f.updated_at), f.note ? "qeyd: " + f.note : ""].filter(Boolean).join(" · ") }),
        f.evidence ? h("small", { text: typeof f.evidence === "string" ? f.evidence : JSON.stringify(f.evidence) }) : null),
      open ? btn("Təsdiqlə", () => reviewFlag(f, "confirmed"), "danger") : null,
      open ? btn("Rədd et", () => reviewFlag(f, "dismissed")) : null,
    )), "Qeyd yoxdur.");
  }
  async function reviewFlag(f, status) {
    const note = window.prompt(status === "confirmed" ? "Qeyd TƏSDİQLƏNSİN? Qeyd (istəyə görə):" : "Qeyd rədd edilsin? Qeyd (istəyə görə):", "");
    if (note === null) return;
    if (await call("admin_review_fair_play_flag", { p_flag: f.id, p_status: status, p_note: note.trim() }, $("fp-msg"))) {
      say($("fp-msg"), status === "confirmed" ? "Təsdiqləndi." : "Rədd edildi.", true);
      loadFlags();
    }
  }
  loaders.reports = loadReports;
  $("rp-refresh").onclick = loadReports;
  $("fp-status").onchange = loadFlags;

  // Recent matches --------------------------------------------------------------------------------
  async function loadMatches() {
    const rows = await call("admin_list_recent_matches", { p_limit: 50 }, $("mt-msg"));
    if (!rows) return;
    say($("mt-msg"), "");
    fill($("mt-list"), rows.map(m => li(
      h("div", { class: "grow" },
        h("b", { text: `${m.mode ? mode(m.mode) : "Matç"} · ${when(m.finished_at)}` }),
        h("div", { class: "players-line" }, (m.players || []).map(p =>
          h("span", { class: p.won ? "won" : "" }, openLink(p.name || "?", p.user_id)))),
        h("small", { class: "muted", text: m.match_id ? "Matç: " + m.match_id : "" })),
    )), "Matç yoxdur.");
  }
  loaders.matches = loadMatches;
  $("mt-refresh").onclick = loadMatches;

  // Game config: weekly cup, fair play, seasons, announcements --------------------------------------
  let config = null;
  async function loadConfig() {
    const c = await call("admin_get_game_config", {}, $("cf-msg"));
    if (!c) return null;
    config = c;
    say($("cf-msg"), "");
    const cup = c.weekly_cup || {};
    $("cf-cup").checked = !!cup.enabled;
    $("cf-cup-info").textContent = Object.entries(cup).filter(([k]) => k !== "enabled")
      .map(([k, v]) => `${k}: ${typeof v === "object" ? JSON.stringify(v) : v}`).join(" · ");
    const fp = c.fair_play || {};
    $("cf-fp").checked = !!fp.enforce;
    $("cf-fp-info").textContent = Object.entries(fp).filter(([k]) => k !== "enforce")
      .map(([k, v]) => `${k}: ${typeof v === "object" ? JSON.stringify(v) : v}`).join(" · ");
    fill($("cf-seasons"), (c.seasons || []).map(seasonRow), "Mövsüm yoxdur.");
    renderAnnouncements();
    return c;
  }
  $("cf-cup").onchange = async e => {
    const on = e.target.checked;
    if (!sure(on ? "Həftəlik kubok AÇILSIN?" : "Həftəlik kubok SÖNDÜRÜLSÜN? Oyunçular kuboku görməyəcək.")) { e.target.checked = !on; return; }
    if (await call("admin_set_weekly_cup", { p_enabled: on }, $("cf-msg"))) say($("cf-msg"), on ? "Kubok açıldı." : "Kubok söndürüldü.", true);
    else e.target.checked = !on;
  };
  $("cf-fp").onchange = async e => {
    const on = e.target.checked;
    if (!sure(on ? "Fair play cəzaları TƏTBİQ OLUNSUN?" : "Fair play cəzaları SÖNDÜRÜLSÜN? Yalnız qeyd ediləcək.")) { e.target.checked = !on; return; }
    if (await call("admin_set_fair_play_enforce", { p_enforce: on }, $("cf-msg"))) say($("cf-msg"), on ? "Cəzalar açıldı." : "Cəzalar söndürüldü.", true);
    else e.target.checked = !on;
  };

  const SEASON_DATES = ["starts_at", "ends_at", "claim_until"];
  function seasonRow(s) {
    const field = (key, label, type, attrs) => h("div", null, h("label", { text: label }),
      h("input", { type, value: type === "datetime-local" ? toLocalInput(s[key]) : (s[key] ?? ""), "data-k": key, ...attrs }));
    const save = btn("Saxla", () => saveSeason(s, row), "primary");
    save.disabled = true;
    const row = h("li", null,
      h("div", { class: "row-actions" }, grow(s.title || s.season_key, s.season_key),
        s.is_enabled ? badge("Açıq", "on") : badge("Söndürülüb", "bad")),
      h("div", { class: "edit-grid" },
        h("div", { class: "wide" }, h("label", { text: "Başlıq" }), h("input", { type: "text", value: s.title ?? "", maxlength: 120, "data-k": "title" })),
        "subtitle" in s ? h("div", { class: "wide" }, h("label", { text: "Alt başlıq" }),
          h("input", { type: "text", value: s.subtitle ?? "", maxlength: 200, "data-k": "subtitle" })) : null,
        field("starts_at", "Başlayır", "datetime-local"),
        field("ends_at", "Bitir", "datetime-local"),
        field("claim_until", "Mükafat götürmə son", "datetime-local"),
        field("bonus_weekday", "Bonus günü (1–7)", "number", { min: 1, max: 7, step: 1 }),
        field("bonus_multiplier", "Bonus əmsalı (1–5)", "number", { min: 1, max: 5, step: 1 }),
        h("label", { class: "check" }, h("input", { type: "checkbox", checked: !!s.is_enabled, "data-k": "is_enabled" }), "Açıq")),
      h("div", { class: "row-actions" }, h("span", { class: "grow" }), save));
    row.addEventListener("input", () => { const dirty = Object.keys(seasonPatch(s, row)).length > 0; save.disabled = !dirty; row.classList.toggle("dirty", dirty); });
    return row;
  }
  function seasonPatch(s, row) {
    const patch = {};
    row.querySelectorAll("[data-k]").forEach(inp => {
      const k = inp.dataset.k;
      if (inp.type === "checkbox") { if (inp.checked !== !!s[k]) patch[k] = inp.checked; return; }
      if (SEASON_DATES.includes(k)) {
        if (inp.value !== toLocalInput(s[k])) patch[k] = fromLocalInput(inp.value);
        return;
      }
      if (inp.type === "number") {
        if (inp.value.trim() === "") { if (s[k] !== null && s[k] !== undefined) patch[k] = null; return; }
        if (Number(inp.value) !== Number(s[k])) patch[k] = Number(inp.value);
        return;
      }
      if (inp.value.trim() !== String(s[k] ?? "")) patch[k] = inp.value.trim();
    });
    return patch;
  }
  async function saveSeason(s, row) {
    const patch = seasonPatch(s, row);
    if (!Object.keys(patch).length) return;
    const merged = { ...s, ...patch };
    if (merged.starts_at && merged.ends_at && new Date(merged.ends_at) <= new Date(merged.starts_at))
      return say($("cf-msg"), "Bitmə vaxtı başlamadan sonra olmalıdır.");
    if (merged.claim_until && merged.ends_at && new Date(merged.claim_until) < new Date(merged.ends_at))
      return say($("cf-msg"), "Mükafat götürmə vaxtı mövsüm bitəndən sonra olmalıdır.");
    if (patch.is_enabled === false && !sure(`"${s.title || s.season_key}" mövsümü SÖNDÜRÜLSÜN?`)) return;
    const r = await call("admin_update_season", { p_season_key: s.season_key, p_patch: patch }, $("cf-msg"));
    if (!r) return;
    Object.assign(s, patch, r && typeof r === "object" && r.season ? r.season : {});
    say($("cf-msg"), `"${s.title || s.season_key}" yadda saxlandı.`, true);
    row.replaceWith(seasonRow(s));
  }
  loaders.config = loadConfig;

  // In-game announcements ---------------------------------------------------------------------------
  function annReset() {
    $("an-form").reset(); $("an-id").value = "";
    const now = new Date();
    $("an-start").value = toLocalInput(now);
    $("an-end").value = toLocalInput(new Date(now.getTime() + 7 * 86400000));
    $("an-title").textContent = "Yeni oyun elanı"; $("an-cancel").hidden = true;
  }
  function renderAnnouncements() {
    const list = (config?.announcements || []).slice().sort((a, b) => new Date(a.starts_at) - new Date(b.starts_at));
    const now = Date.now();
    fill($("an-list"), list.map(a => {
      const ended = a.ends_at && new Date(a.ends_at).getTime() <= now;
      const live = !ended && new Date(a.starts_at).getTime() <= now;
      return li(
        h("div", { class: "grow" },
          h("b", { text: a.title }),
          a.body ? h("small", { class: "preline", text: a.body }) : null,
          h("small", { text: `${when(a.starts_at)} → ${when(a.ends_at)}` })),
        badge(ANN_STYLE[a.style] || a.style || "", "ann-style"),
        ended ? badge("Bitib", "bad") : live ? badge("Görünür", "on") : badge("Planlaşdırılıb"),
        ended ? null : btn("Dəyiş", () => annEdit(a)),
        ended ? null : btn("Bitir", () => annEnd(a), "danger"),
      );
    }), "Aktiv oyun elanı yoxdur.");
  }
  function annEdit(a) {
    $("an-id").value = a.id; $("an-head").value = a.title || ""; $("an-body").value = a.body || "";
    $("an-style").value = ANN_STYLE[a.style] ? a.style : "info";
    $("an-start").value = toLocalInput(a.starts_at); $("an-end").value = toLocalInput(a.ends_at);
    $("an-title").textContent = "Elanı dəyiş"; $("an-cancel").hidden = false;
    $("an-form").scrollIntoView({ behavior: "smooth", block: "center" });
  }
  async function annEnd(a) {
    if (!sure(`"${a.title}" elanı İNDİ bitirilsin? Oyunda dərhal gizlənəcək.`)) return;
    if (await call("admin_end_announcement", { p_id: a.id }, $("an-msg"))) {
      say($("an-msg"), "Elan bitirildi.", true);
      if ($("an-id").value === a.id) annReset();
      loadConfig();
    }
  }
  $("an-cancel").onclick = annReset;
  $("an-form").onsubmit = async e => {
    e.preventDefault();
    const title = $("an-head").value.trim(), body = $("an-body").value.trim();
    const starts = fromLocalInput($("an-start").value), ends = fromLocalInput($("an-end").value);
    if (title.length < 1 || title.length > 80 || body.length > 500) return say($("an-msg"), ERR.admin_message_invalid);
    if (!starts || !ends || new Date(ends) <= new Date(starts)) return say($("an-msg"), "Bitmə vaxtı başlamadan sonra olmalıdır.");
    if (new Date(ends) - new Date(starts) > 60 * 86400000) return say($("an-msg"), "Elan ən çox 60 gün davam edə bilər.");
    const id = $("an-id").value || null;
    const r = await call("admin_upsert_announcement", { p_id: id, p_title: title, p_body: body, p_style: $("an-style").value,
      p_starts_at: starts, p_ends_at: ends }, $("an-msg"));
    if (!r) return;
    say($("an-msg"), id ? "Elan dəyişdirildi." : "Elan yaradıldı — oyunçular oyunda görəcək.", true);
    annReset(); loadConfig();
  };
  loaders.ann = loadConfig;

  // Tournaments -----------------------------------------------------------------------------------
  const TSTATUS = { draft: "Qaralama", registration_open: "Qeydiyyat açıq", registration_closed: "Qeydiyyat bağlı",
                    in_progress: "Gedir", completed: "Bitib", cancelled: "Ləğv edilib" };
  const TACTIONS = {
    draft: [["open", "Qeydiyyatı aç"]], registration_open: [["close", "Qeydiyyatı bağla"]],
    registration_closed: [["bracket", "Cədvəl yarat"], ["start", "Başlat"]], in_progress: [["complete", "Bitir"]],
  };
  async function loadTournaments() {
    const r = await call("get_tournaments", { list_offset: 0, admin_view: true }, $("tr-msg"));
    if (!r) return;
    fill($("tr-list"), (r.tournaments || []).map(t => {
      const live = t.status !== "completed" && t.status !== "cancelled";
      const act = (a, label, cls) => btn(label, async () => {
        if (!sure(`"${t.name}": ${label}?`)) return;
        if (await call("admin_tournament_action", { tournament_id: t.id, action: a, payload: {} }, $("tr-msg")))
          say($("tr-msg"), "Edildi.", true);
        loadTournaments();
      }, cls);
      return li(
        grow(t.name, [TSTATUS[t.status] || t.status, t.team_mode === "team_2v2" ? "2x2" : "1x1", when(t.start_at),
          `${t.participant_count}/${t.max_participants} oyunçu`, t.entry_coin_cost ? t.entry_coin_cost + " coin" : "",
          t.operations_enabled ? "avtomatik" : ""].filter(Boolean).join(" · ")),
        (TACTIONS[t.status] || []).map(([a, label]) => act(a, label)),
        !t.operations_enabled && (t.status === "draft" || t.status === "registration_open") && !t.participant_count
          ? btn("Avtomatik idarə", async () => {
              if (await call("tournament_operations_admin", { tournament_id: t.id, action: "configure", payload: {} }, $("tr-msg")))
                say($("tr-msg"), "Matçlar artıq avtomatik başlayacaq (hər dəqiqə yoxlanılır).", true);
              loadTournaments();
            }) : null,
        live ? act("cancel", "Ləğv et", "danger") : null,
      );
    }), "Turnir yoxdur.");
  }
  $("tr-form").onsubmit = async e => {
    e.preventDefault();
    const iso = id => new Date($(id).value).toISOString();
    const payload = {
      tournament_key: $("tr-key").value.trim(), name: $("tr-name").value.trim(), format: $("tr-format").value,
      team_mode: $("tr-mode").value, registration_start: iso("tr-reg-start"), registration_end: iso("tr-reg-end"),
      start_at: iso("tr-start"), max_participants: parseInt($("tr-max").value, 10),
      entry_coin_cost: parseInt($("tr-fee").value, 10) || 0, description: $("tr-desc").value.trim(),
    };
    if (await call("admin_tournament_action", { tournament_id: null, action: "create", payload }, $("tr-msg"))) {
      say($("tr-msg"), "Turnir yaradıldı (qaralama).", true);
      $("tr-form").reset(); loadTournaments();
    }
  };
  loaders.tournaments = loadTournaments;

  // Reward rules ----------------------------------------------------------------------------------
  async function loadRules() {
    const r = await call("admin_get_reward_rules", {}, $("rw-msg"));
    if (!r) return;
    const num = (value, max, f, label) => h("td", null, h("input", { type: "number", min: 0, max, value, "data-f": f, "aria-label": label }));
    const chk = (on, f, label) => h("td", null, h("input", { type: "checkbox", checked: !!on, "data-f": f, "aria-label": label }));
    $("rw-coin").replaceChildren(...(r.coin || []).map(c => {
      const tr = h("tr", null, h("td", { text: RULE[c.source] || c.source }),
        num(c.normal_amount, 1000, "normal", "Coin"), num(c.rewarded_total_amount, 5000, "rewarded", "Reklamla coin"),
        chk(c.enabled, "enabled", "Açıq"), chk(c.rewarded_enabled, "rewarded_enabled", "Reklam açıq"));
      const f = n => tr.querySelector(`[data-f="${n}"]`);
      tr.append(h("td", null, btn("Saxla", async () => {
        if (!sure("Coin qaydası dəyişsin? Bütün oyunçulara dərhal təsir edir.")) return;
        if (await call("admin_set_coin_reward_rule", { p_source: c.source, p_normal_amount: parseInt(f("normal").value, 10),
          p_rewarded_total_amount: parseInt(f("rewarded").value, 10), p_enabled: f("enabled").checked,
          p_rewarded_enabled: f("rewarded_enabled").checked }, $("rw-msg"))) { say($("rw-msg"), "Yadda saxlandı.", true); loadRules(); }
      })));
      return tr;
    }));
    $("rw-xp").replaceChildren(...(r.xp || []).map(x => {
      const tr = h("tr", null, h("td", { text: RULE[x.source] || x.source }), num(x.xp_amount, 1000, "xp", "XP"), chk(x.enabled, "enabled", "Açıq"));
      const f = n => tr.querySelector(`[data-f="${n}"]`);
      tr.append(h("td", null, btn("Saxla", async () => {
        if (!sure("XP qaydası dəyişsin?")) return;
        if (await call("admin_set_xp_reward_rule", { p_source: x.source, p_xp_amount: parseInt(f("xp").value, 10),
          p_enabled: f("enabled").checked }, $("rw-msg"))) { say($("rw-msg"), "Yadda saxlandı.", true); loadRules(); }
      })));
      return tr;
    }));
  }
  loaders.rewards = loadRules;

  // Audit log -------------------------------------------------------------------------------------
  const LOGACT = { ban: "Blok", unban: "Blokdan çıxarma", coin_rule: "Coin qaydası", xp_rule: "XP qaydası",
    coins: "Coin", xp: "XP", grant_item: "Əşya verildi", revoke_item: "Əşya götürüldü", unlock_cosmetics: "Bütün əşyalar açıldı",
    rename: "Ad dəyişdi", role: "Rol", message: "Şəxsi mesaj", announcement: "Oyun elanı", cosmetic: "Mağaza əşyası", price: "Qiymət",
    config: "Ayar", season: "Mövsüm", report: "Şikayət həlli", fair_play: "Fair play", club: "Klub", tournament: "Turnir" };
  async function loadLog() {
    const rows = await call("admin_get_audit_log", { p_limit: 200 }, $("log-msg"));
    if (!rows) return;
    say($("log-msg"), "");
    fill($("log-list"), rows.map(l => {
      const payload = l.payload && typeof l.payload === "object" ? (l.payload.after || l.payload) : l.payload;
      const targetIsUser = typeof l.target === "string" && /^[0-9a-f-]{36}$/i.test(l.target);
      return li(h("div", { class: "grow" },
        h("b", null, (LOGACT[l.action] || l.action || "") + " · ",
          targetIsUser ? openLink(l.target_name || l.target, l.target) : (RULE[l.target] || l.target_name || l.target || "")),
        h("small", { text: [when(l.created_at), l.actor].filter(Boolean).join(" · ") }),
        payload !== undefined && payload !== null ? h("small", { class: "muted", text: typeof payload === "string" ? payload : JSON.stringify(payload) }) : null));
    }), "Hələ heç nə dəyişməyib.");
  }
  loaders.log = loadLog;
  $("log-refresh").onclick = loadLog;

  // Site: news ------------------------------------------------------------------------------------
  const tableFail = (el, error) => say(el, error?.code === "23505" ? "Bu link adı artıq var."
    : error?.code === "23514" ? "Yanlış dəyər (linklər https:// ilə başlamalıdır)." : errText(error?.message || "xəta"));
  function newsReset() {
    $("news-form").reset(); $("news-id").value = ""; $("news-date").value = today();
    $("news-title").textContent = "Yeni xəbər"; $("news-cancel").hidden = true; $("news-slug").dataset.touched = "";
  }
  $("news-head").oninput = () => { if (!$("news-id").value && !$("news-slug").dataset.touched) $("news-slug").value = slugify($("news-head").value); };
  $("news-slug").oninput = () => { $("news-slug").dataset.touched = "1"; };
  $("news-cancel").onclick = newsReset;
  async function loadNews() {
    const { data, error } = await client.from("site_news").select("*")
      .order("published_on", { ascending: false }).order("created_at", { ascending: false });
    if (error) return tableFail($("news-msg"), error);
    fill($("news-list"), data.map(n => li(
      grow(n.title, [n.published_on, n.tag].filter(Boolean).join(" · ")),
      badge(n.published ? "Görünür" : "Gizli", n.published ? "on" : ""),
      btn("Dəyiş", () => {
        $("news-id").value = n.id; $("news-head").value = n.title; $("news-date").value = n.published_on;
        $("news-tag").value = n.tag; $("news-slug").value = n.slug; $("news-body").value = n.body; $("news-pub").checked = n.published;
        $("news-title").textContent = "Xəbəri dəyiş"; $("news-cancel").hidden = false;
        $("news-form").scrollIntoView({ behavior: "smooth", block: "center" });
      }),
      btn("Sil", async () => {
        if (!sure(`"${n.title}" silinsin?`)) return;
        const { error: e2 } = await client.from("site_news").delete().eq("id", n.id);
        if (e2) return tableFail($("news-msg"), e2);
        if ($("news-id").value === n.id) newsReset();
        say($("news-msg"), "Silindi.", true);
        loadNews();
      }, "danger"),
    )), "Xəbər yoxdur.");
  }
  $("news-form").onsubmit = async e => {
    e.preventDefault();
    const row = { title: $("news-head").value.trim(), published_on: $("news-date").value, tag: $("news-tag").value.trim(),
                  slug: $("news-slug").value.trim(), body: $("news-body").value.trim(), published: $("news-pub").checked };
    const id = $("news-id").value;
    const { error } = id ? await client.from("site_news").update(row).eq("id", id) : await client.from("site_news").insert(row);
    if (error) return tableFail($("news-msg"), error);
    say($("news-msg"), id ? "Dəyişdirildi." : "Əlavə olundu.", true);
    newsReset(); loadNews();
  };
  loaders.news = loadNews;

  // Site: FAQ -------------------------------------------------------------------------------------
  function faqReset() {
    $("faq-form").reset(); $("faq-id").value = ""; $("faq-title").textContent = "Yeni sual"; $("faq-cancel").hidden = true;
  }
  $("faq-cancel").onclick = faqReset;
  async function loadFaq() {
    const { data, error } = await client.from("site_faq").select("*").order("sort_order").order("created_at");
    if (error) return tableFail($("faq-msg"), error);
    fill($("faq-list"), data.map(f => li(
      grow(f.question, "Sıra " + f.sort_order),
      badge(f.published ? "Görünür" : "Gizli", f.published ? "on" : ""),
      btn("Dəyiş", () => {
        $("faq-id").value = f.id; $("faq-q").value = f.question; $("faq-a").value = f.answer;
        $("faq-order").value = f.sort_order; $("faq-pub").checked = f.published;
        $("faq-title").textContent = "Sualı dəyiş"; $("faq-cancel").hidden = false;
        $("faq-form").scrollIntoView({ behavior: "smooth", block: "center" });
      }),
      btn("Sil", async () => {
        if (!sure(`"${f.question}" silinsin?`)) return;
        const { error: e2 } = await client.from("site_faq").delete().eq("id", f.id);
        if (e2) return tableFail($("faq-msg"), e2);
        if ($("faq-id").value === f.id) faqReset();
        say($("faq-msg"), "Silindi.", true);
        loadFaq();
      }, "danger"),
    )), "Sual yoxdur.");
  }
  $("faq-form").onsubmit = async e => {
    e.preventDefault();
    const row = { question: $("faq-q").value.trim(), answer: $("faq-a").value.trim(),
                  sort_order: parseInt($("faq-order").value, 10) || 0, published: $("faq-pub").checked };
    const id = $("faq-id").value;
    const { error } = id ? await client.from("site_faq").update(row).eq("id", id) : await client.from("site_faq").insert(row);
    if (error) return tableFail($("faq-msg"), error);
    say($("faq-msg"), id ? "Dəyişdirildi." : "Əlavə olundu.", true);
    faqReset(); loadFaq();
  };
  loaders.faq = loadFaq;

  // Site: settings --------------------------------------------------------------------------------
  const SETTINGS = ["bannerText", "bannerUrl", "telegramUrl", "telegramChatUrl", "playStoreUrl",
                    "instagramUrl", "tiktokUrl", "youtubeUrl", "contactEmail"];
  async function loadSettings() {
    const { data, error } = await client.from("site_settings").select("key,value");
    if (error) return tableFail($("set-msg"), error);
    const map = Object.fromEntries(data.map(r => [r.key, r.value]));
    SETTINGS.forEach(k => { $("set-" + k).value = map[k] ?? ""; });
  }
  $("set-form").onsubmit = async e => {
    e.preventDefault();
    const rows = SETTINGS.map(k => ({ key: k, value: $("set-" + k).value.trim() }));
    const bad = rows.find(r => r.key.endsWith("Url") && r.value && !r.value.startsWith("https://"));
    if (bad) return say($("set-msg"), "Linklər https:// ilə başlamalıdır.");
    const { error } = await client.from("site_settings").upsert(rows);
    if (error) return tableFail($("set-msg"), error);
    say($("set-msg"), "Yadda saxlandı. Sayt yenilənəndə görünəcək.", true);
  };
  loaders.settings = loadSettings;

  // Site: feedback --------------------------------------------------------------------------------
  const KIND = { bug: "Səhv", idea: "Təklif", other: "Digər" };
  async function loadFeedback() {
    let q = client.from("site_feedback").select("*").order("created_at", { ascending: false }).limit(200);
    if (!$("fb-all").checked) q = q.eq("resolved", false);
    const { data, error } = await q;
    if (error) return fill($("fb-list"), [h("li", { class: "msg", text: errText(error.message) })]);
    const open = data.filter(f => !f.resolved).length;
    $("fb-count").textContent = open ? `(${open})` : "";
    fill($("fb-list"), data.map(f => li(
      h("div", { class: "grow" }, h("b", { class: "preline", text: f.message }),
        h("small", { text: [KIND[f.kind] || f.kind, when(f.created_at), f.contact].filter(Boolean).join(" · ") })),
      btn(f.resolved ? "Yenidən aç" : "Həll olundu", async () => {
        await client.from("site_feedback").update({ resolved: !f.resolved }).eq("id", f.id);
        loadFeedback();
      }),
      btn("Sil", async () => {
        if (!sure("Rəy silinsin?")) return;
        await client.from("site_feedback").delete().eq("id", f.id);
        loadFeedback();
      }, "danger"),
    )), "Yeni rəy yoxdur.");
  }
  $("fb-all").onchange = loadFeedback;
  loaders.feedback = loadFeedback;

  // Gate ------------------------------------------------------------------------------------------
  (async () => {
    const s = await site.session();
    if (!s) return location.replace("/login/");
    myId = s.user?.id || null;
    const { data: role, error } = await client.rpc("get_my_role");
    if (error || (role !== "admin" && role !== "sales")) {
      $("gate").textContent = error ? "Rol yoxlanmadı. Səhifəni yenilə." : "Bu səhifə yalnız adminlər üçündür.";
      return;
    }
    $("gate").hidden = true;
    $("panel").hidden = false;
    if (role === "sales") {
      // Sales specialist: only the shop prices tab.
      salesMode = true;
      document.querySelectorAll("[data-tab], .tab-group").forEach(x => { x.hidden = x.dataset?.tab !== "shop"; });
      $("sh-unlock-me").hidden = true;
      $("sh-hint").textContent = "Satış mütəxəssisi: yalnız qiyməti dəyişə bilərsən. Yeni qiyməti yaz və \"Saxla\" bas. Qiymət 0–10 000 000 coin.";
      showTab("shop");
      return;
    }
    newsReset();
    annReset();
    loadBans();
    loadFeedback();   // fills the unread badge on the "Rəylər" tab
    const m = location.hash.match(/^#player=([0-9a-f-]{36})$/i);
    if (m) openPlayer(m[1]); else showTab("dash");
  })();
})();
