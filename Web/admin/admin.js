  // Every write here is checked by Supabase row-level security against the account's backend
  // 'admin' role; hiding the page from non-admins is only presentation.
  const { client, $, esc, say } = site;
  const SETTINGS = ["bannerText", "bannerUrl", "telegramUrl", "telegramChatUrl", "playStoreUrl",
                    "instagramUrl", "tiktokUrl", "youtubeUrl", "contactEmail"];
  const KIND = { bug: "Səhv", idea: "Təklif", other: "Digər" };
  const fail = (el, error) => say(el, error?.code === "23505" ? "Bu link adı artıq var."
    : error?.code === "23514" ? "Yanlış dəyər (linklər https:// ilə başlamalıdır)." : "Alınmadı: " + (error?.message || "xəta"));
  const today = () => new Date().toISOString().slice(0, 10);
  const slugify = t => t.toLowerCase()
    .replace(/[əä]/g, "e").replace(/ı/g, "i").replace(/ö/g, "o").replace(/ü/g, "u")
    .replace(/ş/g, "s").replace(/ç/g, "c").replace(/ğ/g, "g")
    .replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "").slice(0, 64);

  // Tabs ------------------------------------------------------------------------------------------
  document.querySelectorAll("[data-tab]").forEach(b => b.onclick = () => {
    document.querySelectorAll("[data-tab]").forEach(x => x.setAttribute("aria-selected", x === b));
    document.querySelectorAll("[data-pane]").forEach(p => p.hidden = p.dataset.pane !== b.dataset.tab);
  });

  // News ------------------------------------------------------------------------------------------
  let news = [];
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
    if (error) return fail($("news-msg"), error);
    news = data;
    $("news-list").innerHTML = data.map(n => `<li>
      <div class="grow"><b>${esc(n.title)}</b><small>${esc(n.published_on)}${n.tag ? " · " + esc(n.tag) : ""}</small></div>
      <span class="badge${n.published ? " on" : ""}">${n.published ? "Görünür" : "Gizli"}</span>
      <button class="btn" data-edit="${n.id}">Dəyiş</button>
      <button class="btn danger" data-del="${n.id}">Sil</button></li>`).join("") || '<li class="muted">Xəbər yoxdur.</li>';
  }
  $("news-list").onclick = async e => {
    const id = e.target.dataset.edit || e.target.dataset.del;
    const n = news.find(x => x.id === id);
    if (!n) return;
    if (e.target.dataset.del) {
      if (!confirm(`"${n.title}" silinsin?`)) return;
      const { error } = await client.from("site_news").delete().eq("id", id);
      if (error) return fail($("news-msg"), error);
      if ($("news-id").value === id) newsReset();
      say($("news-msg"), "Silindi.", true);
      return loadNews();
    }
    $("news-id").value = n.id; $("news-head").value = n.title; $("news-date").value = n.published_on;
    $("news-tag").value = n.tag; $("news-slug").value = n.slug; $("news-body").value = n.body; $("news-pub").checked = n.published;
    $("news-title").textContent = "Xəbəri dəyiş"; $("news-cancel").hidden = false;
    $("news-form").scrollIntoView({ behavior: "smooth", block: "center" });
  };
  $("news-form").onsubmit = async e => {
    e.preventDefault();
    const row = { title: $("news-head").value.trim(), published_on: $("news-date").value, tag: $("news-tag").value.trim(),
                  slug: $("news-slug").value.trim(), body: $("news-body").value.trim(), published: $("news-pub").checked };
    const id = $("news-id").value;
    const { error } = id ? await client.from("site_news").update(row).eq("id", id)
                         : await client.from("site_news").insert(row);
    if (error) return fail($("news-msg"), error);
    say($("news-msg"), id ? "Dəyişdirildi." : "Əlavə olundu.", true);
    newsReset(); loadNews();
  };

  // FAQ -------------------------------------------------------------------------------------------
  let faq = [];
  function faqReset() {
    $("faq-form").reset(); $("faq-id").value = ""; $("faq-title").textContent = "Yeni sual"; $("faq-cancel").hidden = true;
  }
  $("faq-cancel").onclick = faqReset;
  async function loadFaq() {
    const { data, error } = await client.from("site_faq").select("*").order("sort_order").order("created_at");
    if (error) return fail($("faq-msg"), error);
    faq = data;
    $("faq-list").innerHTML = data.map(f => `<li>
      <div class="grow"><b>${esc(f.question)}</b><small>Sıra ${f.sort_order}</small></div>
      <span class="badge${f.published ? " on" : ""}">${f.published ? "Görünür" : "Gizli"}</span>
      <button class="btn" data-edit="${f.id}">Dəyiş</button>
      <button class="btn danger" data-del="${f.id}">Sil</button></li>`).join("") || '<li class="muted">Sual yoxdur.</li>';
  }
  $("faq-list").onclick = async e => {
    const id = e.target.dataset.edit || e.target.dataset.del;
    const f = faq.find(x => x.id === id);
    if (!f) return;
    if (e.target.dataset.del) {
      if (!confirm(`"${f.question}" silinsin?`)) return;
      const { error } = await client.from("site_faq").delete().eq("id", id);
      if (error) return fail($("faq-msg"), error);
      if ($("faq-id").value === id) faqReset();
      say($("faq-msg"), "Silindi.", true);
      return loadFaq();
    }
    $("faq-id").value = f.id; $("faq-q").value = f.question; $("faq-a").value = f.answer;
    $("faq-order").value = f.sort_order; $("faq-pub").checked = f.published;
    $("faq-title").textContent = "Sualı dəyiş"; $("faq-cancel").hidden = false;
    $("faq-form").scrollIntoView({ behavior: "smooth", block: "center" });
  };
  $("faq-form").onsubmit = async e => {
    e.preventDefault();
    const row = { question: $("faq-q").value.trim(), answer: $("faq-a").value.trim(),
                  sort_order: parseInt($("faq-order").value, 10) || 0, published: $("faq-pub").checked };
    const id = $("faq-id").value;
    const { error } = id ? await client.from("site_faq").update(row).eq("id", id)
                         : await client.from("site_faq").insert(row);
    if (error) return fail($("faq-msg"), error);
    say($("faq-msg"), id ? "Dəyişdirildi." : "Əlavə olundu.", true);
    faqReset(); loadFaq();
  };

  // Settings --------------------------------------------------------------------------------------
  async function loadSettings() {
    const { data, error } = await client.from("site_settings").select("key,value");
    if (error) return fail($("set-msg"), error);
    const map = Object.fromEntries(data.map(r => [r.key, r.value]));
    SETTINGS.forEach(k => { $("set-" + k).value = map[k] ?? ""; });
  }
  $("set-form").onsubmit = async e => {
    e.preventDefault();
    const rows = SETTINGS.map(k => ({ key: k, value: $("set-" + k).value.trim() }));
    const bad = rows.find(r => r.key.endsWith("Url") && r.value && !r.value.startsWith("https://"));
    if (bad) return say($("set-msg"), "Linklər https:// ilə başlamalıdır.");
    const { error } = await client.from("site_settings").upsert(rows);
    if (error) return fail($("set-msg"), error);
    say($("set-msg"), "Yadda saxlandı. Sayt yenilənəndə görünəcək.", true);
  };

  // Feedback --------------------------------------------------------------------------------------
  async function loadFeedback() {
    let q = client.from("site_feedback").select("*").order("created_at", { ascending: false }).limit(200);
    if (!$("fb-all").checked) q = q.eq("resolved", false);
    const { data, error } = await q;
    if (error) { $("fb-list").innerHTML = `<li class="msg">${esc(error.message)}</li>`; return; }
    const open = data.filter(f => !f.resolved).length;
    $("fb-count").textContent = open ? `(${open})` : "";
    $("fb-list").innerHTML = data.map(f => `<li>
      <div class="grow"><b style="white-space:pre-line">${esc(f.message)}</b>
        <small>${KIND[f.kind] || esc(f.kind)} · ${new Date(f.created_at).toLocaleString("az-AZ")}${f.contact ? " · " + esc(f.contact) : ""}</small></div>
      <button class="btn" data-done="${f.id}" data-val="${!f.resolved}">${f.resolved ? "Yenidən aç" : "Həll olundu"}</button>
      <button class="btn danger" data-del="${f.id}">Sil</button></li>`).join("") || '<li class="muted">Yeni rəy yoxdur.</li>';
  }
  $("fb-all").onchange = loadFeedback;
  $("fb-list").onclick = async e => {
    const t = e.target;
    if (t.dataset.done) await client.from("site_feedback").update({ resolved: t.dataset.val === "true" }).eq("id", t.dataset.done);
    else if (t.dataset.del && confirm("Rəy silinsin?")) await client.from("site_feedback").delete().eq("id", t.dataset.del);
    else return;
    loadFeedback();
  };

  // Admin RPCs (supabase/migrations/20261122130100_admin_moderation_rewards.sql) re-check the
  // caller's admin role on the server and answer {error: ...} or raise for bad input.
  const ERR = {
    admin_required: "Admin hüququ yoxdur.", admin_self_ban: "Özünü bloklaya bilməzsən.",
    admin_target_is_admin: "Admini bloklamaq olmaz.", admin_ban_reason_required: "Səbəb yaz (3–200 simvol).",
    admin_ban_days_invalid: "Gün sayı 1–3650 olmalıdır.", admin_player_not_found: "Oyunçu tapılmadı.",
    admin_rule_invalid: "Yanlış dəyər: coin 0–1000, reklamla 0–5000, XP 0–1000; açıq qayda 0 coin ola bilməz.",
    admin_rule_unknown: "Belə qayda yoxdur.",
  };
  async function call(name, args, msgEl) {
    const { data, error } = await client.rpc(name, args);
    const code = error?.message || data?.error;
    if (code) { if (msgEl) say(msgEl, ERR[code] || "Alınmadı: " + code); return null; }
    return data ?? {};
  }
  const when = t => t ? new Date(t).toLocaleString("az-AZ") : "";
  const banUntil = t => new Date(t).getFullYear() > new Date().getFullYear() + 50 ? "həmişəlik" : when(t) + "-dək";

  // Players ---------------------------------------------------------------------------------------
  // Ban length from the prompt: "" -> null (permanent), "1".."3650" -> that number, anything else
  // -> undefined (refused). A bad answer must never reach the server as NaN -> null -> permanent.
  function parseBanDays(text) {
    const t = String(text ?? "").trim();
    if (t === "") return null;
    if (!/^\d+$/.test(t)) return undefined;
    const n = Number(t);
    return Number.isInteger(n) && n >= 1 && n <= 3650 ? n : undefined;
  }
  let found = [];
  async function loadBans() {
    const bans = await call("admin_list_bans", {}, $("pl-msg"));
    if (!bans) return;
    $("ban-list").innerHTML = bans.map(b => `<li>
      <div class="grow"><b>${esc(b.display_name)} (@${esc(b.username)})</b>
        <small>${esc(b.reason)} · ${esc(banUntil(b.banned_until))}${b.banned_by ? " · " + esc(b.banned_by) : ""}</small></div>
      <button class="btn" data-unban="${b.user_id}">Blokdan çıxar</button></li>`).join("") || '<li class="muted">Bloklanmış oyunçu yoxdur.</li>';
  }
  $("pl-form").onsubmit = async e => {
    e.preventDefault();
    const rows = await call("admin_find_players", { p_query: $("pl-q").value }, $("pl-msg"));
    if (!rows) return;
    found = rows;
    say($("pl-msg"), rows.length ? "" : "Heç kim tapılmadı (ən azı 2 simvol).");
    $("pl-list").innerHTML = rows.map(p => `<li>
      <div class="grow"><b>${esc(p.display_name)} (@${esc(p.username)})</b>
        <small>Səviyyə ${p.level} · ${p.coins} coin · ${p.online_matches} online matç · ${esc(when(p.created_at))}${p.banned_until ? " · bloklu: " + esc(p.ban_reason) : ""}</small></div>
      ${p.is_admin ? '<span class="badge on">Admin</span>'
        : p.banned_until ? `<button class="btn" data-unban="${p.id}">Blokdan çıxar</button>`
        : `<button class="btn danger" data-ban="${p.id}">Blokla</button>`}</li>`).join("");
  };
  async function onPlayerAction(e) {
    const t = e.target;
    if (t.dataset.ban) {
      const p = found.find(x => x.id === t.dataset.ban);
      const reason = prompt(`@${p?.username} niyə bloklanır?`);
      if (reason === null) return;
      const days = prompt("Neçə gün (1–3650)? Boş qoysan — həmişəlik.", "7");
      if (days === null) return;
      const dayCount = parseBanDays(days);
      if (dayCount === undefined)
        return say($("pl-msg"), "Gün sayı 1–3650 arası tam ədəd olmalıdır. Blok tətbiq olunmadı.");
      const r = await call("admin_set_player_ban", { p_user: t.dataset.ban, p_banned: true, p_reason: reason,
        p_days: dayCount }, $("pl-msg"));
      if (r) say($("pl-msg"), "Bloklandı: " + banUntil(r.banned_until), true);
    } else if (t.dataset.unban) {
      if (!confirm("Blok götürülsün?")) return;
      const r = await call("admin_set_player_ban", { p_user: t.dataset.unban, p_banned: false, p_reason: "" }, $("pl-msg"));
      if (r) say($("pl-msg"), "Blok götürüldü.", true);
    } else return;
    loadBans();
    if ($("pl-q").value.trim()) $("pl-form").requestSubmit();
  }
  $("pl-list").onclick = onPlayerAction;
  $("ban-list").onclick = onPlayerAction;

  // Tournaments -----------------------------------------------------------------------------------
  const TSTATUS = { draft: "Qaralama", registration_open: "Qeydiyyat açıq", registration_closed: "Qeydiyyat bağlı",
                    in_progress: "Gedir", completed: "Bitib", cancelled: "Ləğv edilib" };
  const TACTIONS = {
    draft: [["open", "Qeydiyyatı aç"]], registration_open: [["close", "Qeydiyyatı bağla"]],
    registration_closed: [["bracket", "Cədvəl yarat"], ["start", "Başlat"]], in_progress: [["complete", "Bitir"]],
  };
  let tours = [];
  async function loadTournaments() {
    const r = await call("get_tournaments", { list_offset: 0, admin_view: true }, $("tr-msg"));
    if (!r) return;
    tours = r.tournaments || [];
    $("tr-list").innerHTML = tours.map(t => {
      const live = t.status !== "completed" && t.status !== "cancelled";
      const buttons = (TACTIONS[t.status] || []).map(([a, label]) => `<button class="btn" data-act="${a}" data-id="${t.id}">${label}</button>`).join("")
        + (!t.operations_enabled && (t.status === "draft" || t.status === "registration_open") && !t.participant_count
            ? `<button class="btn" data-ops="${t.id}">Avtomatik idarə</button>` : "")
        + (live ? `<button class="btn danger" data-act="cancel" data-id="${t.id}">Ləğv et</button>` : "");
      return `<li><div class="grow"><b>${esc(t.name)}</b>
        <small>${TSTATUS[t.status] || esc(t.status)} · ${t.team_mode === "team_2v2" ? "2x2" : "1x1"} · ${esc(when(t.start_at))} · ${t.participant_count}/${t.max_participants} oyunçu${t.entry_coin_cost ? " · " + t.entry_coin_cost + " coin" : ""}${t.operations_enabled ? " · avtomatik" : ""}</small></div>
        ${buttons}</li>`;
    }).join("") || '<li class="muted">Turnir yoxdur.</li>';
  }
  $("tr-list").onclick = async e => {
    const t = e.target;
    if (t.dataset.act) {
      const tour = tours.find(x => x.id === t.dataset.id);
      if (!confirm(`"${tour?.name}": ${t.textContent}?`)) return;
      if (await call("admin_tournament_action", { tournament_id: t.dataset.id, action: t.dataset.act, payload: {} }, $("tr-msg")))
        say($("tr-msg"), "Edildi.", true);
    } else if (t.dataset.ops) {
      if (await call("tournament_operations_admin", { tournament_id: t.dataset.ops, action: "configure", payload: {} }, $("tr-msg")))
        say($("tr-msg"), "Matçlar artıq avtomatik başlayacaq (hər dəqiqə yoxlanılır).", true);
    } else return;
    loadTournaments();
  };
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

  // Reward rules ----------------------------------------------------------------------------------
  const RULE = { vs_computer_complete: "Kompüterə qarşı matç", online_match_complete: "Online matç",
                 online_match_win: "Online qələbə", tournament_match_complete: "Turnir matçı",
                 tournament_win: "Turnir qələbəsi", admin_grant: "Admin hədiyyəsi" };
  async function loadRules() {
    const r = await call("admin_get_reward_rules", {}, $("rw-msg"));
    if (!r) return;
    $("rw-coin").innerHTML = r.coin.map(c => `<tr data-coin="${esc(c.source)}">
      <td>${RULE[c.source] || esc(c.source)}</td>
      <td><input type="number" min="0" max="1000" value="${c.normal_amount}" data-f="normal" aria-label="Coin"></td>
      <td><input type="number" min="0" max="5000" value="${c.rewarded_total_amount}" data-f="rewarded" aria-label="Reklamla coin"></td>
      <td><input type="checkbox" ${c.enabled ? "checked" : ""} data-f="enabled" aria-label="Açıq"></td>
      <td><input type="checkbox" ${c.rewarded_enabled ? "checked" : ""} data-f="rewarded_enabled" aria-label="Reklam açıq"></td>
      <td><button class="btn" data-save-coin>Saxla</button></td></tr>`).join("");
    $("rw-xp").innerHTML = r.xp.map(x => `<tr data-xp="${esc(x.source)}">
      <td>${RULE[x.source] || esc(x.source)}</td>
      <td><input type="number" min="0" max="1000" value="${x.xp_amount}" data-f="xp" aria-label="XP"></td>
      <td><input type="checkbox" ${x.enabled ? "checked" : ""} data-f="enabled" aria-label="Açıq"></td>
      <td><button class="btn" data-save-xp>Saxla</button></td></tr>`).join("");
  }
  $("rw-pane").onclick = async e => {
    const row = e.target.closest("tr");
    if (!row) return;
    const f = name => row.querySelector(`[data-f="${name}"]`);
    let r = null;
    if ("saveCoin" in e.target.dataset) {
      if (!confirm("Coin qaydası dəyişsin? Bütün oyunçulara dərhal təsir edir.")) return;
      r = await call("admin_set_coin_reward_rule", { p_source: row.dataset.coin, p_normal_amount: parseInt(f("normal").value, 10),
        p_rewarded_total_amount: parseInt(f("rewarded").value, 10), p_enabled: f("enabled").checked,
        p_rewarded_enabled: f("rewarded_enabled").checked }, $("rw-msg"));
    } else if ("saveXp" in e.target.dataset) {
      if (!confirm("XP qaydası dəyişsin?")) return;
      r = await call("admin_set_xp_reward_rule", { p_source: row.dataset.xp, p_xp_amount: parseInt(f("xp").value, 10),
        p_enabled: f("enabled").checked }, $("rw-msg"));
    } else return;
    if (r) { say($("rw-msg"), "Yadda saxlandı.", true); loadRules(); loadLog(); }
  };

  // Audit log -------------------------------------------------------------------------------------
  const LOGACT = { ban: "Blok", unban: "Blokdan çıxarma", coin_rule: "Coin qaydası", xp_rule: "XP qaydası" };
  async function loadLog() {
    const rows = await call("admin_get_audit_log", { p_limit: 100 }, $("log-msg"));
    if (!rows) return;
    $("log-list").innerHTML = rows.map(l => `<li><div class="grow"><b>${LOGACT[l.action] || esc(l.action)} · ${esc(RULE[l.target] || l.target)}</b>
      <small>${esc(when(l.created_at))}${l.actor ? " · " + esc(l.actor) : ""} · ${esc(JSON.stringify(l.payload.after || l.payload))}</small></div></li>`).join("")
      || '<li class="muted">Hələ heç nə dəyişməyib.</li>';
  }
  document.querySelector('[data-tab="log"]').addEventListener("click", loadLog);

  // Gate ------------------------------------------------------------------------------------------
  (async () => {
    const s = await site.session();
    if (!s) return location.replace("/login/");
    const { data: role, error } = await client.rpc("get_my_role");
    if (error || role !== "admin") {
      $("gate").textContent = error ? "Rol yoxlanmadı. Səhifəni yenilə." : "Bu səhifə yalnız adminlər üçündür.";
      return;
    }
    $("gate").hidden = true;
    $("panel").hidden = false;
    newsReset();
    loadNews(); loadFaq(); loadSettings(); loadFeedback();
    loadBans(); loadTournaments(); loadRules(); loadLog();
  })();
