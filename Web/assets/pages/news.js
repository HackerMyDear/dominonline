// News page: published items from Supabase site_news with /news.json fallback.
(function () {
  const { $, esc } = window.site;
  window.site.ready.then(cfg => {
    const note = $("news-tg-note");
    if (note) note.hidden = !cfg.telegramUrl;
  });
  window.site.news().then(items => {
    if (!items.length) {
      $("list").innerHTML = '<p class="muted">Hələ xəbər yoxdur.</p>';
      return;
    }
    $("list").innerHTML = items.map(n => `<article class="news-item" id="${esc(n.id)}">
      <div class="news-meta">
        <time datetime="${esc(n.date)}">${esc(n.date)}</time>
        ${n.tag ? `<span class="tag">${esc(n.tag)}</span>` : ""}
      </div>
      <h3>${esc(n.title)}</h3>
      <p class="preline">${esc(n.body)}</p>
    </article>`).join("");
    if (location.hash) document.getElementById(decodeURIComponent(location.hash.slice(1)))?.scrollIntoView();
  }).catch(() => {
    $("list").innerHTML = '<p class="muted">Xəbərlər yüklənmədi.</p>';
  });
})();
