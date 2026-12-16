# Diagnostics V3 kaynak denetimi — 14 Aralık 2026

Temel commit: d07635bb5931fc8cac0f2cbe67c049d90f7ff53c. Çalışma ağacı değişikliklidir; bu kimlik tek başına yeni ikiliyi tanımlamaz. Cihazdaki sürüm doğrulanmış değildir.

| Kaynak / fonksiyon | Gerçek veri ve sınır |
|---|---|
| src/driver/dm5680.c: DM5680_get_rssi | İki receiver, her birinde iki RAW anten, DLQ ve status. RSSI/VTX CRC kabulünden sonra yayınlanır. RAW değer dBm değildir. |
| DM5680_get_vldflg/get_ver/get_vtxinfo/get_regval | Validity, sürüm ve son bildirilen ham protokol bilgisi; kendi alınma zamanları vardır. |
| src/core/msp_displayport.c: parser_config/parser_osd, seri parser | Kamera modu, aspect, font/grid, FC kimliği, VTX sıcaklık seviyesi; kabul/CRC/uzunluk reddi sayacı. Bunlar video frame/paket sayacı değildir. |
| src/core/thread.c: mevcut periyodik döngü | Mevcut sensör, fan, gerilim ve lock bilgisinin yayınlanması. Yeni I2C sorgusu yok. |
| src/core/airy_diag_overlay.c: take_snapshot | DVR/SD önbelleği, kaynak ve mevcut ayarlar. Disk taraması eklenmedi. |
| lib/softwinner/.../mpi_vi.h | VI attribute yapılandırması ve frame alma API'si; pasif gerçek FPS sayacı doğrulanamadı. |

Yeni altyapı src/core/airy_metrics.c içinde mutex korumalı snapshot, monotonic zaman, 1500 ms bayatlama ve 240 örneklik halka kullanır. UI donanım sorgulamaz. Sistem proc/sysfs okuması ayrı işçidedir. Eski Diagnostics varsayılan olarak korunur; V3 yerleşimi Save ile etkinleşir.

Riskler: fiziksel alıcı zamanlaması, FC OSD yoğunluğu, 540p90 gecikmesi ve kayıt sırasındaki CPU yükü emülatörle doğrulanamaz. No OSD/Dual build kapıları, Display_Osd, record_start, encoder/muxer değiştirilmedi. Kullanıcının Record OSD=No fiziksel testi önceki denetimden daha güçlü işlev kanıtıdır; register bit alanlarının tam belgesi yerine geçmez.
