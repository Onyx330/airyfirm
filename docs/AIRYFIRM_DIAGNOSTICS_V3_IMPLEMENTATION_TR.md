# Diagnostics V3 uygulaması

## Kullanım

OSD > Diagnostics V3 / Layout. Dial sekme değiştirir; Enter iki detay sayfası, 10/30/60 s history, collapsed, full, multi görünümünü sırayla seçer. Func düzenleyiciyi açar. Düzenlemede dial alan seçer, Enter değeri düzenleme/seçim arasında geçer. Uzun Enter kaydetmeden kapatır. Save yerleşimi kalıcı yazar ve V3'ü açar; Cancel taslağı iptal eder. Emülatörde w/s dial, d Enter, l Func.

Compact varsayılanı üç küçük widget; Standard sıcaklık ve anten grubunu ekler. Advanced ayrıntıları OVERVIEW/RF/VIDEO/LINK/SYSTEM/DVR/DEBUG sekmelerindedir. Her mod için 16:9 ve 4:3 ayrı kaydedilir; aspect mevcut OSD Mode ayarından gelir. Widget görünürlüğü, x/y, genişlik, üç font boyu, arka plan opacity, altı renk, arka plan, hizalama ve grup taşıma vardır. Adım 4/20 pikseldir. Normal widget gösteriminde dolu FC glyph alanıyla çakışan widget saklanır; edit önizleme örtüşmeye izin verir. İnceleme paneli kullanıcı tarafından açıkça açılır ve FC alanını örtebilir.

## Dosyalar

- core/airy_metrics.c: kaynak yayınları, sistem işçisi, freshness, history, transition sayacı.
- core/airy_layout.c: altı yerleşim, sınırlandırma, bozuk ayarda varsayılan, minIni kayıt ve geri okuma doğrulaması.
- core/airy_v3_format.c: N/A ve kaynak ayrımını koruyan biçimlendirme.
- ui/airy_diag_studio.c: LVGL widget/sekme/editor ve fiziksel input.
- core/input_device.c, ui/page_osd.c, core/airy_diag_overlay.c: mevcut akışa bağlantı.
- test/airyfirm_ui/test_v3.c, test/video/Makefile: backend/yerleşim/format testleri ve parser test bağlantısı.

## Gerçek metrikler

Dört RAW anten ve 10 s min/ortalama/max; receiver DLQ/status/validity ve yaş; VLQ; bildirilen kamera modu/FPS ve mode değişimleri; gözlenen signal/lock geçişleri; tamamlanan kesinti süreleri; kabul/CRC/uzunluk reddi OSD sayıları ve packet/s; font/grid/FC/VTX bilgisi; sıcaklık/peak/trend, fan komutu, giriş gerilimi; CPU toplam/proses, RAM available/RSS, thread, uptime/load/frekans; mevcut DVR/SD ayar ve durumları; build commit/UTC ve runtime version.

Sistem kaynakları emülatörde BoxPro verisi gibi sunulmaz. İlk CPU ölçümüne delta gerektiği için N/A denir. Signal bilinmiyorsa ilk görülme loss sayılmaz; bilinmeyen aralıklarda kayıp süresi uydurulmaz. History örnekleri zaman damgalıdır, fiziksel döngü hızına göre yaklaşık 3–4 Hz olabilir.

## Sınırlar

Gerçek RX Mbps, VI/display/encoder FPS, uçtan uca gecikme, video sequence loss, fan RPM ve gerçek SD throughput için doğrulanmış kaynak yok; N/A. Grafik yalnız RF ve LINK için vardır; her sistem metriğine history eklenmedi. Editör bir serbest HUD düzenleyicisidir; her debug satırı bağımsız widget değildir. Full/multi/katlama oturumluk, widget düzenleri kalıcıdır. UI nesneleri init sırasında ayrılır; metin yalnız değişince güncellenir, style ve chart güncellemeleri hâlâ periyodiktir. Donanım performans kabulü tamamlanmış sayılmaz.

DVR/FPGA davranışı, No OSD ve Dual kilitleri değiştirilmedi. Flash yapılmadı.
