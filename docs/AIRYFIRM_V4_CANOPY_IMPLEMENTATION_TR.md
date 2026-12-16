# V4 Canopy uygulama durumu — 15 Aralık 2026

**Güncel durum:** Bu ilk prototip raporu, geometrik HUD revizyonundan önceki
durumu anlatır. Son uygulama, sınırlamalar ve ekran görüntüleri için
`AIRYFIRM_V4_CANOPY_GEOMETRIC_REWORK_TR.md` esas alınmalıdır. İki siyah kutu
kaldırıldı; kenar rayları, segmentler ve ayrı etiketler eklendi. FC telemetrisi
ve özgün PNG'nin cihaz açılışında kullanımı hâlâ tamamlanmış değildir.

Değişiklikler: airy_settings.h/c yeni profil ve canopy_hud ayarı; airy_profile.c özel görünürlük ve kritik uyarı koruması; page_osd.c seçme/toggle satırları; conf/ui.h satır sayısı; airy_diag_overlay.c iki sabit LVGL köşe paneli. Paneller Diagnostics V3 snapshot ve airy_metrics cache kullanır, video/dvr fonksiyonlarını çağırmaz. Menüden profil değişimi yeniden video açmaz. Classic profiller korunur.

Canopy şu anda kısmi prototiptir: sol FC değerleri doğrulanmış feed olmadığı için N/A; sağda video kanal/mod, VLQ, DLQ, ham RSSI ve lock; video RX/link capacity N/A. FC OSD glyphleri ayrı katmanda korunur, ancak örtüşme için gerçek cihaz kontrolü gerekir. V3 editor konumları Canopy panellerine henüz bağlanmadı. Emülatörde köşe panelleri görüldü; sol FC alanları N/A, sağ RF alanları emülatörün sentetik değerleridir. Açılış resmi/animasyonu ve özel menü stili uygulanmadı. Bunları tamamlandı diye saymayın.

Kontroller: build/test sonucu V4_TEST_REPORT_TR.md dosyasında. Donanımda V3 dahi henüz doğrulanmamıştır; V4 firmware flash edilmeye hazır ilan edilmez. Kaynak lisansı fpvOS/kestrel-gnd GPL-3.0; kopya kaynak veya asset dahil edilmedi.
