# AIRYFIRM V0.6 — Uyumluluk raporu

Taban: Ripples v1.2.2 (`3f0461f`) ve AIRYFIRM V0.5 (`08709a9`). Hedef: HDZero
BoxPro (`HDZ_BOXPRO`). Goggle/Goggle2 hedefleri yalnızca **kaynak düzeyinde**
korundu (`conf/ui.h` makroları). Bu hedefler için derleme ya da test yapılmadı.

## Korunan orijinal davranış

| Alan | V0.6 durumu | Kanıt |
|---|---|---|
| Ana menü (ad, sıra, koşullu girdiler: ELRS ve WiFi Module yalnızca `has_all_features` ile, Analog RSSI yalnızca BoxPro/Goggle2'de) | Değişmedi | `test_menu_structure.py`: kayıt bloğu ve 20 page pack adı `3f0461f` ile birebir. Emülatörde baseline ile yan yana karşılaştırma (01). |
| Tekerlek ve buton davranışı (döndür, tıkla, uzun bas) | Değişmedi | Yeni satırlar mevcut `page_osd` ve IMS tuş işleyicilerini kullanıyor. Emülatörde xdotool ile gezinildi. |
| Head Tracker, ELRS, WiFi Module | Değişmedi | Dokunulmadı. Menü testi bunların yerini doğruluyor. |
| Betaflight/MSP DisplayPort OSD glifleri, FC OSD | Değişmedi | Tema ve tanılama OSD katmanlarına (`scr_osd[0/1]`) dokunmuyor. Tema yürüteci `osd_is_layer()` ile bu katmanları atlıyor. |
| Kamera görüntüsü (parlaklık, kontrast, doygunluk) | Değişmedi | Tema yalnızca LVGL menü renklerini değiştiriyor. IMS görüntü değerleri ve `image_settings_apply` aynı kaldı. |
| RF kanalı, VTX gücü, bant genişliği, kaynak, DVR, termal koruma, fanlar, FPGA | Değişmedi | Profiller yalnızca goggle-yerel OSD görünürlüğünü hesaplıyor (`airy_profile_visibility`). Hiçbir donanım ayarı yazılmıyor. |
| Kritik uyarılar (pil düşük, VRX sıcaklığı) | Hiçbir profilde gizlenmiyor | `test_profiles.c`. Clean profilinde voltaj yalnızca uyarı anında yanıp söner. |
| Record Option (With OSD / No OSD / Dual DVR) | Değişmedi | Dual DVR ve kapılı No OSD hâlâ reddediliyor. Bunu `test/record` doğruluyor. |
| `setting.ini` orijinal anahtarları | Değişmedi | Yeni anahtarlar yalnızca `[airy]` bölümünde. `test_profiles.c` gerçek minIni ile sınıyor. |

## Görsel farklar (bilinçli)

* Menü renkleri artık AIRY Theme'e bağlı. Varsayılan Purple.
* OSD alt menüsünde 5 yeni satır var. Sayfa iki satır kadar uzatıldı.
  Orijinal not metni değişmedi; satır aralığı biraz sıkıştırıldı.
  `UI_OSD_COLS` etiket sütunu genişletildi. Orijinal satırlardaki seçenekler
  birkaç piksel sağa kaydı.
* Image Setting sayfasında ve IMS kaplamasında AIRY Theme ile Restore Default
  Theme satırları var. IMS tuvali 190 px'ten 240 px'e büyüdü.
* Durum çubuğu her temada koyu kalıyor, çünkü simge görüntüleri koyu zemine
  çizilmiş ve opak. White temasında koyu bir bar kullanılıyor.
* Seçim okları (`img_arrow1`) tema metin rengine boyanıyor.

## Bilinen sınırlamalar

* Emülatör telemetrisi simüle: VLQ 0/8, VTX sıcaklığı yok, latency lock açık.
  Bu değerler emülatör sürücülerinden geliyor ve gerçek link ölçümü değil.
* `Diagnostics Position` için Custom konum yok. Güvenli bir sürükleme ya da
  düzenleme akışı tasarlanmadığı için yalnızca dört köşe sunuluyor.
* Goggle/Goggle2 hedefleri derlenmedi. Bu hedeflerde sütun genişlikleri
  emülatörde doğrulanmadı.
* Firmware cihazda çalıştırılmadı. Tüm çalışma zamanı kanıtları emülatöre
  dayanıyor. Donanıma özgü yollar (gerçek FPGA, NCT75, RTC6715, DM5680) **UNVERIFIED**.
