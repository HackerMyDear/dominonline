// Shared header, footer, Supabase client and helpers for every page.
(function () {
  const cfg = window.DOMINO_CONFIG;
  const client = window.supabase.createClient(cfg.supabaseUrl, cfg.publishableKey, {
    auth: { persistSession: true, autoRefreshToken: true, detectSessionInUrl: true, flowType: "pkce" }
  });

  const $ = id => document.getElementById(id);
  const esc = s => String(s ?? "").replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  const say = (el, text, ok) => { el.textContent = text || ""; el.className = ok ? "msg ok" : "msg"; };

  const NAV = [
    ["/", "Ana səhifə"],
    ["/news/", "Xəbərlər"],
    ["/leaderboard/", "Reytinq"],
    ["/faq/", "Sual-cavab"]
  ];
  const here = location.pathname.replace(/index\.html$/, "");

  function header() {
    const links = NAV.map(([href, label]) =>
      `<a href="${href}"${here === href ? ' aria-current="page"' : ""}>${label}</a>`).join("");
    const tg = `<a data-link="telegramUrl" target="_blank" rel="noopener">Telegram</a>`;
    const el = document.createElement("header");
    el.className = "site-header";
    el.innerHTML = `<div class="wrap">
      <a class="brand" href="/">
        <img class="brand-icon" src="/assets/img/brand-mark.webp" alt="" width="38" height="38">
        <span class="brand-text"><b>Dominonline</b><small>Azərbaycan dominosu</small></span>
      </a>
      <button class="menu-btn" type="button" aria-label="Menyu" aria-expanded="false">
        <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" aria-hidden="true">
          <path d="M4 7h16M4 12h16M4 17h16"/>
        </svg>
      </button>
      <nav class="nav" aria-label="Əsas menyu">${links}${tg}<a class="cta" id="nav-account" href="/login/">Daxil ol</a></nav>
    </div>`;
    document.body.prepend(el);
    const btn = el.querySelector(".menu-btn"), nav = el.querySelector(".nav");
    const closeNav = () => {
      nav.classList.remove("open");
      btn.setAttribute("aria-expanded", "false");
    };
    btn.onclick = () => btn.setAttribute("aria-expanded", String(nav.classList.toggle("open")));
    nav.addEventListener("click", e => { if (e.target.closest("a")) closeNav(); });
    document.addEventListener("keydown", e => { if (e.key === "Escape") closeNav(); });
    const onScroll = () => el.classList.toggle("scrolled", window.scrollY > 12);
    window.addEventListener("scroll", onScroll, { passive: true });
    onScroll();
  }

  function footer() {
    const social = [["telegramUrl", "Telegram"], ["instagramUrl", "Instagram"], ["tiktokUrl", "TikTok"], ["youtubeUrl", "YouTube"]]
      .map(([k, n]) => `<a data-link="${k}" target="_blank" rel="noopener">${n}</a>`).join("");
    const mail = `<a data-link="contactEmail">Dəstək</a>`;
    const el = document.createElement("footer");
    el.className = "site-footer";
    el.innerHTML = `<div class="wrap">
      <div class="footer-grid">
        <div class="footer-brand">
          <img src="/assets/img/brand-mark.webp" alt="" width="34" height="34" loading="lazy">
          <div>
            <strong>Dominonline</strong>
            <span>Çayxana atmosferində 3D onlayn domino</span>
          </div>
        </div>
        <nav aria-label="Alt menyu">${social}${mail}<a href="/news/">Xəbərlər</a><a href="/leaderboard/">Reytinq</a><a href="/faq/">Sual-cavab</a><a href="/privacy/">Məxfilik</a><a href="/terms/">Qaydalar</a><a href="/account-deletion/">Hesabı sil</a></nav>
      </div>
      <div class="footer-copy">
        <span>© ${new Date().getFullYear()} Dominonline. Bütün hüquqlar qorunur.</span>
        <span>Android Beta · Sayt və oyun üçün vahid hesab</span>
      </div>
    </div>`;
    document.body.append(el);
  }

  // Elements with data-link="telegramUrl" etc. get their href from config, or hide when empty.
  function fillLinks() {
    document.querySelectorAll("[data-link]").forEach(a => {
      const v = cfg[a.dataset.link];
      if (v) a.href = a.dataset.link === "contactEmail" ? "mailto:" + v : v;
      a.hidden = !v;
    });
    document.querySelectorAll("[data-text]").forEach(e => { if (cfg[e.dataset.text]) e.textContent = cfg[e.dataset.text]; });
  }

  async function session() {
    const { data } = await client.auth.getSession();
    return data.session;
  }

  function refreshNav(s) {
    const a = $("nav-account");
    if (!a) return;
    a.textContent = s ? "Profil" : "Daxil ol";
    a.href = s ? "/profile/" : "/login/";
    if (here === a.getAttribute("href")) a.setAttribute("aria-current", "page");
  }

  // Announcement banner from the admin panel, shown under the header on every page.
  function banner() {
    document.querySelector(".site-banner")?.remove();
    if (!cfg.bannerText) return;
    const el = document.createElement("div");
    el.className = "site-banner";
    const text = esc(cfg.bannerText);
    el.innerHTML = `<div class="wrap">${cfg.bannerUrl ? `<a href="${esc(cfg.bannerUrl)}">${text}</a>` : text}</div>`;
    document.querySelector(".site-header").after(el);
  }

  // Links and the banner are edited in /admin/ (table site_settings). config.js values are the
  // fallback until the table answers, or if it does not exist yet.
  const ready = client.from("site_settings").select("key,value").then(({ data, error }) => {
    if (!error && data) data.forEach(r => { cfg[r.key] = r.value; });
    fillLinks();
    banner();
    return cfg;
  }, () => cfg);

  // Published news, newest first. Falls back to /news.json while the table is missing.
  async function news(limit) {
    let q = client.from("site_news").select("slug,published_on,tag,title,body")
      .eq("published", true).order("published_on", { ascending: false }).order("created_at", { ascending: false });
    if (limit) q = q.limit(limit);
    const { data, error } = await q;
    if (!error && data) return data.map(n => ({ id: n.slug, date: n.published_on, tag: n.tag, title: n.title, body: n.body }));
    const items = await fetch("/news.json").then(r => r.json());
    return limit ? items.slice(0, limit) : items;
  }

  header();
  footer();
  fillLinks();
  // Use the session the event hands over. Calling client.auth.* (e.g. getSession) inside this
  // callback deadlocks supabase-js after an OAuth return, and every later query then hangs.
  client.auth.onAuthStateChange((event, s) => refreshNav(s));

  window.site = { client, cfg, $, esc, say, session, ready, news };
})();
