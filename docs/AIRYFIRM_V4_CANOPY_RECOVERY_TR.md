# AIRYFIRM V4 Canopy recovery — 15 Aralık 2026

Dal: `airyfirm/v4-canopy`. Temel commit `d07635bb5931fc8cac0f2cbe67c049d90f7ff53c`; çalışma ağacı V3/V4 değişiklikleriyle dirty. Bu revizyon **görsel nihai kabulü geçmedi** ve BoxPro'da denenmedi.

## Kaynak ve geometri

[kestrel-gnd hud_canopy.cpp](https://github.com/gehee/kestrel-gnd/blob/next/hud/hud_canopy.cpp) ve [ui/canopy.hpp](https://github.com/gehee/kestrel-gnd/blob/next/ui/canopy.hpp) incelendi. Referans 1200×620 tasarım uzayında kenarlardan içeri uzanan iki kanat kullanıyor; iç düzlem eğimi 3,4°, kanat yatay derinlik dönüşü 0,26 radyan, segment izleri 20+12. Bunlar GLES dönüşümleriyle çiziliyor. AIRYFIRM LVGL çiziminde uç noktaları ekran koordinatlarına taşıdı, iki kırıklı üst/alt kontur ve 20 DLQ + 12 VLQ segmenti oluşturdu. GLES derinlik dönüşümü LVGL'ye taşınmadı. Denenen piksel kanat zemini emülatörde opak gri görünerek kullanıcı koşulunu ihlal etti; kaynakta kaldırıldı. Son durumda iki siyah kutu veya opak zemin bulunmaz.

## Veri akışı ve davranış

`src/core/msp_displayport.c` içindeki `parser_osd()` ve `update_osd()` FC'nin tipli pil/akım/ARM/GPS telemetrisi yerine 16 bit glyph satırlarını `fc_osd` dizisine yazıyor. `src/core/osd.c:osd_fc_grid_snapshot()` bu ızgarayı yalnız çizim/çakışma için alıyor. `elrs.c` içindeki `MSP_GET_BAT_VOLTS` **gözlük bataryasını** döndürüyor, uçuş bataryasını değil. Font ve kullanıcı OSD konumu değişebildiğinden glyph'lerden güvenilir, konum bağımsız bir FC ayrıştırıcısı doğrulanmadı. Full görünümde FC alanı `--` ve `FC DATA UNAVAILABLE`; sahte voltaj yok.

Yeni `canopy_hybrid` varsayılanı açık. Hybrid, FC OSD'yi korur ve yalnız ek RF kanadını denemek için sol Canopy kanadını gizler. Orijinal FC glyph'leri sağ kanatla çakışırsa Hybrid aynı ekran kenarında boş konum arar; hiçbir konum güvenli değilse kanadı gizler. Emülatörün örnek FC OSD düzeninde RF kanadı yukarı taşındı, FC glyph'leri korundu. Bu sonuç gerçek BoxPro FC yerleşimi için PASS değildir. Full kullanıcı tarafından seçilebilir ve iki kanadı gösterir; FC verileri yine `--`. Canopy widget editörü konum, genişlik, opacity ve görünürlük kaydını korur. Diagnostics V3 veri toplama yolundan VLQ, iki DLQ ve dört ham RSSI kullanılır. Gerçek RX/Link Mbps ve ölçülmeyen latency değeri üretilmez.

## Açılış

[fpvOS](https://github.com/gehee/fpvOS) GPL-3.0 kaynak manzarasının özgün renkleri korunarak 1280×720 RGB sürümü hazırlandı: `F:/AIRYFIRM/output/v4-canopy/AIRYFIRM/background.png`, 977.211 bayt, SHA-256 `F7589F9838D86B1170C43B77271DB32762C7AA53DD194B7002AA971029613DDB`. Kaynak/lisans `F:/AIRYFIRM/output/v4-canopy/ASSET_ATTRIBUTION.md`. OTA'daki uygulama bölümünün yalnız 182.008 bayt boşluğu kaldığından arka plan pakete eklenmedi. Kod yalnız harici SD kökündeki `AIRYFIRM/background.png` dosyası varsa ve video henüz hazır değilse açılışta yükler; dosya yoksa koyu fallback. SD değiştirilmedi. Donanımda PNG decode süresi ölçülmedi.

Üç mesajın tamamı emülatörde okunur biçimde görüldü: `canopy-boot-0.png`, `canopy-boot-1.png`, `canopy-boot-2.png`. Testte `AIRY_CANOPY_TEST_MESSAGE` yalnız emülatör için seçim zorlar; gerçek açılış `/dev/urandom` ile oturum başına seçim yapar. Hareketli yükleme çubuğu ve sinyalde kısa fade kodda bulunur; gerçek BoxPro video geçişi test edilmedi.

## Görsel test

Kullanıcı tarafından verilen `F:/AIRYFIRM/forestredwhiteblack.mp4` (1280×720, H.264, 24 fps, 10,03 s, SHA-256 `CA48E335B94094E49AAFD1E9FA030D6D2E153A3D296BF151ABA59E6D54B18378`) 1288×728 MPEG-1 emülatör girdisine çevrildi. İçerik hareketli low-poly orman animasyonu; gerçek uçuş kamera kaydı değildir. Son Full HUD ekranı: `F:/AIRYFIRM/output/v4-canopy/canopy-user-video-final3.png`. Hybrid/FC çakışma ekranı: `F:/AIRYFIRM/output/v4-canopy/canopy-hybrid-v2.png`. Referans kopyası: `F:/AIRYFIRM/output/v4-canopy/fpvos-reference-user.png`.

| Referans alt HUD | AIRYFIRM alt HUD |
| --- | --- |
| ![fpvOS referans](../../output/v4-canopy/fpvos-reference-user.png) | ![AIRYFIRM emülatör](../../output/v4-canopy/canopy-user-video-final3.png) |

Yalnız alt kanatları kıyaslayınca iki yana yaslanan üst/alt eğimler ve segmentli izler var; referansın perspektif dönüşümü, renkli veri izleri, gerçek FC değer hiyerarşisi ve içerik yoğunluğu henüz karşılanmıyor. Görsel kabul **FAIL**.

## Test ve performans

- Linux VM `test/airyfirm_ui`, `test/record`, `test/video`: PASS. Canopy ayar yükleme ve 4:3/16:9 widget yerleşim sınır testleri dahil.
- SDL emülatör 720p Full ve Hybrid ekranları: gözlendi; gerçek HDZero akışı değildir. Üç açılış mesajı, SD arka planı ve koyu fallback gözlendi.
- Emülatörde 8. saniyede aynı video ile Canopy kapalı RSS 118.104 KiB, CPU süreç yüzdesi 142; Full açık RSS 118.176 KiB, CPU 138. Bu iki anlık ölçüm BoxPro RAM/CPU veya gecikme etkisini kanıtlamaz.
- BoxPro fiziksel tuşları, gerçek FC OSD, gerçek RF, menü dönüşü, DVR ve canlı video gecikmesi: test edilmedi. FC parser testi yok; parser uygulanmadı.
- `git diff --check`: hata yok. ARM ve SDL derlemeleri PASS.

## ARM paketi

`F:/AIRYFIRM/output/v4-canopy/HDZERO_BOXPRO-V4-CANOPY-RECOVERY-UNTESTED.bin`: 10.547.200 bayt; SHA-256 `C0E338D203CCDA4BBA63AD64A57CAE153CAF60BAF8B941E2B1AA122A93E19DC9`. İç `app.fex` 8.206.600 bayt (8.388.608 sınırına sığar); MD5 `36f9a26d80dab4f6b00b610522116a76`, `app.fex.md5` ile eşleşir. OTA BoxPro'ya yüklenmedi. Önceki firmware/yedek ve No OSD/Dual DVR kilitleri değiştirilmedi.

## Değişen dosyalar ve açık işler

Bu aşamada `src/core/airy_diag_overlay.c`, `src/core/airy_settings.[ch]`, `src/ui/page_osd.c`, `src/ui/airy_canopy_splash.c`, `test/airyfirm_ui/test_profiles.c`, bu rapor ve opsiyonel arka plan/atıf dosyası değişti. V4'ün önceki değişiklikleri çalışma ağacında duruyor.

Görsel kabul için gerçek FPV kamera videosu üzerinde karşılaştırma, perspektifli kanat dönüşümünün LVGL'de performanslı karşılığı, doğrulanmış FC telemetri kanalı veya kullanıcı kontrollü glyph eşlemesi, Hybrid boş yer arama davranışının gerçek FC düzenlerinde doğrulanması ve BoxPro donanım performans/güncelleme testi gerekiyor. Kullanıcının verdiği video low-poly animasyon olduğundan gerçek uçuş videosu testi PASS değildir.




