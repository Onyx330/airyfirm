# AIRYFIRM V0.5 — Gerçek BoxPro derlemesi ve Dual DVR durumu

Tarih: 2026-12-12. Dal: `airyfirm/dual-dvr` (yalnızca yerel, push yapılmadı).
Firmware kaynağı: `08709a94c7fd8996d7bdc0f14c0e0d639d2f2ec1`. Temiz referans: `3f0461f` (`ripples-v1.2.2`).

## 1. Derleme ortamı

- Windows 10 LTSC üzerinde **taşınabilir QEMU 11.1.0** (`F:\AIRYFIRM\tooling\qemu\app`). WHPX yok, bu yüzden saf TCG yazılım emülasyonu kullanıldı. Yönetici yetkisi, WSL veya yeniden başlatma gerekmedi.
- Konuk: Ubuntu 22.04.5 cloud image (`tooling/vm/airyfirm-disk.qcow2`). Bu imaj önceki bir oturumda hazırlanmıştı ama raporlanmamıştı. Eski SSH anahtarları başka bir Windows kullanıcısının ACL'i yüzünden okunamıyordu. Bu yüzden `tooling/vm05/` altında yeni bir anahtar ve yeni cloud-init seed (`instance-id` 05) oluşturuldu.
- Toolchain, upstream'in resmi Bootlin `armv7-eabihf--musl--stable-2018.02-2` paketi (GCC 6.4.0, binutils 2.29.1). SHA-256 değeri `fcf96bf1…4060` doğrulandı. SDK (`lib/`) baseline ile bire bir aynı.
- Derleme akışı: `setup.sh` ve ardından `make -C build_boxpro`. Bu, upstream'in kendi yöntemi. Betikler `F:\AIRYFIRM\output\build-scripts\` altında.
- Kaynak, VM'e git bundle ile aktarıldı. Hiçbir şey uzağa gönderilmedi.

## 2. Değiştirilen dosyalar (V0.5)

| Dosya | Neden |
|---|---|
| `src/ui/page_record.c` | `#include <log/log.h>` eklendi. V0.4 (`23b6eea`), GCC 6.4 `-Werror` ile **derlenmiyordu** (`implicit declaration of LOGI`). |
| `test/video/Makefile` | BoxPro test ikilisi artık `airyfirm_fpga_osd.c` dosyasını da linkliyor. Bu bir AIRYFIRM regresyonuydu. |
| `test/record/test_dvr_naming.c` | Upstream'de de bozuktu: `CAM_MODE` artık bir makro. Bunun için `camera_video_snapshot()` stub'ı eklendi. Yeni test: Dual DVR ve kapılı No OSD modunda `dvr_cmd(DVR_START)` kaydı başlatmamalı, FPGA'ya yazmamalı, script çalıştırmamalı. Mutasyon kontrolü yapıldı: ret koşulu kaldırılınca test FAIL veriyor. |
| `docs/AIRYFIRM_V05_RAPOR.md`, `docs/build-logs/v0.5/` | Bu rapor ve loglar. |

## 3. Derleme sonuçları

| Hedef | Sonuç |
|---|---|
| Temiz Ripples 1.2.2 BoxPro (`3f0461f`) | **PASS**, `.bin` üretildi |
| AIRYFIRM V0.4 (`23b6eea`) | **FAIL**, `page_record.c:363 LOGI` |
| AIRYFIRM V0.5 (`08709a9`) BoxPro | **PASS**, `.bin` üretildi |
| AIRYFIRM No OSD kapısı ON (yalnızca derleme kontrolü) | **PASS**, paketlenmedi |
| BoxPro SDL emülatörü (baseline ve AIRYFIRM) | **PASS** (derleme ve 30 sn smoke) |

`.bin` bir tar arşividir. İçinde `hdzgoggle_app_ota-…tar` (jffs2 `app.fex` ve md5), `HDZBOXPRO_RX-77.bin` ve `HDZBOXPRO_VA-211.bin` bulunur. FPGA/VA imajları depodakilerle ve baseline ile **bayt bayt aynı**. `app.fex` md5 değeri iç `.md5` dosyasıyla tutuyor.

Tekrarlanabilirlik: ana uygulama `HDZGOGGLE` iki ayrı derlemede bit-aynı çıktı. `.bin`, `record` ve `rtspLive` ise `__DATE__/__TIME__` ile tar/jffs2 zaman damgaları yüzünden her derlemede farklı hash veriyor. Bu durum upstream'de de aynı.

## 4. Gerçek BoxPro `.bin`

- Yol: `F:\AIRYFIRM\output\HDZERO_BOXPRO-77-211-1.2.2-ripples-08709a9.bin` (9 687 040 bayt)
- SHA-256: `b0d21ec87ae984b494f6e11cf7eee7de5df84c100e4db5fab934325621d6242c`
- Referans baseline: `output\baseline-reference\HDZERO_BOXPRO-77-211-1.2.2-ripples.bin`, SHA-256 `1ac5f568a40b6e12289199037eaae6cebde60bfcac06f9a497d515d95099d745`

Bu dosya **deneysel**dir. Derlemenin başarılı olması donanımda doğrulandığı anlamına gelmez.

## 5. Testler (Linux gcc 11.4, VM içinde)

