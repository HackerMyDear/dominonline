// Password reset form.
(function () {
  const { client, $, say } = window.site;
  $("form").onsubmit = async e => {
    e.preventDefault();
    const p = $("p1").value;
    if (p.length < 8) return say($("msg"), "Parol ən azı 8 simvol olmalıdır.");
    if (p !== $("p2").value) return say($("msg"), "Parollar eyni deyil.");
    if (!(await window.site.session())) return say($("msg"), "Link köhnəlib. Giriş səhifəsindən yenisini istə.");
    const { error } = await client.auth.updateUser({ password: p });
    $("p1").value = $("p2").value = "";
    if (error) return say($("msg"), "Parolu yeniləmək alınmadı. Daha güclü parol seç.");
    say($("msg"), "Parol yeniləndi. Yeni parolla oyunda da daxil ola bilərsən.", true);
    setTimeout(() => location.replace("/profile/"), 1500);
  };
})();
