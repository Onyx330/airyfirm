# AIRYFIRM V4 Canopy test raporu — 15 Aralık 2026

**Güncel rapor:** `AIRYFIRM_V4_CANOPY_RECOVERY_TR.md`. Aşağıdaki hash ve
görseller önceki geometrik HUD derlemesine aittir.

Geometrik HUD uygulaması ve sınırları için `AIRYFIRM_V4_CANOPY_GEOMETRIC_REWORK_TR.md` raporuna bakın. Dal `airyfirm/v4-canopy`; temel commit `d07635bb5931fc8cac0f2cbe67c049d90f7ff53c`. Kaynak ağacı V3/V4 değişiklikleri nedeniyle dirty durumdadır.

## Geçen doğrulamalar

- ARM BoxPro ve SDL emülatör derlemeleri tamamlandı.
- Linux VM `test/airyfirm_ui`, `test/record`, `test/video` geçti. Canopy yerleşim sınırları, ayar kaydı/yükleme, bozuk ayar ve eski Diagnostics profilleri `test/airyfirm_ui` kapsamındadır.
- SDL emülatörde 720p test videosu üzerinde geometrik HUD görüldü. Siyah dolgu kutuları yok; eğimli çizgiler ve ayrı segmentli batarya/RF göstergeleri var. `output/v4-canopy/canopy-final-hud.png` ve `output/v4-canopy/canopy-reference-comparison.png` kanıttır.
- Emülatörde fiziksel tuş eşlemesiyle OSD menüsü aşağı kaydırılıp Canopy widget editörü açıldı; `output/v4-canopy/canopy-menu-scroll.png` ve `output/v4-canopy/canopy-editor-ready.png`. Yerleşim kalıcılığı ayrıca birim testiyle doğrulandı.
- `git diff --check` hata vermedi.

## Geçmeyen veya doğrulanmayanlar

- BoxPro'da açılış, RF/FC telemetrisi, tuşlarla editör kaydı, video gecikmesi, CPU/RAM, 4:3 gerçek ekran, DVR ve uzun süre kararlılık test edilmedi.
- Betaflight DisplayPort akışı tipli FC telemetrisi sağlamıyor. Güvenilir parser uygulanmadı; parser testi PASS değildir. FC HUD alanları N/A.
- LIVE RX Mbps ve Link Mbps için doğrulanmış byte sayacı yok; N/A kalır.
- Orijinal PNG, yazılım çözümleme süresi ve 8 MiB app bölüm sınırı nedeniyle cihaz açılışına eklenmedi. MP4 yalnız emülatör test videosu için kullanıldı.
- fpvOS tarzı ayrı Canopy menü kaplaması ve gerçek cihaz görsel kabulü henüz tamamlanmadı. Mevcut ana menü çalışır.

## Son ARM paketi

`F:/AIRYFIRM/output/v4-canopy/HDZERO_BOXPRO-V4-GEOMETRIC-HUD-UNTESTED.bin`: 10.547.200 bayt; SHA-256 `C6A9ADACFCA3849431E974B5DCC98402A2D0C84ECF707A77ED517DFDC7DB687C`. İç `app.fex` 8.203.832 bayt ve MD5 `3adb1322fdd9c2dea78cdf51057c3348`; `app.fex.md5` ile eşleşiyor. Paket BoxPro'ya yüklenmedi. Eski çalışan firmware yedeği değiştirilmedi.

Kaynaklar: `src/core/airy_diag_overlay.c`, `src/core/airy_canopy_layout.c`, `src/ui/airy_diag_studio.c`, `src/ui/airy_canopy_splash.c`, `src/core/msp_displayport.c`, `src/core/osd.c`, `test/airyfirm_ui/test_v3.c`. fpvOS görseli ve kodu için lisans/kaynak bilgisi `output/v4-canopy/ASSET_ATTRIBUTION.md` dosyasında tutulur.
