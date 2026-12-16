# AIRYFIRM V4 Canopy projeksiyon portu — 15 Aralık 2026

## Sonuç

**Geometri portu ve ARM derlemesi PASS; görsel kabul FAIL.** fpvOS'un `project_world`, `project_gain`, `text_quad`, 1200×620 tasarım uzayı, 0,26 radyan yaw, 0,05934 radyan slant ve 3,2 derinlik dönüşümü `src/core/airy_canopy_projection.[ch]` içine taşındı. Raylar, segmentler, metin ankrajları ve ikon ankrajları bu ortak projeksiyonu kullanır. Önceki elle eğilmiş kırık ray hesapları kaldırıldı. Orijinal GLES metin bitmaplerinin quad üzerine projektif kaplanması LVGL 8 çizicisine taşınmadı: LVGL etiketine açı dönüşümü emülatörün video katmanında metni tamamen kaybettirdi; güvenli fallback dik glyph kullanır. Bu nedenle kullanıcı kabul koşulu eksiksiz sağlanmış sayılmaz ve paket gerçek cihaza yüklenmemelidir.

## Kaynak ve lisans

- [fpvOS geometri](https://github.com/gehee/kestrel-gnd/blob/next/ui/canopy.hpp): `canopy_frame`, `project_world`, `project_gain`, `text_quad`.
- [Canopy HUD](https://github.com/gehee/kestrel-gnd/blob/next/hud/hud_canopy.cpp): 456/596 rayları, 525/534 izleri, 20+12 segment, 512/527/537/560/584 yazı hiyerarşisi.
- [Sağ panel metni](https://github.com/gehee/kestrel-gnd/blob/next/ui/right_panel_text.hpp): VTX ve bitrate satırlarının anlamları. AIRYFIRM doğrulanmamış Mbps/latency değerlerini `N/A` bırakır.
- Kaynak GPL-3.0'dır. Taşınan modüllerde SPDX ve atıf bulunur; tam metin `docs/licenses/kestrel-gnd-GPL-3.0.txt`. MIT tabanlı uygulama ile birleşik dağıtımın GPL-3.0 kaynak sağlama ve bildirim yükümlülükleri ayrıca karşılanmalıdır. Bu geliştirme cihazda veya kamuya dağıtılmadı.

## Koordinat doğrulaması

1280×720 video koordinatları, dıştan içe:

| Nokta | Sol | Sağ |
|---|---:|---:|
| Üst ray başlangıcı `(0,456)` | `(1,9; 541,9)` | `(1278,1; 541,9)` |
| Üst ray sonu `(252,456)` | `(289,3; 513,7)` | `(990,7; 513,7)` |
| Alt ray başlangıcı `(0,596)` | `(13,0; 703,3)` | `(1267,0; 703,3)` |

Bu değerler bağımsız sayısal testte 1,2 piksel toleransla doğrulandı. Sağ/sol ayna simetrisi ve `project_gain` eşitliği test edildi. Kullanıcı yerleşim editöründeki konum ve genişlik ayarları projeksiyondan sonra uygulanır; varsayılanlar kaynaktaki koordinatları korur.

## Görsel inceleme

Kaynak referansı: `F:/AIRYFIRM/output/v4-canopy/fpvos-reference-user.png`. Son emülatör karesi: `F:/AIRYFIRM/output/v4-canopy/canopy-projection-final.png`. Her iki video alanı 1280×720 olarak değerlendirildi. Emülatörde kullanıcı tarafından verilen `forestredwhiteblack.mp4` test videosu kullanıldı; bu gerçek FPV kamera kaydı değildir. Arka planlar farklı olduğundan piksel bazlı HUD katmanı karşılaştırması PASS olarak yapılmadı.

- Üst/alt ray uçları ve iki kanadın perspektif açısı kaynak projeksiyonuyla eşleşir.
- Segmentler aynı dönüşümden geçer ve kalınlıklarına `project_gain` uygulanır.
- Metin ve ikon ankrajları aynı dönüşümden geçer. LVGL glyph yüzeyleri projektif değildir. Sağ panel metin yoğunluğu ve metin/segment boşlukları referansa henüz yeterince yakın değildir.
- Wi-Fi sembolü RF göstergesi olarak kullanılmaz. FC telemetrisi tipli kaynağı olmadığı için `N/A`; gerçek RX ve link Mbps sayaçları olmadığı için `N/A` korunur. Emülatör sahte FC verisi bu görselde kapalıdır.

## Test ve derleme

- `test_canopy_projection`: PASS. Üst/alt ray fixture'ları, simetri, quad ve gain.
- `make run` (`test_profiles`, `test_themes`, `test_diag`, `test_v3`, menü yapısı): PASS. Önceden var olan testlerdir; donanım regresyonu değildir.
- Emulator CMake BoxPro derlemesi: PASS; ekran görüntüsü görsel FAIL.
- ARM BoxPro Release ve OTA paketleme: PASS. `app.fex` 8.207.700 bayt / 8.388.608 bayt sınırı; MD5 `b81a6b2ab37ea0f0e5045116a5fd55f9` paket içi değerle eşleşir.
- OTA: `F:/AIRYFIRM/output/v4-canopy/HDZERO_BOXPRO-V4-CANOPY-PROJECTION-VISUAL-FAIL-UNTESTED.bin` (10.547.200 bayt), SHA-256 `8A036199F78CCDBEDAAAA7FF8F06969C72A40362C2BD9BA3E074556897651626`.

## Değişen dosyalar

`src/core/airy_canopy_projection.[ch]`, `src/core/airy_diag_overlay.c`, `CMakeLists.txt`, `test/airyfirm_ui/Makefile`, `test/airyfirm_ui/test_canopy_projection.c`, `docs/licenses/kestrel-gnd-GPL-3.0.txt`, bu rapor. Önceki V3/V4 değişiklikleri mevcut kirli dalda korunmuştur. HDZero görüntü yolu, DVR, No OSD/Dual DVR kilitleri ve firmware yükleme betikleri değiştirilmedi. BoxPro'ya flash yapılmadı.

## Açık kalan işler

Görsel kabul için metin ve ikonların LVGL üzerinde güvenli projektif quad rasterizasyonu veya eşdeğer hafif bir çizim yolu, ray üzeri etiket kesikleri, özgün segment boşlukları ve zeminden ayrıştırılmış HUD katmanı karşılaştırması gerekir. ARM cihazında CPU/RAM ve gerçek video/DVR etkisi ölçülmedi. Bu paket test veya yükleme önerisi değildir.
