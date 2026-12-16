# AIRYFIRM devralma ve DVR incelemesi — 13 Aralık 2026

## Sonuç ve kanıt sınırı

Mevcut sistem korundu. No OSD ve Dual DVR etkinleştirilmedi. HDZero canlı
görüntü, Live Diagnostics ve With OSD kayıt için fiziksel çalışma kanıtı
kullanıcının bildirdiği testtir; bu incelemede cihaz bağlantısı kurulmadı.
No OSD için canlı ekran/kayıt ayrımı, Dual için iki farklı eşzamanlı dosya
ve alıcı için gerçek Mbps sayacı henüz doğrulanmış değildir.

İnceleme: uygulama kaynak ağacı ve değişiklik envanteri, hedef/build ayarları,
alıcı/OSD/VI/VENC/muxer/kayıt durum geçişleri, ayarlar ve menü kilitleri,
SDK başlıkları ve ikili export'ları, paketleme/güncelleme kodu ve önceki
V0.3–V0.6.3 araştırma/test kayıtları. `src` altında 418 dosya var.
Bu rapor tüm vendor ikililerinin tersine mühendisliği veya her kaynak
satırının eksiksiz güvenlik denetimi iddiası değildir. FPGA RTL/register
haritası, çalışan cihazın kernel/SDK durumu ve canlı ölçümleri elimizde yok.

## Kaynak ve mevcut derleme

- İnceleme başlangıcında `ripples` çalışma ağacı temizdi.
- HEAD: `d07635bb5931fc8cac0f2cbe67c049d90f7ff53c`.
- Sabit upstream `ripples-v1.2.2` commit'i:
  `3f0461f4f204e392667feff9561f7b26d7b665da`.
- Checkout/reset/rebase yapılmadı; mevcut geçmiş ve kaynaklar korundu.
- `CMakeLists.txt`: `HDZGOGGLE`, `record`, `rtspLive` ayrı çalıştırılabilirler.
  `HDZ_BOXPRO` -> `HDZBOXPRO=1`; No OSD varsayılan OFF. Emulator SDL ve
  mock sürücüler kullanır; gerçek VENC/muxer cihaz testi yerine geçmez.
- `lib/softwinner/CMakeLists.txt` hazır üretici `.so` dosyalarını bağlar.
  `setup.sh` Bootlin ARM musl 2018.02-2 araç zincirini seçer. Betik
  `rm -rf build_*` içerdiğinden bu incelemede çalıştırılmadı.
- Önceki derleme/test raporları tarihsel kanıttır, bu turda yeniden alınmış
  tam firmware/emülatör derlemesi değildir.

Mevcut `firmware/v0.6.3/HDZERO_BOXPRO-77-211-1.2.2-ripples-d07635bb5.bin`:

| Kontrol | Bu turdaki sonuç |
|---|---|
| Boyut | 9.809.920 bayt |
| SHA-256 | `960dcd83f52366c67b7126f7d5c1cde8f765432f8e95c199c848df0a9f8602a7` |
| Dış arşiv | `hdzgoggle_app_ota-1.2.2-ripples-d07635bb5.tar`, RX-77, VA-211 |
| İç uygulama | `app.fex`: 7.470.604 bayt; paket içi MD5 eşleşiyor |
| Bölüm sınırı | 8.388.608 bayta sığıyor |
| Cihazdaki sürüm | NOT TESTED; bu arşivle aynı olduğu bilinmiyor |

Kanıt: `../../output/dvr-audit/artifact.json`. Dosya adı ve iç arşiv adı HEAD
ile uyumlu; bu, kaynaklardan bit düzeyinde yeniden üretilebilirlik veya
çalışan cihazın kimlik doğrulaması değildir. Paketleme sürümü Git HEAD'den
alıyor; dirty kaynak durumu tek başına bu isimden anlaşılmaz.

## Mimari ve video/OSD yolu

