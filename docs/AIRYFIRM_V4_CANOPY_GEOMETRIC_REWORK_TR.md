# AIRYFIRM V4 Canopy geometrik HUD revizyonu

**Güncel durum:** Bu revizyonun yerini
`AIRYFIRM_V4_CANOPY_RECOVERY_TR.md` aldı. Aşağıdaki paket ve görseller önceki
derlemenin kanıtıdır; güncel test paketi için yeni rapora bakın.

Tarih: 15 Aralık 2026. Dal: `airyfirm/v4-canopy`; temel commit:
`d07635bb5931fc8cac0f2cbe67c049d90f7ff53c`. Çalışma ağacı V3 ve V4
değişiklikleri içerdiği için paket build kimliği `d07635bb5931-dirty` olur.

## İncelenen kaynaklar

- Kullanıcının fpvOS ekran görüntüsü ve
  [kestrel-gnd `hud_canopy.cpp`](https://github.com/gehee/kestrel-gnd/blob/next/hud/hud_canopy.cpp).
- `src/core/msp_displayport.c` içindeki `recive_one_frame()` ve `update_osd()`;
  `src/core/osd.c` içindeki `osd_fc_grid_snapshot()` ve OSD çizimi.
- `src/core/airy_diag_overlay.c`, `src/core/airy_metrics.c`,
  `src/ui/airy_diag_studio.c`, `src/core/airy_layout.c`.
- [fpvOS varlıkları](https://github.com/gehee/fpvOS/tree/next/br-external/board/ascent-vrx-pro/rootfs-overlay/etc/kestrel)
  ve depodaki GPL-3.0 lisansı. Görseller OTA içine eklenmedi.

## Uygulama

İki arka planlı metin kutusu kaldırıldı. `airy_diag_overlay.c` artık şeffaf
LVGL kökleri üzerinde eğimli üst/alt raylar, ayrı büyük başlıklar, durum
satırları, batarya/RF simgeleri ve iki ayrı 12 segmentli iz çiziyor. RF izi
yalnız taze iki alıcının en küçük DLQ değeriyle doluyor. Yalnızca RF
alıcı/sürücü tarafından doğrulanan VLQ, DLQ, RSSI, kanal ve Latency Lock
gösteriliyor. Video RX Mbps ve Link Capacity gerçek sayaç olmadığından N/A.

FC DisplayPort, `fc_osd` karakter/glyph ızgarası taşır; tipli pil, akım, ARM,
uçuş modu, GPS veya süre telemetrisi sağlamaz. Birim, konum ve font bağımsız
güvenilir ayrıştırma doğrulanmadı. Sol HUD bu alanlar için N/A gösterir.
Mevcut FC OSD katmanı değiştirilmedi. Bir FC glyph'i Canopy alanıyla çakışırsa
ilgili Canopy grubu gizlenir; widget editöründe ikisi birlikte görülüp
konumlandırılabilir.

`airy_canopy_layout.c` iki kenar grubunun görünürlük, x/y, genişlik ve
opacity ayarlarını `[airy_canopy]` altında 4:3 ve 16:9 için ayrı saklar.
Fiziksel tuşlar mevcut V3 Studio giriş yolunu kullanır. Reset, Save ve
Cancel işlemleri mevcut V3 düzenini değiştirmez.

`airy_canopy_splash.c` üç mesajı oturum başına bir kez seçer, kırmızı/beyaz
yazı, küçük atıf, hareketli belirsiz ilerleme çubuğu ve sinyalde kısa fade
gösterir. Menüye girildiğinde örtü kapanır. Boot ve HUD ayrı ayarlanır.
Özgün 2560x1440 PNG'nin LVGL yazılım çözümü emülatörde 20 saniyeden uzun
sürdü; bu dosya için otomatik yükleme sınırlandı. PNG pakete sığmaz ve
BoxPro'da performansı doğrulanmadı. MP4 cihazda oynatılmıyor. Bu nedenle
özgün manzara **gerçek cihaz açılışında tamamlanmış değildir**; görüntü yalnız
emülatör test videosunda kullanıldı. Sinyalsiz açılışta güvenli koyu fallback
çalışır.

## Görsel karşılaştırma

Referans ve son emülatör görüntüsü:
`F:/AIRYFIRM/output/v4-canopy/canopy-reference-comparison.png`.
Son tekil emülatör görüntüsü:
`F:/AIRYFIRM/output/v4-canopy/canopy-final-hud.png`.
Kenar konumu, iki eğimli kontur, ayrı segmentler, başlık/satır hiyerarşisi ve
boş merkez referansa yaklaşır. fpvOS'un perspektifli panel dönüşümü ve gerçek
FC alanları hâlâ yoktur; görsel nihai kabul fiziksel ekranda yapılmalıdır.

## Test ve paket

Linux SDL emülatörde 720p HUD, boş merkez, simgeler, segmentler ve N/A
görsel olarak görüldü. Emülatör test videosu, özgün fpvOS MP4'ünün sadece
test için 1288x728 MPEG-1 dönüşümüdür; fiziksel cihaz kanıtı değildir.
`test/airyfirm_ui`, `test/record`, `test/video` PASS. Canopy yerleşimi için
kayıt/yükleme, bozuk ayar, 4:3/16:9 sınır testleri eklendi. FC parser testi
yoktur çünkü parser uygulamak için yeterli tipli veri yoktur. Fiziksel tuş
gezinmesi, DVR kaydı, CPU/RAM ve gerçek video gecikmesi BoxPro'da test
edilmedi. No OSD/Dual DVR kapıları korunur.

ARM BoxPro OTA: `F:/AIRYFIRM/output/v4-canopy/HDZERO_BOXPRO-V4-GEOMETRIC-HUD-UNTESTED.bin`
(10.547.200 bayt), SHA-256
`C6A9ADACFCA3849431E974B5DCC98402A2D0C84ECF707A77ED517DFDC7DB687C`.
İç `app.fex` 8.203.832 bayt; 8.388.608 bayt sınırına sığar. İç MD5
eşleşir. Paket BoxPro'ya yüklenmedi ve saha testi geçmedi.

## Değişen ana dosyalar

`src/core/airy_diag_overlay.c`, `src/core/airy_canopy_layout.[ch]`,
`src/ui/airy_diag_studio.c`, `src/ui/airy_canopy_splash.[ch]`,
`src/core/airy_settings.[ch]`, `src/ui/page_osd.c`, `src/core/main.c`,
`conf/ui.h`, `test/airyfirm_ui/test_v3.c`, `test/airyfirm_ui/Makefile`.

## Donanımda doğrulama

V3 önceki cihaz testini geçmeden V4'ü çalışan sürüm saymayın. Ardından Canopy
profilinde 720p/4:3/16:9, FC OSD çakışma gizlemesi, tuş editörü ve kayıt,
menü geri dönüşü, RF alanları, boot fallback, RAM/CPU ve DVR etkisi ölçülmeli.
