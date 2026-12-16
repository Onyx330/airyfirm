# Record OSD ikinci aşama — kaynak karşılaştırması

Tarih: 2026-12-13. Bu aşamada yalnız araştırma/rapor yapıldı; uygulama,
kayıt, build bayrakları ve menü kilitleri değiştirilmedi. Önceki aşamanın
Diagnostics değişiklikleri korunuyor. Firmware üretilmedi/yüklenmedi.

## Düzeltilen değerlendirme

Resmî kılavuz FC OSD ve Goggle OSD'nin videoya kaydının Record Options'tan
seçildiğini; canlı Goggle OSD görünürlüğünün Video view'daki Enter ile
kontrol edildiğini ayrı anlatıyor. Bu, kayıt/gösterim ayrımının ürünün
tasarlanmış bir davranışı olduğuna dair güçlü kanıttır.
[Kılavuz, OSD](https://docs.hd-zero.com/box-operation#osd).

Resmî kaynak bu işlevi AIRYFIRM'in kullandığı aynı FPGA yazımına bağlıyor.
Dolayısıyla No OSD için ilk tercih yeni clean tap veya yeni encoder
tasarlamak değil, mevcut Record OSD mekanizmasını doğrulayıp kullanmaktır.
Önceki rapordaki 'global register' ifadesi, her çıkışta OSD'nin beraber
kapanacağı şeklinde okunmamalı. Register'ın tek olması, bitlerinin farklı
çıkışları kontrol etmesine engel değildir.

## Karşılaştırılan kaynaklar

1. Üreticinin ayrı BoxPro deposu: `hd-zero/hdzero-boxpro`, `master`.
2. Üreticinin birleşik deposu: `hd-zero/hdzero-goggle`, `main`.
3. Yerel doğrudan upstream Ripples: `ripples-v1.2.2`, commit
   `3f0461f4f204e392667feff9561f7b26d7b665da`.
4. AIRYFIRM HEAD: `d07635bb5931fc8cac0f2cbe67c049d90f7ff53c`.

Resmî uzak kaynaklar bu tarihte GitHub connector üzerinden salt okunur
incelendi; branch URL'leri hareketlidir, cihazda yüklü sürüm oldukları
iddia edilmiyor. Okunan ilgili satırlar ve kaynak URL'leri
`../../output/dvr-audit/phase2-upstream-evidence.json` dosyasına kaydedildi.
Yerel upstream ile AIRYFIRM farkları Git üzerinden karşılaştırıldı.

## Somut çağrı zinciri

Üreticinin ayrı BoxPro kaynakları:

| Kaynak / fonksiyon | Gözlenen davranış |
|---|---|
| [page_record.c](https://github.com/hd-zero/hdzero-boxpro/blob/master/src/ui/page_record.c), `page_record_on_click`, satır 117–120 | Record OSD seçimini `g_setting.record.osd` ve `[record] osd` olarak saklar |
| [app_state.c](https://github.com/hd-zero/hdzero-boxpro/blob/master/src/core/app_state.c), analog/HDZero geçişleri, satır 96 ve 176 | `Display_Osd(g_setting.record.osd)` çağırır; HDZero geçişinde ayrıca `osd_show(true)` vardır |
| [hardware.c](https://github.com/hd-zero/hdzero-boxpro/blob/master/src/driver/hardware.c), `Display_Osd`, satır 983 | `I2C_Write(ADDR_FPGA, 0x84, enable ? 0x11 : 0x01)` |
| Aynı dosya, `Source_HDMI_in`, satır 838 | Eski ayrı BoxPro sürümünde `0x84 = 0x00`; HDZero ile karıştırılmamalı |
| [osd.c](https://github.com/hd-zero/hdzero-boxpro/blob/master/src/core/osd.c), `osd_toggle`, satır 98 | Canlı görünürlük için ayrı `g_setting.osd.is_visible` değerini değiştirir |
| [record/main.c](https://github.com/hd-zero/hdzero-boxpro/blob/master/src/record/main.c), `record_start`, satır 269 | Kayıt context/encoder/muxer hazırlığı; Record OSD'nin FPGA kontrol noktası değil |

Birleşik resmî `hdzero-goggle/main` aynı mekanizmayı koruyor:
`src/core/app_state.c:86,219` ayarı uygular;
`src/driver/hardware-boxpro.c:991` aynı `0x11/0x01` yazımını yapar.
Bu sürümün `Source_HDMI_in` fonksiyonu da Record OSD ayarını uygular
(satır 851); eski ayrı deponun HDMI davranışıyla aynı değildir.
İncelenen iki resmî `src/core/dvr.c` dosyasında `Display_Osd` çağrısı yok;
uygulama kaynak geçişinde yapılıyor.

Ripples sabit upstream'inde ise `dvr_cmd()` kayıt başlangıcında ayarı
yeniden uygular. Bu yeniden uygulama AIRYFIRM'in icadı değildir. AIRYFIRM,
normal yolda bu davranışı korur; deneysel clean yolda false override ekler.

AIRYFIRM'de izlenebilir yerel zincir:

- `src/ui/page_record.c:415`, `page_record_on_click`: Record OSD yalnız eski
  boolean/INI ayarını günceller; burada doğrudan FPGA yazımı yok.
- `src/core/settings.c:578`: eski boolean yüklenir; `airyfirm_mode` ayrı
  yüklenir ve desteklenmeyen mod normal moda düşer.
- `src/core/app_state.c:185`, `app_switch_to_hdzero`: Display_HDZ sonrası
  `osd_show(true)` ve satır 260'ta `Display_Osd(record.osd)`.
- `src/core/app_state.c:84`, `app_switch_to_analog`: satır 91'de aynı ayar.
- `src/core/dvr.c:650`: clean seçilmişse lifecycle false uygular;
  aksi halde satır 654'te upstream `record.osd` uygulanır; ardından REC_START.
- `src/driver/hardware-boxpro.c:1073`: mock edilebilir helper üzerinden
  aynı yazım; upstream'den farklı register/değer yok.
- `src/driver/airyfirm_fpga_osd.c:5`: FPGA 0x64, register 0x84,
  true -> 0x11 / false -> 0x01; `i2c.h` I2C portunu 2 seçer.
- `src/record/main.c:296`, `record_start`: aynı tek VI/VENC ve muxer'ı
  kullanır. Clean dalı dosya/preview adlandırması ve rezervasyonunu değiştirir;
  OSD piksel silme veya ikinci temiz görüntü yakalama işlemi yapmaz.

## İki menünün ilişkisi

Ayarlar ayrı saklanıyor, çalışma sırasında aynı FPGA kontrolünde birleşiyor.
FC OSD ve Goggle OSD için bu Record OSD kodunda iki bağımsız checkbox yok;
tek boolean ikisinin kayıt seçimini birlikte temsil ediyor.

| AIRY Rec Mode | Record OSD | Kayıt başlatırken kodun istediği değer |
|---|---|---|
| With OSD | Yes | 0x11; normal upstream yol |
| With OSD | No | 0x01; normal upstream yol, AIRY kilidinden bağımsız |
| No OSD (deneysel bayrak açık olsaydı) | Yes veya No | 0x01; oturum sonu eski ayara dönüş ve `_no_osd.ts` |
| Dual DVR | Herhangi | Başlatma reddedilir |

Bu tablo **istenen register değerlerini** anlatır; kaydedilmiş görüntü
testinin yerine geçmez. Mevcut varsayılan build'de No OSD satırı seçilemez.

Önemli UX sorunu: 'With OSD' gerçekte 'upstream Record OSD ayarına uy'
anlamına geliyor. Record OSD=No iken bu etiket hâlâ görünür. Kullanıcıya
OSD'nin kesin kaydedildiği söylenmemeli. No OSD'nin TS kısıtı AIRYFIRM'in
adlandırma/uygulama kapısıdır; upstream boolean FPGA kontrolünün TS'ye
özel donanım özelliği olduğuna dair kanıt yok.

## Gerçek mekanizma için kanıt seviyesi

**Doğrulanan yazılım mekanizması:** Canlı LVGL OSD görünürlüğü ayrı;
kayıt OSD tercihi FPGA register 0x84'e uygulanır. Encoder katmanında OSD
ekleme/çıkarma seçeneği kullanılmıyor. Kılavuzun davranışıyla beraber bu,
FPGA'da DVR'a giden görüntünün OSD bileşimini seçen mevcut bir yol olduğunu
güçlü biçimde destekliyor.

**Henüz doğrulanmayan bit haritası:** 0x11 ve 0x01 register adresi değil,
0x84'e yazılan değerlerdir. Bit 4 değişir; bit 0 sabit 1 kalır.
'Bit 4 kesin DVR OSD, bit 0 kesin LCD OSD' tanımını yapan FPGA belgesi/RTL
bulunmadı. Depodaki HDMI yongası register PDF'leri FPGA haritası yerine
geçmez. Eski HDMI yolundaki 0x00 ve OSD'siz HDMI davranışı bu yorumu
destekler ama tek başına ispatlamaz. HDMI çıkışına, farklı kaynaklara ve
tüm VA sürümlerine otomatik genellenmemeli.

Bu nedenle 'mekanizma yok' sonucu artık uygun değil; doğru sonuç:
**üreticinin mevcut kayıt OSD kontrolü var ve aynı yazım kullanılıyor;
eldeki BoxPro/VA sürümünde canlı OSD korunması henüz ölçülmedi.**

## Minimum değişiklik planı — henüz uygulanmadı

1. Önce sıfır kod değişikliğiyle doğrulama: çalışan uygulama/RX/VA kimliği
   kaydedildikten sonra mevcut Record OSD Yes ve No için aynı HDZero
   görüntüsü/FC işaretleri/Goggle işaretleriyle kısa masa başı kayıtların
   karşılaştırılması. AIRY modu normal yolda kalır. Canlı ekran ve dosya
   eşzamanlı gözlenmeli; 540p90 öncelikli, 720p60 ayrıca. Bu turda ayar
   değişimi veya cihaz testi yapılmadı.
2. Bu test başarılıysa yeni VI/VENC veya RGN eklemeye gerek kalmadan
   No OSD'yi mevcut Record OSD yolunun oturumluk override'ı olarak tamamla.
   Eski `[record] osd` tercihini kalıcı olarak değiştirme. Stop/hata/SD yok
   durumunda geri yükleme davranışını mevcut lifecycle üzerinden doğrula.
3. Kaynak girişleri, başlatma ve hata geri dönüşündeki yazımları tek bir
   'etkin kayıt OSD tercihi' politikasıyla tutarlı kılmayı değerlendir:
   normal mod -> eski ayar; aktif clean oturum -> false. Yalnız gerçekten
   override'ı ezebilen çağrıları değiştir; görüntü zamanlama kodunu değiştirme.
   Başarısız yazımın tespiti için önce I2C API hata sözleşmesi incelenmeli;
   readback tek başına piksel doğrulaması sayılmamalı.
4. Etiket çelişkisini normal kayıt davranışını değiştirmeden açıklama veya
   'Legacy / Record OSD' anlamını belirten metinle gider. With OSD'yi birden
   zorla true yapmak mevcut Record OSD=No kullanıcı davranışını bozar.
5. Tests: normal Yes/No ile aynı register çağrısı; clean start/stop/error
   restorasyonu; kaynak geçişi; SD yok; isim/segment; Compact/Diagnostics
   etkilenmemesi. Ardından gerçek canlı/kayıt görüntü karşılaştırması.

Planın ilk donanım testi başarılı olsa bile bu aşamanın talimatı gereği
No OSD/Dual kilitleri açılmayacak. Dual ayrı kalır: tek bir ortak kayıt
OSD seçimi, aynı anda farklı OSD içeren iki akış sağlamaz.

Sonuç: **No OSD'nin upstream mekanizmasıyla tamamlanması güçlü ve minimum
değişiklik gerektiren adaydır; cihaz doğrulaması olmadan tamamlandı denemez.**
Bu aşamada test çalıştırılmadı: üretim kodu değişmedi, doğrulama kaynak/diff
ve resmî belge karşılaştırmasıyla sınırlı kaldı.