AIRYFIRM'de 13/13 suite PASS: airyfirm_osd, airyfirm_paths, battery, framebuffer, hdmi, ht, motion, record, screen, sleep, video, safety/test_bounds.py, safety/test_shell_arg.py.
Baseline'da `record` suite'i FAIL veriyor. Bu upstream'den gelen bir sorun; geri kalan suite'ler PASS. Ayrıntı `output\TEST_RESULTS.txt` dosyasında.

## 6. No OSD durumu

- Paketlenen `.bin` içinde **kapalı** (`AIRYFIRM_ENABLE_NO_OSD=OFF`). Menüde seçilse bile "With OSD"a geri dönüyor, `dvr_cmd` kaydı reddediyor. Bu davranış testle kanıtlandı.
- Kapı açıkken kod derleniyor (PASS), ancak donanımda hiç çalıştırılmadı. Durum: **UNVERIFIED**.
- Upstream Ripples'in kendi "Record OSD: No" ayarı değişmeden duruyor ve çalışıyor. Bu ayar `_no_osd` soneki eklemez, tek dosyaya OSD'siz kayıt yapar ve aynı FPGA yazmacını (`0x84 = 0x01`) kullanır.

## 7. Dual DVR durumu ve donanım sınırı

**Çalışmıyor; uygulanmadı.** Menü ve `dvr_cmd` bu modu reddediyor (testli).

Kaynak ve SDK'dan elde edilen bulgular:
- `plat_defines.h` değerleri: `VIU_MAX_DEV_NUM=1`, `VIU_MAX_PHYCHN_NUM=1`, `VIU_MAX_EXT_CHN_NUM=16`. Yani tek bir fiziksel yakalama yolu var. Sanal VI kanalları **aynı kareyi** paylaşıyor.
- Kayda giden görüntünün OSD'li ya da OSD'siz olması, FPGA'nın global `0x84` yazmacına bağlı. Aynı anda yalnızca bir durum geçerli olabilir. Bu yüzden iki VENC kanalı açmak iki **aynı** video üretir. Yazmacı kareler arasında değiştirmek yasaklandı ve yapılmadı.
- `VENC_MAX_CHN_NUM=16` ve `OVERLAY_MAX_NUM_VENC=8`. RGN bölgeleri en fazla 2592×2592 olabiliyor.

Mümkün alternatif mimariler (hepsi UNVERIFIED):
1. **VI temiz + 2. VENC'e RGN overlay**: VI OSD'siz yakalanır (`0x84=0x01`). VENC0 temiz kaydı yapar. VENC1 aynı VI'dan beslenir ve LVGL OSD bitmap'i (ARGB) RGN ile yalnızca bu kanala bindirilir. Gereken iki 720p90 kodlama yaklaşık 166 Mpx/s ediyor. Ham YUV trafiği en az ~249 MB/s, buna overlay kopyası (720p ARGB8888 ≈ 3,7 MB/güncelleme) ekleniyor. VE kapasitesi, ısı ve SD yazma hızı ölçülmedi. Ayrıca `0x84=0x01` iken canlı ekranda OSD'nin kalıp kalmadığı BoxPro üzerinde kanıtlanmalı.
2. **Temiz kayıt + OSD verisinin ayrı dosyaya yazılması** ve bindirmenin sonradan yapılması: donanım riski en düşük seçenek, ama gerçek zamanlı ikinci video değil.
3. Kare bazında yazmaç değiştirme: reddedildi (yasak, ayrıca senkronizasyonu güvensiz).

## 8. Kayıt güvenilirliği

Host testleri şu davranışları doğruluyor (PASS): dosya adlandırma (`hdz_0001_no_osd.ts` / `.jpg`), çakışmada `O_EXCL` ile yer ayırma, rolling temizliğinin `_no_osd` dosyalarını tanıması, avshare reset ve naming/RTC davranışı. TS yazımı, JPG önizleme, segment rotasyonu, oynatma/silme, SD hata kurtarma ve encoder hataları ise ancak cihazda test edilebilir: **UNVERIFIED**.

## 9. Doğrulanmamış donanım davranışları

- FPGA `0x84` yazmacının canlı FPV OSD'si üzerindeki etkisi (BoxPro)
- No OSD kaydının görüntüsü, adlandırması ve canlı OSD'nin korunması
- İki eşzamanlı VENC ile 720p90 kapasitesi, bant genişliği, ısı ve zaman damgaları
- Normal kayıt, oynatma, rolling ve SD hata yolları gerçek SD kart üzerinde
- `.bin` dosyasının BoxPro OTA yükleyicisi tarafından kabul edilmesi ve açılış

## 10. Fiziksel kurulumdan önce yapılması gerekenler

1. Resmi Ripples 1.2.2 BoxPro `.bin` dosyası ve kurtarma/geri dönüş yolu elde hazır olmalı (`docs/RECOVERY_AND_ROLLBACK_REVIEW.md`).
2. Masa üstü testleri: açılış, menüler, HDZero ve analog görüntü, Narrow/Wide otomatik algılama, 540p90, DVR bitrate/VBR, normal kayıt, oynatma ve silme.
3. AIRYFIRM menüsünde "No OSD" ve "Dual DVR" seçilince modun "With OSD"a döndüğü ve kayıt yapılmadığı görülmeli.
4. Yalnızca bu adımlar geçtikten sonra, ayrı ve kapılı bir derlemeyle `0x84` ve canlı OSD ölçümü yapılmalı.
5. **Bu firmware uçuşa hazır değildir.** Uçuş testi yapılmadı.