| Dosya / fonksiyon | Somut davranış | Anlamı |
|---|---|---|
| `src/core/main.c`, `thread.c`, `app_state.c` | Başlatma, UI/durum ve periyodik donanım işleri | DVR uygulama durumuna bağlı; kayıt ayrı süreçte |
| `src/driver/hardware-boxpro.c`, `HDZERO_detect`, kaynak geçişleri | FPGA, video zamanlaması ve kaynak yönlendirmesi | Canlı görüntü yolu VENC callback'i değildir |
| `src/driver/dm5680.c`, `DM5680_get_rssi/get_vldflg/OSD_parse` | UART durum, RSSI, geçerlilik ve OSD verileri | ARM'a gelen bu paketler video payload akışı değil |
| `src/core/msp_displayport.c`, `recive_one_frame`, `parser_config` | FC karakter/konfigürasyon ayrıştırması | OSD ve VTX telemetrisi ayrı mantıksal veri |
| `src/core/osd.c`, `fc_osd_init`, OSD güncelleme fonksiyonları | FC glyph'leri ve gözlük öğeleri | OSD salt bir DVR encoder bayrağı değil |
| `src/ui/ui_porting.c`, `hdz_disp_flush` | LVGL çizimini `/dev/fb0` belleğine kopyalayıp `fb_sync` çağırır | UI/OSD düzlemi var; bu, VI öncesi temiz tap erişimi kanıtı değil |
| `src/core/dvr.c`, `dvr_update_record_conf`, `dvr_cmd`, `dvr_update_status` | Kayıt ayarlarını yazar; script ile başlatır/durdurur; hata durumunu izler | With OSD mevcut yol korunmalı |
| `src/record/main.c`, `record_start`, `record_pack`, `record_stop`, `vv_onFrame` | Tek DVR `vv` ve `FFPack_t *ff`, segmentleme, PTS, thumbnail, kapanış | İkinci DVR context/muxer yok |
| `src/record/vi2venc.c`, `vi2venc_prepare/start`, `vi2venc_frameProc` | VI -> VENC bind; GetStream, callback, ReleaseStream | DVR için SoC üzerinde yeniden kodlama |
| `src/record/ffpack.c`, `ai2aenc.c` | TS/MP4 paketleme ve ses yolu | İki kayıt için ayrı muxer ve ses/PTS dağıtımı gerekir |
| `src/record/main.c`, `live_start`, `vvLive_onFrame` | Ayrı VENC context -> `avshare_addvid` -> RTSP | İkinci donanım motoru veya ikinci DVR dosyası kanıtı değil |
| `src/record/rolling.c`, `disk.c`, `src/ui/page_playback.c` | Depolama, silme, gezinme/önizleme | Gerçek çift kayıt için eşli dosya yaşam döngüsü de gerekli |

Kaynakla izlenen kayıt zinciri: alıcı/FPGA görüntüsü -> SoC VI (NV21M)
-> VENC H.264/H.265 -> `vv_onFrame` -> `ffpack_input` -> SD.
Canlı görüntü ve OSD'nin FPGA içindeki dallanma noktası kaynakta belgelenmiyor.
Bu nedenle FPGA OSD'sinin VI'ya kesin olarak hangi noktada eklendiği
elektriksel bir gerçek gibi kabul edilemez.

## No OSD neden Unavailable?

1. `CMakeLists.txt:18`: `AIRYFIRM_ENABLE_NO_OSD` OFF.
2. `src/core/settings.h:134`: kullanılabilirlik yalnız bayrak + BoxPro ile 1.
3. `src/ui/page_record.c`, `airyfirm_mode_available`: No OSD ayrıca TS gerektirir;
   Dual daima false. Gri menü hata değil, bilinçli kilit.
4. `src/core/settings.c` yükleme sırasında desteklenmeyen modu normal moda
   düşürür; `dvr_cmd` desteklenmeyen modu başlatmayı ayrıca reddeder.
5. `src/record/confparser.c`, kayıt ayarı okuyucu: clean yalnız aynı derleme
   koşulu ve TS ile açılır. Burada ayrı Dual uygulaması yoktur.

Hazır fakat deneysel parçalar: `airyfirm_clean_session_start/stop`,
`airyfirm_clean_path/preview`, temiz dosya rezervasyonu (`O_EXCL`) ve
segmentlerde `_no_osd.ts` adlandırması. Bunlar temiz video üretildiğinin
kanıtı değildir. Tek VI/VENC kullanılır; farklı bir clean frame kaynağı açılmaz.

