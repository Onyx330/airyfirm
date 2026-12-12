# AIRYFIRM V0.6 — Yerel HDZero arayüz eklentileri, profiller, temalar, canlı tanılama

Tarih: 2026-12-12. Dal: `airyfirm/dual-dvr` (yalnızca yerel; push yapılmadı).
Firmware kaynağı: `d2bbb5cc49104cb9a2ebf9a6b9776cd8e4b873a5`. Temiz referans: Ripples v1.2.2 `3f0461f`.

> **Uyarı:** V0.6 deneysel bir sürüm. BoxPro'ya flaş yapılmadı ve uçuş testi
> yapılmadı. Bu firmware gerçek FPV uçuşu için **hazır değil**. Aşağıdaki
> çalışma zamanı kanıtlarının tamamı emülatörden geliyor.

## 1. V0.5 doğrulaması ve kontrol noktası

- V0.5 ikilisi yerinde ve değişmedi: `F:\AIRYFIRM\output\HDZERO_BOXPRO-77-211-1.2.2-ripples-08709a9.bin`, SHA-256 `b0d21ec87ae984b494f6e11cf7eee7de5df84c100e4db5fab934325621d6242c`. Bu değer çalışmanın başında ve sonunda yeniden doğrulandı.
- Yerel etiketler: `airyfirm-v0.5` → `08709a9`, `airyfirm-v0.5-docs` → `1ae1e5b`. V0.6 bunların üzerine yeni commit'ler olarak eklendi; geçmiş korundu.
- Aynı ortam kullanıldı: QEMU 11.1.0 (TCG), Ubuntu 22.04 VM ve Bootlin GCC 6.4 toolchain (sha256 `fcf96bf1…4060`). SDK `lib/` dosyaları baseline ile birebir aynı (1301 dosya).

## 2. Yapılan değişiklikler (yerel commit'ler)

| Commit | İçerik |
|---|---|
| `8673896` | `[airy]` ayarları (doğrulama ve güvenli varsayılanlar), profil görünürlük motoru, Live Diagnostics çekirdeği ve katmanı, tema paletleri (`src/core/airy_*`, `src/ui/airy_theme.*`, `settings.*`, `osd.*`) |
| `8847f88` | Altı temanın LVGL menüsüne uygulanması (`airy_theme_apply.c`, `ui_style.c`, `conf/ui.h`, `page_common.c`, `ui_statusbar.*`, `ui_main_menu.c`, `main.c`) |
| `a18ef79` | OSD ve Image Setting alt menülerine AIRY satırları (`page_osd.c`, `ui_image_setting.*`, `page_imagesettings.*`) |
| `d2bbb5c` | Host testleri (`test/airyfirm_ui/`) |
| (docs) | Bu rapor, uyumluluk raporu, kurtarma notları, Dual DVR araştırması, loglar |

### Arayüz yerleşimi (orijinal menü korundu)
- **Ana menü:** değişmedi. Ad, sıra ve koşullu girdiler aynı: ELRS ve WiFi Module yalnızca `has_all_features` ile, Analog RSSI yalnızca BoxPro/Goggle2'de. Head Tracker yerinde. Ayrı bir AIRYFIRM menüsü, kenar çubuğu ya da ana sayfa yok.
  *Not:* gerçek Ripples 1.2.2 menüsünde Audio, Input ve Analog RSSI da var. "Auto Scan" girdisinin gerçek adı **"Startup Scan"**. Kaynak sıra korundu.
- **OSD:** Back'ten önce şu satırlar eklendi: AIRY Profiles, Edit Custom Profile, Live Diagnostics, Diagnostics Detail, Diagnostics Position.
- **Image Setting:** AIRY Theme (Purple/Blue/Black/White/Red/Gray) ve Restore Default Theme. Hem önizleme sayfasında hem video üstü IMS kaplamasında var.
- **Record Option:** With OSD / No OSD / Dual DVR seçicisi değişmedi. Doğrulanmamış modlar reddedilmeye devam ediyor.
- Yeni firmware metinlerinin tamamı İngilizce (test ediliyor).

