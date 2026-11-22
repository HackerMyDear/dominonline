// Home page interactions: Telegram availability note, latest 3 news items, and scroll reveal.
(function () {
  const { $, esc } = window.site;

  window.site.ready.then(cfg => {
    const soon = $("tg-soon");
    if (soon) soon.hidden = !!cfg.telegramUrl;
  });

  window.site.news(3).then(items => {
    const box = $("news-mini");
    if (!box) return;
    box.innerHTML = items.slice(0, 3).map(n => `<li>
      <div class="news-mini-meta">
        <time datetime="${esc(n.date)}">${esc(n.date)}</time>
        ${n.tag ? `<span class="tag">${esc(n.tag)}</span>` : ""}
      </div>
      <a href="/news/#${esc(n.id)}">${esc(n.title)}</a>
    </li>`).join("") || '<li class="muted">Hələ xəbər yoxdur.</li>';
  }).catch(() => {
    const box = $("news-mini");
    if (box) box.innerHTML = '<li class="muted">Xəbərlər yüklənmədi.</li>';
  });

  const cards = Array.from(document.querySelectorAll(".glass"));
  const reduced = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  if (!reduced && "IntersectionObserver" in window && !document.documentElement.classList.contains("no-3d")) {
    cards.forEach((el, i) => {
      el.classList.add("reveal");
      if (i === 0) el.classList.add("in");
    });
    const io = new IntersectionObserver(entries => {
      entries.forEach(entry => {
        if (entry.isIntersecting) entry.target.classList.add("in");
      });
    }, { threshold: 0.14 });
    cards.forEach(el => io.observe(el));
  }
})();
