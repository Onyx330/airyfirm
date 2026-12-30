# AIRYFIRM V0.6 — Kurtarma ve geri dönüş notları

> **Tarihsel belge.** V0.6 için yazıldı. V4 Stable'ın kurulum ve geri dönüş adımları [INSTALL.md](INSTALL.md) içinde.


> AIRYFIRM resmî olmayan, deneysel bir firmware'dir. V0.6 **cihazda
> denenmedi**: BoxPro'ya flaş yapılmadı ve uçuş testi yapılmadı. Gerçek FPV
> uçuşu için hazır **değildir**. Bu belge bir flaş prosedürü değildir.

## Ayarlar ve geçiş (migration)

* V0.6 yeni ayarlarını `setting.ini` içinde yalnızca kendi `[airy]` bölümünde
  tutar:

  | Anahtar | Değerler | Varsayılan |
  |---|---|---|
  | `profile` | 0 Freestyle, 1 Race, 2 Clean, 3 Custom | 3 (Custom = orijinal Ripples davranışı) |
  | `theme` | 0 Purple, 1 Blue, 2 Black, 3 White, 4 Red, 5 Gray | 0 |
  | `diag` | yalnızca tam olarak `1` açık kabul edilir | kapalı |
  | `diag_level` | 0 Compact, 1 Standard, 2 Advanced | 0 |
  | `diag_pos` | 0 Sol Üst, 1 Sağ Üst, 2 Sol Alt, 3 Sağ Alt | 1 |

* Orijinal Ripples anahtarlarının hiçbiri yeniden yazılmaz ya da yeniden
  yorumlanmaz. Custom profil, kullanıcının mevcut eleman göster/gizle
  seçimlerini ve 4:3/16:9 konumlarını aynen kullanır.
* Ripples 1.2.2'den gelen bir `setting.ini` (`[airy]` bölümü yok) Custom,
  Purple ve tanılama kapalı olarak açılır. Görünen OSD orijinaliyle aynıdır;
  yalnızca menü renkleri Purple olur.
* Bozuk ya da aralık dışı değerlerde yalnızca ilgili anahtar varsayılana
  düşer. Bunu `test/airyfirm_ui/test_profiles.c` gerçek minIni ile sınıyor.

## AIRYFIRM içinde geri alma (yeniden flaş gerekmez)

* Tema: **Image Setting → AIRY Theme → Restore Default Theme** (Purple).
* Profil: **OSD → AIRY Profiles → Custom** (orijinal eleman ayarları).
* Tanılama: **OSD → Live Diagnostics → Off** (varsayılan).
* Bunların tamamını sıfırlamak için `setting.ini` içindeki `[airy]` bölümünü
  silmek yeterli. Sonraki açılışta varsayılanlar kullanılır.

## Önceki firmware'e dönüş

* Bilinen iyi V0.5 ikilisi değiştirilmedi:
  `F:\AIRYFIRM\output\HDZERO_BOXPRO-77-211-1.2.2-ripples-08709a9.bin`,
  SHA-256 `b0d21ec87ae984b494f6e11cf7eee7de5df84c100e4db5fab934325621d6242c`.
* Orijinal Ripples 1.2.2 referans ikilisi:
  `F:\AIRYFIRM\output\baseline-reference\HDZERO_BOXPRO-77-211-1.2.2-ripples.bin`.
* Git: `airyfirm-v0.5` (`08709a9`) ve `airyfirm-v0.5-docs` (`1ae1e5b`)
  etiketleri yerelde duruyor. V0.6 commit'leri bunların üzerine eklendi, geçmiş
  silinmedi.
* Eski bir firmware `[airy]` bölümünü yok sayar. Ripples, bilinmeyen INI
  bölümlerini okumaz. Bu yüzden ayar dosyasını temizlemeden geri dönmek
  güvenlidir. Bu bir kaynak kod incelemesine dayanır; **cihazda doğrulanmadı**.

## Herhangi bir donanım aşamasından önce (yalnızca kullanıcı ayrıca yetki verirse)

1. Resmî HDZero/Ripples kurtarma ortamını ve ilgili belgeleri hazır bulundur.
2. `setting.ini` dosyasını ve SD karttaki kayıtları yedekle.
3. `.bin` dosyasının SHA-256 değerini `SHA256SUMS.txt` ile karşılaştır.
4. Testi masa başında, pervanesiz, sabit güçle ve havalandırma altında yap.
   Önce canlı videonun temiz geldiğini doğrula.
5. Herhangi bir anormallikte deneyi durdur ve üreticinin belgelediği kurtarma
   yolunu kullan.