### Profiller
- Freestyle, Race, Clean ve Custom. Profiller yalnızca goggle-yerel OSD görünürlüğünü hesaplıyor. FC OSD, RF kanalı, VTX gücü, bant genişliği, kaynak, DVR, termal koruma, fanlar ve FPGA'ya **dokunmuyor**.
- Custom, orijinal eleman ayarlarının aynısı. Bu yüzden Ripples'tan geçiş kayıpsız: hiçbir orijinal anahtar yeniden yazılmıyor.
- Kritik uyarılar (pil düşük, VRX aşırı ısınma) hiçbir profilde gizlenmiyor. Clean profilinde voltaj yalnızca uyarı anında yanıp sönüyor.
- Edit Custom Profile, profili Custom'a alıp orijinal eleman düzenleyicisini açıyor. Düzenleyici göster/gizle, ayrı 4:3/16:9 konumu, Save, Cancel ve "Reset all elements" sunuyor.

### Temalar
- Altı tema var, varsayılan Purple. Seçim `[airy] theme` içinde kalıcı tutuluyor ve yeniden flaş gerektirmeden canlı uygulanıyor.
- Paylaşılan LVGL stilleri yerinde güncelleniyor. Nesneler yeniden oluşturulmuyor; yerel renkler tek geçişte yeniden eşleniyor, bu da stil sızıntısını önlüyor. Goggle OSD katmanları, IMS tuvali ve uyarı renkleri atlanıyor.
- Kamera renkleri ve Betaflight glifleri değişmiyor.
- White ve Black temaları okunaklı (WCAG kontrast testleri). Red teması uyarı kırmızısından (`#FF0000`) ayrışıyor.
- Durum çubuğu simgeleri koyu zemine çizilmiş opak görüntüler. Bu yüzden durum çubuğu her temada koyu kalıyor.

### Live Diagnostics
- Varsayılan Off. Kapalıyken **hiç örnekleme yapılmıyor**.
- Seviyeler Compact, Standard ve Advanced; konumlar dört köşe. Yerleşim 4:3 resim alanını ve 16:9'u dikkate alıyor. Analog kaynakta yalnızca analog RSSI gösteriliyor.
- Dürüst veri: VTX sıcaklığı seviye olarak (`L3/8`), anten değeri ham (`ANT RAW`), fan seviye olarak gösteriliyor. Eksik değerler N/A. Uydurma °C, ms, RPM, % ya da dBm yok (test ediliyor).
- Girdi yakalamıyor ve DisplayPort parser'ından ayrı. 250 ms'de bir yalnızca önbellekteki global değerleri okuyor; metin yalnızca değiştiğinde güncelleniyor. Menü kapandıktan sonra da görünür kalıyor (emülatörde doğrulandı).

## 3. Derleme

| Hedef | Sonuç |
|---|---|
| AIRYFIRM V0.6 `d2bbb5c` BoxPro `.bin` (temiz worktree) | **PASS** |
| BoxPro SDL emülatörü (V0.6) | **PASS** |
| No OSD kapısı | Paketlenen ikilide OFF |

- `.bin`: `F:\AIRYFIRM\output\v0.6\HDZERO_BOXPRO-77-211-1.2.2-ripples-d2bbb5c.bin` (9 809 920 bayt)
- SHA-256: `d51bd94fd54b6005c7bfc3d1f43711f0eb1b20ce1cb21d543f202b383bbe9588`
- Paket içeriği: `HDZBOXPRO_RX-77.bin` ve `HDZBOXPRO_VA-211.bin`, V0.5 paketiyle bayt bayt aynı. `app.fex` md5 değeri (`e628247d…`) iç `.md5` dosyasıyla tutuyor.
- Linker uyarıları yalnızca upstream'den gelen 2 adet `liblog.so` uyarısı. Bunlar V0.5'te de vardı.

