# QA-001 — İstifadəçi təlimatı

## Paneli açmaq

1. Layihəni Unreal Editor-də açın.
2. **Play** menyusunda **Net Mode → Play Standalone**, **Number of Players → 1** seçin və **New Editor Window (PIE)** ilə başladın. Ayrı proses açan **Standalone Game** rejimi PIE olmadığı üçün QA panelini açmır.
3. Açılan lokal oyun pəncərəsində əsas menyu göründükdə pəncərəni fokuslayın.
4. `~` düyməsi ilə Unreal konsolunu açın, `DominoQA` yazıb Enter basın.
5. **DOMINONLINE QA NƏZARƏT MƏRKƏZİ** panelində soldakı bölmələrdən istifadə edin. Paneli bağlamaq üçün **QA-NI BAĞLA** seçin və ya konsola yenidən `DominoQA` yazın.

## Nəticə və reward animasiyasına baxmaq

1. **MÜKAFATLAR VƏ SƏVİYYƏLƏR** bölməsinə keçin.
2. **PREVIEW VICTORY**, **PREVIEW DEFEAT** və ya **PREVIEW LEVEL UP** seçin.
3. Həqiqi GAME-001 nəticə paneli sınaq məlumatı ilə açılır. Mükafat test üçündür; profilə, SaveGame-ə və server balansına yazılmır.
4. Nəticə panelində **RESET PREVIEW** basıb əsas menyuya qayıdın. QA panelini qaytaçmaq üçün `DominoQA` əmrindən istifadə edin.

## Təhlükəsiz match və transport testləri

- **MATÇ İDARƏETMƏSİ** bölməsində panel açıq matçın yalnız ictimai vəziyyətini göstərir. Oflayn bot matçını başlatmaq üçün əsas menyuda olun və aktiv hesab sessiyası olmasın.
- **YERLİ ÇOXNƏFƏRLİ OYUN** bölməsində LocalMock yalnız transport UDP rejimində və ayrılmış olduqda başladılır. Bu, dörd real oyunçu deyil, prosesdaxili test nümunəsidir.
- Hesab sessiyası aktivdirsə, panel **YALNIZ OXU** göstərir; matç və LocalMock başlanması bağlıdır.

## Testlər və hesabat

- **AVTOMAT TESTLƏRİ** bölməsində seçilmiş lokal test qrupunu başladın. Panel əvvəlcə `NÖVBƏDƏDİR` göstərir. Yekun PASS/FAIL nəticəsini Unreal Editor-də **Automation** və ya **Output Log** pəncərəsində yoxlayın.
- **JURNAL VƏ HESABATLAR** bölməsində **JSON + MARKDOWN ÇIXAR** seçin. Fayllar `Saved/QA001/` qovluğunda yaranır.
- Logları **WINDOWS → DEVELOPER TOOLS → OUTPUT LOG** menyusundan aça bilərsiniz. Heç bir canlı Cloudflare xidməti və ya production hesabı test edilmir.

## Panel açılmırsa

Net Mode **Play Standalone** olmalıdır və oyun Editor daxilində PIE dünyası kimi işləməlidir. Oyunun pəncərəsində konsolu açıb `DominoQA` əmrini daxil edin. Panel ayrıca **Standalone Game** prosesində, network client/listen-server sessiyasında və Shipping build-də qəsdən açılmır. **Selected Viewport (PIE)** də lokal Standalone şəbəkə rejimində işləyir.