`Display_Osd` -> `airyfirm_fpga_osd_write` FPGA adresi 0x64, register 0x84'e
OSD açıkken 0x11, kapalıyken 0x01 yazar. Bit 0 korunur, bit 4 değişir.
Register kanal seçmez. **Global kontrol olması canlı OSD'yi mutlaka
kapattığı anlamına da gelmez**: display/record yönlendirmesi register haritası
veya çift görüntü testi olmadan bilinmiyor. `Display_Osd` void; lifecycle
callback yazım başarısını onaylamaz. Readback aynı zamanda piksel kanıtı değildir.
Kaynak geçişleri de register'ı yeniden yazabilir.

Karar: bayrağı ON yaparak menüyü açmak yeterli ve güvenli bir tamamlama değil.
İlk donanım koşulu, aynı anda canlı ekranda sabit FC/gözlük OSD işaretleri
kalırken kaydedilen karelerde bulunmadığının gösterilmesidir. Ardından
başlat/durdur, SD yok/dolu, kayıt hatası, kaynak geçişi ve geri yükleme sınanmalı.
Bu koşullar gerçekleşmediği için kilit korunmuştur.

## Dual DVR: kapasite ve eksikler

SDK `plat_defines.h`: `VENC_MAX_CHN_NUM=16`, tek fiziksel VI, sanal kanallar;
`OVERLAY_MAX_NUM_VI=0`, `OVERLAY_MAX_NUM_VENC=8`. Bunlar SDK arayüz sınırlarıdır.
`mm_comm_region.h` ARGB1555/ARGB4444 bölge bitmap'leri tanımlar.
Bu turda `objdump -T lib/softwinner/lib/libmedia_mpp.so` ile
`AW_MPI_VENC_CreateChn`, `AW_MPI_RGN_AttachToChn`, `AW_MPI_RGN_SetBitMap`
export'ları doğrulandı. API varlığı cihazda başarılı çalıştığı anlamına gelmez.

