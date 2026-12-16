# V4 fpvOS tasarım denetimi — 15 Aralık 2026

V3 temel commit d07635bb5931fc8cac0f2cbe67c049d90f7ff53c; çalışma ağacı commit edilmemiş V3 değişiklikleri içeriyordu. Dal airyfirm/v4-canopy oluşturuldu. Durum ve diff output/v4-baseline-status.txt ile output/v4-baseline.patch içine kaydedildi.

Kaynaklar: gehee/fpvOS next ve gehee/kestrel-gnd main, hud/hud_canopy.cpp, splash/splash.c, radio/ar8030_link_stats.cpp. Her iki depo GPL-3.0 olarak işaretli. fpvOS manzara dosyaları background.png 5.730.587 byte, background.mp4 9.332.549 byte olarak kaynak dizininde doğrulandı. Bu oturumdaki araç ikili kaynak dosyalarını aktaramadığı için asset içeriği ve ayrı lisans bildirimi doğrulanamadı, paketlenmedi. Manzaranın korunması kabul ölçütü henüz sağlanmadı.

Canopy referansı kenara dayalı paneller ve boş orta alan kullanıyor; splash DRM/KMS ve çift framebuffer ile ayrı ilk-init programı. BoxPro ise LVGL/Softwinner video yoluyla açılıyor. Bu uygulama fpvOS kodunu taşımıyor; yalnız özgün AIRY CANOPY OSD profili ve kırmızı vurgulu iki kenar paneli ekliyor. Açılış resmi/video/animasyon, özel blade menü ve tam renk temasının uygulanması ertelendi; mevcut video hazırlığına müdahale edilmedi.
