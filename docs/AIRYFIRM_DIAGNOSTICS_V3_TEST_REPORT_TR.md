# Diagnostics V3 test raporu — 14 Aralık 2026

## Derlemeler

Linux VM, Bootlin GCC 6.4 toolchain, BoxPro Release, AIRYFIRM_ENABLE_NO_OSD=OFF: PASS. Son incremental ARM build exit 0. SDL2/Linux Debug emülatör: PASS. Kaynak aktarımı mevcut VM ağacının izole klonunda yapıldı; fiziksel cihaza bağlanılmadı.

ARM uygulama ELF 3.066.596 byte; OTA 10.270.720 byte. Test adayı: `F:/AIRYFIRM/output/diagnostics-v3/HDZERO_BOXPRO-DIAGNOSTICS-V3-UNTESTED.bin`. SHA256 `8344332403723543d4626738748923047f2bfc38fd09355b8f69332cedf006c9`. Eski sürüm dosyası üzerine yazılmadı. Paket adı temel commit'i içerir; yeni çalışma ağacının tam kimliği için bu hash kullanılmalıdır. Flash yapılmadı.

## Otomatik testler

- airyfirm_ui (V3 dahil), airyfirm_paths, airyfirm_osd, battery, framebuffer, hdmi, ht, motion, record, screen, sleep: PASS.
- video: ilk çalıştırmada yeni airy_metrics_config bağımlılığı linklenmedi. Test Makefile'a telemetry backend eklendi; BoxPro/Goggle/Goggle2 camera-mode testleri tekrar PASS.
- safety: test_bounds, test_grid_bounds, test_osd_row_fit, test_shell_arg, test_upstream_ui_fixes, test_record_notice, test_osd_ini_coords: PASS.
- V3: bilinmeyen başlangıç/geçişler, stale/clock reversal, RSSI mapping, ring wrap, CPU delta, altı kalıcı layout, corrupt/failure/bounds ve N/A format testleri PASS.
- Windows minIni overwrite denemesi başarısız: mevcut kütüphanenin POSIX rename varsayımı. Kütüphane değiştirilmedi. Kayıt sonrası readback doğrulaması eklendi; başarısız kayıt başarı gibi bildirilmez. Hedef Linux persistence testleri PASS.
- git diff --check: PASS (yalnız CRLF normalizasyon uyarıları).

Ham loglar `F:/AIRYFIRM/output/diagnostics-v3/evidence/` altındadır. Eski kaynak uyarıları (ör. donanım yardımcılarında return uyarıları) vardır; warning-free derleme iddiası yoktur.

## Görsel / performans

Xvfb + SDL emülatöründe menüden V3 paneline fiziksel tuş eşdeğerleriyle girildi. FC glyphleri ve engineering paneli birlikte gösterildi; bu sentetik emülatör OSD'sidir, gerçek RF telemetrisi değildir. Ekran görüntüleri output/diagnostics-v3 altında.

History 240 sabit örnek, chart dört seri x 60 nokta; UI nesneleri başlangıçta ayrılır. Ana döngüye yeni donanım okuması veya disk taraması eklenmedi. Sistem işçisi saniyede bir proc/sysfs okur; disabled olduğunda okumaz. Snapshot mutex korumalıdır. Metinler değişmediyse yeniden atanmaz. Style/chart işlemleri periyodiktir; bütün render işlemleri için delta optimizasyonu yapılmış değildir.

VM süreç gözlemi (başlangıç/video evresi): 94.724 KiB RSS, 21 thread, ps yaşam süresi ortalaması %71,2 CPU. Bu sayı QEMU/SDL ve başlangıç taramasını içerir; V3 ek maliyeti veya BoxPro CPU ölçümü değildir. Kontrollü cihaz A/B CPU, RAM, frame drop ve gecikme ölçümü YAPILMADI; performans kabulü açık kalır.

## Cihaz kabulü — yapılmadı

540p90 görüntü + Diagnostics off/compact/standard/advanced + With OSD kayıt ile A/B ölçümü; yoğun FC OSD ve 4:3/16:9 çakışma/kenar kontrolü; bütün sekmeler ve 10/30/60 s chart; edit Save/Cancel/Reset ve yeniden başlatma; RX kaybı/geri gelme/stale davranışı; sıcaklık/fan/CPU kaynak doğrulaması; 30 dakika kayıt sırasında yük ve SD davranışı. Önceki fiziksel test bu yeni binary'nin testi sayılmadı.

Gerçek RX Mbps/FPS/latency/SD throughput N/A davranışı bilinçlidir. No OSD/Dual kilitleri yerinde; DVR/encoder/muxer veya Display_Osd davranışı değiştirilmedi. Bu aday saha için doğrulanmış sürüm değildir.

Ek görsel doğrulama: son emülatör binary ile RF sekmesi, 10 s history ve Func editör açılması görüldü. X=168 -> 172 değiştirildi, Save seçildi ve setting.ini [airy_v3] layout_0_1 içinde 172 geri okundu; [airy] diag_v3=1 görüldü. Kanıt: final-editor.png, final-moved.png, final-saved.png, final-history.png. Bu UI testi gerçek cihaz düğme/ekran testi değildir.
