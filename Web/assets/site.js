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
    ["/leaderboard/", "Reytinq"]
  ];
  const here = location.pathname.replace(/index\.html$/, "");

  function header() {
    const links = NAV.map(([href, label]) =>
      `<a href="${href}"${here === href ? ' aria-current="page"' : ""}>${label}</a>`).join("");
    const tg = cfg.telegramUrl ? `<a href="${esc(cfg.telegramUrl)}" target="_blank" rel="noopener">Telegram</a>` : "";
    const el = document.createElement("header");
    el.className = "site-header";
    el.innerHTML = `<div class="wrap">
      <a class="brand" href="/"><span class="brand-tile" aria-hidden="true"></span>Dominonline</a>
      <button class="menu-btn" aria-label="Menyu" aria-expanded="false">☰</button>
      <nav class="nav">${links}${tg}<a class="cta" id="nav-account" href="/login/">Daxil ol</a></nav>
    </div>`;
    document.body.prepend(el);
    const btn = el.querySelector(".menu-btn"), nav = el.querySelector(".nav");
    btn.onclick = () => btn.setAttribute("aria-expanded", nav.classList.toggle("open"));
  }

  function footer() {
    const social = [["telegramUrl", "Telegram"], ["instagramUrl", "Instagram"], ["tiktokUrl", "TikTok"], ["youtubeUrl", "YouTube"]]
      .filter(([k]) => cfg[k]).map(([k, n]) => `<a href="${esc(cfg[k])}" target="_blank" rel="noopener">${n}</a>`).join("");
    const mail = cfg.contactEmail ? `<a href="mailto:${esc(cfg.contactEmail)}">Dəstək</a>` : "";
    const el = document.createElement("footer");
    el.className = "site-footer";
    el.innerHTML = `<div class="wrap">
      <span>© ${new Date().getFullYear()} Dominonline</span>
      <nav>${social}${mail}<a href="/privacy/">Məxfilik</a><a href="/terms/">Qaydalar</a><a href="/account-deletion/">Hesabı sil</a></nav>
    </div>`;
    document.body.append(el);
  }

  // Elements with data-link="telegramUrl" etc. get their href from config, or hide when empty.
  function fillLinks() {
    document.querySelectorAll("[data-link]").forEach(a => {
      const v = cfg[a.dataset.link];
      if (v) a.href = a.dataset.link === "contactEmail" ? "mailto:" + v : v; else a.hidden = true;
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

  header();
  footer();
  fillLinks();
  // Use the session the event hands over. Calling client.auth.* (e.g. getSession) inside this
  // callback deadlocks supabase-js after an OAuth return, and every later query then hangs.
  client.auth.onAuthStateChange((event, s) => refreshNav(s));

  window.site = { client, cfg, $, esc, say, session };
})();