V536 üretici belgesi gerçek zamanlı çoklu akış için 4K30 + 720p30 bildiriyor.
Bu, araştırmayı haklı çıkaran donanım kapasitesi kanıtıdır; **iki fiziksel
encoder motorunu veya BoxPro SDK'sında 720p90 + 720p90 desteğini doğrulamaz**.
Kaynakta V536 referansı `src/core/self_test.c` içinde de var; cihazın silikon
revizyonu okunmadı. [Allwinner V536 brief](https://www.allwinnertech.com/uploads/pdf/2019080515505713.pdf).
BoxPro resmi kılavuzu tek DVR için 90 fps H.264 / 60 fps H.265 yolunu
belgeliyor; Dual garantisi vermiyor. [HDZero BoxPro Operation](https://docs.hd-zero.com/box-operation).

| Kaynak modu | Mevcut VENC ayarı (Normal) | İki kayıt için hesaplanan video yazımı |
|---|---|---|
| 540p90 / crop | 1280x720, 90 fps, H.264, 34 Mbps | 68 Mbps = 8,5 MB/s |
| 720p60 / genel diğer HDZero modları | 1280x720, 60 fps, H.265, 24 Mbps | 48 Mbps = 6 MB/s |
| 1080p30 | 1920x1080, ayarlanan 60 fps, H.264, 34 Mbps | 68 Mbps = 8,5 MB/s |
| 1080p24 | 1920x1080, ayarlanan 50 fps, H.264, 34 Mbps | 68 Mbps = 8,5 MB/s |

Kaynak: `dvr_update_record_conf`. Bunlar ölçüm değil, ayar + aritmetik;
giriş fps'si ile encoder ayarı aynı şey değildir. VBR zirveleri, iki ses
akışı, TS ve dosya sistemi yükü dahil değil. 2x kalite ayarında hesap iki
katına çıkar. SD'nin sürdürülebilir hızı ve stall süreleri ölçülmedi.

1280x720 YUV420 kare 1.382.400 bayt. 90 fps bir kare dizisi 124,416 MB/s,
iki dizi 248,832 MB/s ham veri hacmidir; bu doğrudan ölçülmüş DRAM trafiği
değildir (paylaşım, kopyalar ve yeniden okumalar etkiler). VI kodu 7 buffer
ister: hizalama hariç yaklaşık 9,68 MB. Bir ARGB1555 tam ekran bitmap
1.843.200 bayt; 30 güncelleme/s yaklaşık 55,3 MB/s bitmap hacmi yaratır.
Gerçek RAM/ION boşluğu, bant genişliği, termal pay ve SD gecikmeleri bilinmiyor.

Somut yazılım engelleri:

- `vi2venc_prepare` her çağrıda ortak Vipp oluşturmayı dener; hata sonrası
  devam eder. İkinci consumer için açık kaynak sahipliği/refcount yok.
- `vi2venc_stop(..., all)` ortak VI/ISP'yi kapatabilir. İkinci kayıt arızası
  çalışan kaydı etkilemeden temizlenmelidir.
- `RecordContext_t` tek `ff`, tek dosya indeksi ve DVR zaman tabanı içerir.
  `vvLive` RTSP içindir; kendiliğinden iki TS üretmez.
- RGN attach/bitmap güncellemesini yapan uygulama yolu yok. FPGA OSD'si
  görüntüye zaten işlenmişse RGN ile onu geri çıkarmak mümkün değildir.
- Encoder frame döngüsündeki sabit 2 MiB kopya buffer'ı ve SPS/PPS uzunluk
  işlemleri kapasite sınırları açısından ayrıca denetlenmeli. Mevcut
  `memcpy` öncesi toplam paket uzunluğu sınır kontrolü görünmüyor; bu turda
  donanım kayıt yolu değiştirilmedi.
- Eşli rezervasyon, hata geri alma, segment, thumbnail, retention ve
  playback için iki dosyayı birlikte yöneten oturum yok.

Karar: **BLOCKED; imkânsız olduğu kanıtlanmış değil.** Uygulanabilir aday,
doğrulanmış tek temiz VI kaynağını iki sanal kanala dağıtıp yalnız bir
VENC'e RGN OSD eklemek. Canlı ekranın OSD'si ayrıca korunmalı. Global OSD'yi
kareler arasında aç/kapat veya aynı bitstream'i iki isimle kaydet yaklaşımı yok.

Alternatif: temiz tek kayıt + zaman damgalı OSD olay/glyph kaydı, sonradan
render. Bu native Dual değildir ve önce temiz kayıt ayrımının doğrulanmasını
gerektirir. Ayrı HDMI kaydedici de yalnız HDMI OSD yönlendirmesi ve fps'si
doğrulanırsa değerlendirilebilir; bugünkü özellik olarak sunulmamalı.

## Live bitrate

`rx_status_t` içinde RSSI, DLQ, valid ve status var; alınmış video bayt sayacı yok.
`DM5680_get_rssi` payload[2..5]'ten bunları alıyor. `DM5680_SetBR` yorumundaki
`0=27; 1=17` bir mod komutu; birim/ölçüm/sayaç tanımı değil.
`lqDetect/lqStatistics` konfigürasyon mesajı gelişini 0..8 kaliteye çeviriyor.
UART/MSP/OSD paketlerini saymak video payload Mbps ölçmez.
`vv_onFrame` ve `vvLive_onFrame` uzunlukları ise SoC'nin yeniden kodladığı
DVR/RTSP verisidir; RF'den gelen videonun bayt sayısı değildir.

| Terim | Ölçülecek şey |
|---|---|
| RF bitrate | Fiziksel linkte iletilen bitler; kodlama/FEC/protokol kapsamı açıklanmalı |
| RX video payload bitrate | Alıcıda kabul edilen, tekrarları ayıklanmış video payload baytları |
| DVR bitrate | Yerel H.264/H.265 çıktı; dosya ölçümünde mux/ses ayrıca ayrılmalı |

Güvenilir yeni alıcı/FPGA sayacı belgelenirse:
`Mbps = 8 * delta_video_payload_bytes / delta_monotonic_seconds / 1_000_000`.
Sayaç genişliği, wrap/reset, paket uzunluğu, CRC/FEC kabul politikası,
diversity'de tekrar sayımı, link kaybı ve kaynak değişimi tanımlanmalı.
İlk örnekte, reset'te, eski örnekte veya geçersiz zaman aralığında N/A;
bağlantı sağlıklıyken gerçekten sıfır delta varsa 0 mümkündür.
VLQ yüzdesi x nominal rate ile hesap yapmak gerçek ölçüm değildir.

Bugün bu sayacı sağlayan belgeli arayüz bulunmadı. Yeni register okuma,
alıcı firmware değişikliği veya sahte Mbps hesabı eklenmedi.

## FAILED ve çalışan sürüm

`mkapp/app/script/update_boxpro.sh:256` dış `/sbin/hdz_upgrade_app.sh`
çıktı/exit kodunu alıyor. Hata kodunda yalnız `verify app.fex md5 fail`
metni eşleşirse başarısız dönüyor; diğer hatalar bastırılabiliyor.
Yorumlar eski readback/dd problemine atıf yapıyor, ancak harici script bu
repo tarafından üretilmiyor ve cihazdaki log görülmedi. Bu nedenle önceki
FAILED'in sebebi kesin olarak bu hatadır denemez. Cihazın açılması eski
veya kısmen güncellenmiş bileşenlerle de mümkün olabilir.

Bir sonraki kimlik doğrulaması salt okunur olmalı: Firmware menüsündeki
tam Current Version, `/mnt/app/version`, varsa güncelleme logu ve çalışan
`/mnt/app/app/HDZGOGGLE` / `record/record` hash'leri. RX ve VA sürümleri de
ayrı kaydedilmeli. `generate_current_version` uygulama sürümünü dosyadan,
VA'yı FPGA register'ından, RX'i alıcı durumundan topluyor. Bu turda cihazdan
hiçbiri okunmadı. Güncelleme betiğine körlemesine düzeltme uygulanmadı.

## Uygulanan dar değişiklik ve doğrulama

- `airy_diag_format`: yalnız HDZero Advanced görünümüne
  `RX Mbps N/A (no counter)` eklendi; kayıt preset'i `DVR BR ...` olarak
  ayrıştırıldı. Compact/Standard metinleri korunuyor.
- Snapshot, alıcı polling, FPGA, VENC, kayıt ve Live Diagnostics yenileme
  sıklığı değişmedi. Ek satır Advanced panelini büyütür; mevcut yer bulma/
  sadeleşme davranışı devam eder. Gerçek cihazda görsel yerleşim NOT TESTED.
- `test_diag.c`: tüm DVR preset'leri, link var/yok, geniş/dar mod ve diğer
  kaynaklarda sahte RX Mbps üretilmemesi için regresyon eklendi.

Bu turda Windows/MSYS2 UCRT GCC 16.2.0 ile `-std=gnu11 -Wall -Wextra -Werror`:

| Kontrol | Sonuç |
|---|---|
| Diagnostics format, sınır, yerleşim, refresh ve yeni RX ayrımı | PASS |
| FPGA helper mock yazımları | PASS |
| Clean lifecycle mock start/stop | PASS |
| Clean dosya yolu/suffix/bounds testleri | PASS |
| Python menü yapısı; gerçek upstream Git karşılaştırması | PASS |
| Mevcut arşiv iç MD5 / boyut | PASS |
| Yeni tam ARM firmware / SDL görsel çalışma | NOT TESTED |
| Canlı ekran OSD kalırken clean DVR | BLOCKED |
| Eşzamanlı iki farklı DVR, SD/termal/kare kaybı | BLOCKED |
| Gerçek RX payload Mbps | BLOCKED |

Loglar `../../output/dvr-audit/` altında. Yeni firmware üretilmedi veya
yüklenmedi. Bu değişiklikler cihazda çalışan sürüme henüz uygulanmış değildir.

Sonraki teknik sıra: çalışan sürüm kimliği -> FPGA display/VI OSD ayrımı
kanıtı -> tek clean kayıt yaşam döngüsü -> ortak VI sahipliği ve iki VENC
masaüstü tasarımı -> üretici RGN/encoder testi -> iki muxer/eşli dosya
uygulaması -> aynı fps/çözünürlükte uzun süreli SD, kare/PTS, termal ve canlı
gecikme doğrulaması. Her donanım aşaması ayrı kontrollü masa başı çalışma
gerektirir; bu rapor otomatik kurulum veya özelliği açma talimatı değildir.
