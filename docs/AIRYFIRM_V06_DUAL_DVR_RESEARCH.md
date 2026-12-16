# AIRYFIRM V0.6 — Dual DVR araştırması (devam)

> 2026-12-13 düzeltmesi: Aşağıdaki FPGA OSD açıkken/kapalıyken iki kaydın
> içeriğine dair ifadeler doğrulanmış donanım sonucu değil, aday mimarinin
> varsayımıdır. Global register yazımı display/VI ayrımını kanıtlamaz.
> Güncel kanıt ve belirsizlikler: [devralma incelemesi](AIRYFIRM_DVR_AUDIT_2026-12-13_TR.md).

Durum: **ARAŞTIRMA / DEVRE DIŞI.** Dual DVR seçeneği `Record Option` içinde
görünür ama seçilemez. `dvr_cmd(DVR_START)` bu modda kayıt başlatmaz. Bunu
`test/record/test_dvr_naming.c` doğruluyor. V0.6'da bu davranış değişmedi.

## V0.6'da yeni doğrulanan SDK bulguları (kaynak: repodaki Allwinner SDK başlıkları + `libmedia_mpp.so`)

| Bulgu | Kaynak | Dual DVR'a etkisi |
|---|---|---|
| `OVERLAY_MAX_NUM_VI = 0`, `COVER_MAX_NUM_VI = 0` | `lib/softwinner/include/middleware/include/utils/plat_defines.h` | Overlay VI kanalına **eklenemez**. Tek bir VI kaynağından iki farklı görüntü (OSD'li / OSD'siz) VI seviyesinde üretilemez. |
| `OVERLAY_MAX_NUM_VENC = 8` | aynı dosya | Overlay **encoder başına** eklenebiliyor. Kodlayıcı A temiz, kodlayıcı B OSD bindirmeli olabilir. Teorik olarak doğru mimari bu. |
| `OVERLAY_ATTR_S.mPixelFmt`: "now only support ARGB1555 or ARGB4444" | `mm_comm_region.h` | OSD bitmap'i 16 bit/piksel olmalı. LVGL ARGB8888 çıktısının dönüştürülmesi gerekir (CPU maliyeti). |
| Bölge boyutu W/H `[4,4096]` (2'ye hizalı), konum 4'e hizalı, katman `[0,7]` | `mm_comm_region.h` | 1280×720 tam ekran bindirme tek bölgeyle mümkün. |
| `AW_MPI_RGN_Create/SetBitMap/AttachToChn/DetachFromChn` export ediliyor | `libmedia_mpp.so` (dizgi araması) | API ikili kütüphanede mevcut. Firmware tarafında hiç kullanılmadı ve **çağrılmadı**. |
| `VIU_MAX_DEV_NUM = 1`, `VIU_MAX_PHYCHN_NUM = 1`, `VIU_MAX_EXT_CHN_NUM = 16` | V0.5 analizi | Tek fiziksel giriş var. Aynı VI'dan birden fazla sanal kanal açılabilir: `vi2venc.c` zaten `AW_MPI_VI_CreateVirChn` kullanıyor. |
| FPGA register `0x84` (0x11 OSD açık / 0x01 kapalı) **globaldir** | V0.3–V0.5 | FPGA OSD'si açıkken iki kayıt da OSD'li, kapalıyken ikisi de temiz olur. Dual DVR için FPGA OSD'si kapalı tutulmalı, OSD ise yalnızca encoder B'ye RGN ile bindirilmeli. |

## Olası mimari (doğrulanmadı)

1. FPGA OSD kapalı (`0x84 = 0x01`). VI temiz görüntü verir.
2. VI sanal kanal 0 → VENC A (temiz, 720p).
3. VI sanal kanal 1 → VENC B (720p) + `OVERLAY_RGN` (ARGB1555, 1280×720, katman 0).
4. Goggle OSD (LVGL `scr_osd`) periyodik olarak ARGB1555'e dönüştürülür ve
   `AW_MPI_RGN_SetBitMap` ile güncellenir.

## Neden hâlâ devre dışı (kanıt eksikleri)

* **720p90 × 2 kodlama kapasitesi** ölçülmedi. Tek 720p90 kaydın donanım
  sınırına ne kadar yakın olduğu bilinmiyor. İkinci encoder canlı videoda kare
  düşmesine yol açabilir. Video güvenilirliği en üst öncelik.
* **Bellek bant genişliği**: iki VENC, ek VI kanalı ve ARGB1555 bitmap
  güncellemesi (1280×720×2 B ≈ 1,8 MB/güncelleme) birlikte ölçülmedi.
* **CPU maliyeti**: LVGL katmanından ARGB1555'e dönüşüm ve `SetBitMap` sıklığı
  (OSD güncellemesi ~10–30 Hz) ölçülmedi.
* **SD kart yazma hızı**: iki eşzamanlı akış (ör. 2 × 40 Mbps) için ölçüm yok.
* RGN'nin bu SoC üzerindeki gerçek davranışı (`OVERLAY_MAX_NUM_VENC` değerinin
  gerçek sürücüde geçerli olup olmadığı) donanımda doğrulanmadı.
* Kayıt açıkken canlı görüntü gecikmesi veya kesintisi ölçülemez. BoxPro'ya
  flaş yapmak yasak.

## Önerilen donanım test planı (yalnızca kullanıcı onayıyla, uçuşsuz, masa başı)

1. Tek 720p90 kayıt sırasında `top` ile CPU ve VENC kare sayaçlarını kaydet.
2. Ayrı bir test ikilisiyle ikinci VENC'i OSD'siz, RGN'siz aç. Kare düşmesini
   ve canlı gecikmeyi (LED ile fotodiyot ya da kamera ile) ölç.
3. Ancak ondan sonra RGN bindirmesini ekle.
4. Her adımda canlı görüntüde kare düşmesi varsa vazgeç.

Bu adımlar tamamlanmadan Dual DVR **etkinleştirilmeyecek**. Matristeki durumu:
**BLOCKED (donanım kanıtı yok)**.