## 4. Testler

14/14 suite PASS (temiz worktree, gcc 11.4). Yeni `airyfirm_ui` suite'i şunları kapsıyor:
- **Profiller:** geçiş, kalıcılık, gerçek minIni ile bozuk veri senaryoları, kritik uyarıların korunması.
- **Temalar:** kontrast, renk ayrışması, yeniden eşleme ve 600 ardışık geçiş.
- **Tanılama:** biçim, N/A, tampon güvenliği, yerleşim, kapalıyken sıfır örnekleme.
- **Menü yapısı:** git üzerinden `3f0461f` ile karşılaştırma.

Ayrıntılar `output\v0.6\TEST_RESULTS.txt` dosyasında. Regresyon olarak `record` suite'i, Dual DVR ve No OSD modlarının kayıt başlatmadığını hâlâ doğruluyor.

## 5. Ekran görüntüleri

`F:\AIRYFIRM\output\ui-screenshots\` altında 01–13 numaralı görüntüler var: gerçek emülatör yakalamaları, xdotool ile gezinme. Tema galerisi (07), gerçek yakalamalardan oluşan etiketli bir kolaj. Tanılama görüntülerindeki telemetri ve FC OSD **simüle** (emülatör stub'ları). Yöntem `ui-screenshots\README.md` dosyasında anlatılıyor.

Emülatörde bulunup düzeltilen sorunlar:
- OSD sayfasında etiket ve seçenek çakışması
- Orijinal notun taşması
- White temada siyah durum çubuğu kutuları
- Görünmeyen seçim okları
- Okunaksız açılır liste metni
- Önizleme satırında eski tema seçimi

## 6. Dual DVR

Ayrıntılar `docs/AIRYFIRM_V06_DUAL_DVR_RESEARCH.md` dosyasında. Yeni bulgular:
- `OVERLAY_MAX_NUM_VI = 0` ve `OVERLAY_MAX_NUM_VENC = 8`. Overlay yalnızca **encoder başına** eklenebiliyor.
- RGN bitmap formatı yalnızca ARGB1555 veya ARGB4444.
- `AW_MPI_RGN_*` fonksiyonları `libmedia_mpp.so` içinde mevcut.

Olası mimari şu: FPGA OSD'si kapalı, VENC A temiz, VENC B'ye RGN ile OSD bindirmesi. Ancak 720p90×2 kapasitesi, bant genişliği, CPU ve SD yazma hızı ölçülmedi. Bu yüzden mod **devre dışı kaldı**.

## 7. Sonuç matrisi

| # | Kalem | Durum | Kanıt / not |
|---|---|---|---|
| 1 | V0.5 yolları, commit'i ve hash'i doğrulandı, kontrol noktası alındı | **PASS** | Etiketler; V0.5 `.bin` dosyasının hash'i değişmedi |
| 2 | Orijinal ana menü birebir korundu | **PASS** | `test_menu_structure.py` (git `3f0461f`); 01 yan yana karşılaştırma |
| 3 | OSD alt menüsünde 5 yeni satır | **PASS** (emülatör) | 02; xdotool gezinmesi |
| 4 | Image Setting'te AIRY Theme ve Restore | **PASS** (emülatör) | 05–07; IMS'te canlı geçiş ve `theme=3` kaydı |
| 5 | Record Option seçicisi; doğrulanmamış modlar kapalı | **PASS** | `test/record`; menü testi |
| 6 | Yeni UI metinleri İngilizce | **PASS** | menü testi (ASCII kontrolü) |
| 7 | Profiller: kalıcılık, doğrulama, geçiş, bozuk veri | **PASS** | `test_profiles.c` (gerçek minIni); emülatörde `profile=1` |
| 8 | Profiller FC OSD, RF, VTX, DVR ve FPGA'ya dokunmuyor | **PASS** (kaynak ve test) | Yalnızca görünürlük hesabı yapılıyor; donanım yazımı yok |
| 9 | Kritik uyarılar hiçbir profilde gizlenmiyor | **PASS** | `test_profiles.c`; emülatörde Race profilinde pil uyarısı görünüyor |
| 10 | Custom profil düzenleme (göster/gizle, 4:3/16:9, kaydet, sıfırla) | **PASS** (emülatör) | 04; orijinal düzenleyici |
| 11 | Altı tema: kontrast, ayrışma, Red ile uyarı farkı | **PASS** | `test_themes.c` |
| 12 | Temanın canlı geçişi ve kalıcılığı | **PASS** (emülatör) | IMS → White, `[airy] theme=3` |
| 13 | Stil sızıntısı ve nesne yeniden oluşturma yok | **PASS** (kaynak ve test) | Yerinde stil güncelleme ve yeniden eşleme; 600 geçiş testi. LVGL bellek profili ölçülmedi |
| 14 | Kamera renkleri ve Betaflight glifleri değişmiyor | **PASS** (emülatör) | 04 ve 08–12; IMS değerleri aynı |
| 15 | Tanılama: Off varsayılan, seviyeler, konumlar, 4:3/16:9 | **PASS** (emülatör) | 08–12; `test_diag.c` |
| 16 | Tanılama verisi dürüst (N/A, uydurma birim yok) | **PASS** | `test_diag.c` |
| 17 | Kapalıyken polling yok | **PASS** (birim testi) | `airy_diag_due` testi; çalışma zamanı ölçümü yok |
| 18 | Tanılamanın gerçek CPU ve kare süresi maliyeti | **UNVERIFIED** | Ölçülmedi |
| 19 | Analog modda tanılama | **PASS** (birim) / **UNVERIFIED** (çalışma zamanı) | `test_diag.c`; emülatörde analog kaynak yakalanmadı |
| 20 | Gerçek BoxPro `.bin` derlemesi | **PASS** | `d51bd94f…9588`; FPGA imajları aynı |
| 21 | Host regresyonu | **PASS** | 14/14 suite |
| 22 | Dual DVR | **BLOCKED** | Donanım kanıtı yok; devre dışı |
| 23 | `.bin` dosyasının BoxPro'da açılması ve OTA ile kabul edilmesi | **UNVERIFIED** | Flaş yasak |
| 24 | Gerçek video, FPGA, sensörler, DVR ve SD üzerinde çalışma | **UNVERIFIED** | Donanım testi yok |
| 25 | Goggle/Goggle2 hedefleri | **UNVERIFIED** | Derlenmedi |
| 26 | Tanılama kutusunun FC OSD ile çakışmaması | **FAIL** (bilinen sınırlama) | 10 ve 12'de çakışma var; kullanıcı köşe seçmeli |

## 8. Kısıtlara uyum

- Push, bulut derleme, uzak repo değişikliği, WSL, yeniden başlatma, flaş, VTX değişikliği ve uçuş testi **yapılmadı**.
- V0.5 ikilisinin üzerine yazılmadı. Commit geçmişi korundu. Dual DVR etkinleştirilmedi.
- Windows yapılandırmasında değişiklik yapılmadı. Tüm araçlar `F:\AIRYFIRM\tooling` altındaki taşınabilir dosyalar ya da VM içinde.

## 9. Çıktılar

- `F:\AIRYFIRM\output\v0.6\`:
  - `.bin` ve `SHA256SUMS.txt`
  - `SOURCE_COMMIT.txt`, `TOOLCHAIN_MANIFEST.txt`
  - `build-logs\`, `test-results\`, `TEST_RESULTS.txt`
  - `SCREENSHOTS.md`, `COMPATIBILITY_REPORT.md`, `KNOWN_ISSUES.md`
  - `RECOVERY_AND_ROLLBACK.md`, `DUAL_DVR_RESEARCH.md`, `RAPOR_TR.md`
  - `build-scripts\`
- `F:\AIRYFIRM\output\ui-screenshots\`: görüntüler, `README.md`, `SHA256SUMS.txt`
