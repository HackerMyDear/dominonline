// FAQ accordion and player feedback form.
(function () {
  const { client, $, esc, say } = window.site;

  client.from("site_faq").select("question,answer").eq("published", true)
    .order("sort_order").order("created_at").then(({ data, error }) => {
      if (error) { $("faq").innerHTML = '<p class="muted">Suallar yüklənmədi.</p>'; return; }
      $("faq").innerHTML = data.length ? data.map(f =>
        `<details><summary>${esc(f.question)}</summary><p>${esc(f.answer)}</p></details>`).join("")
        : '<p class="muted">Hələ sual əlavə olunmayıb.</p>';
    });

  window.site.session().then(s => {
    $("fb-form").hidden = !s;
    $("fb-login").hidden = !!s;
  });

  $("fb-form").onsubmit = async e => {
    e.preventDefault();
    const message = $("fb-message").value.trim();
    if (message.length < 5) return say($("fb-msg"), "Mesaj çox qısadır.");
    const btn = e.submitter;
    btn.disabled = true;
    const { error } = await client.from("site_feedback").insert({
      kind: $("fb-kind").value,
      message,
      contact: $("fb-contact").value.trim()
    });
    btn.disabled = false;
    if (error) return say($("fb-msg"), /rate limit/i.test(error.message)
      ? "Çox mesaj göndərdin, bir az sonra yenə yaz." : "Göndərmək alınmadı.");
    $("fb-form").reset();
    say($("fb-msg"), "Təşəkkürlər! Mesajın bizə çatdı.", true);
  };
})();
