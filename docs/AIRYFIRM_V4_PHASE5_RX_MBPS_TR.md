# Canlı HDZero RX Mbps araştırması — Faz 5 (19 Aralık 2026)

## Sonuç: REAL RX MBPS: NOT FOUND

Goggle yazılımının erişebildiği, anlamı bilinen hiçbir arayüzde alınan video
verisinin byte, paket veya bit sayacı yok. Canopy `Mbps N/A` gösterir;
`~25Mbps` ve onu üreten `airy_est_mbps10()` kaldırıldı.

Bu sonuç "çipin içinde böyle bir sayaç kesinlikle yok" demek **değildir**:
DM5680'in yazmaç haritası ve FPGA'nın RTL'i/haritası açık değil. "Okunabilir
ve anlamı doğrulanmış bir sayaç bulunamadı" demektir.

## İncelenen yollar ve kanıt

| Yol | Kaynak | Ne taşıyor | Sayaç |
|---|---|---|---|
| DM5680 → V536 UART | `src/driver/dm5680.c`, `uart_parse()` | 0x01 sürüm, 0x11 geçerli, 0x12 RSSI×2 + DLQ + durum, 0x14 VTX bilgisi, 0x15 OSD, 0x19 tek yazmaç, 0x20 düğme. Tanınan komutların tamamı bu | Yok |
| DM5680 genel yazmaç okuma (0x19) | `DM5680_ReadReg(page, addr)`; tek kullanan `src/ui/page_version.c` (`/tmp/rd_reg` geliştirici yolu) | İstenen sayfa/adresten **1 byte** | Harita yok. Adresin anlamı, boyutu ve okuma yan etkisi bilinmiyor; denenmedi |
| DLQ (0x12) | `dm5680.h`: "0-8, 0=worst, 8=best" | Kalite kademesi | Hız değil |
| `link_quality` | `msp_displayport.c`, `lqDetect()` / `lqStatistics()` | VTX'in 8 Hz yapılandırma paketindeki sayaçtan kaçan paket | Video değil, OSD yan kanalı |
| OSD paketleri | `recive_one_frame()`; VTX tarafında `DP_tx_task()` | OSD satırları ve yapılandırma | Byte'ları video değil |
| FPGA I2C okumaları | `0x11` gecikme kilidi (`Get_VideoLatancy_status`), `0x12/0x13` voltaj ADC (`mcp3021.c`), `0x18/0x19` (`Get_HAN_status`), `0x1B` DDR kalibrasyonu (`self_test.c`), `0x84` OSD, `0x8D`, `0x98-0x9F` DM6302 SPI verisi, `0xFF` sürüm | Kaynaktaki bütün FPGA okumaları | Yok |
| DM6302 alıcısı | `dm6302.c`, `SPI_Read()` | RF kalibrasyonu (DC ofset) ve efuse. Her okuma FPGA 0x90-0x92'ye **yazar** | Yok; okuma yan etkisiz değil |
| Kernel sürücüsü | `mkapp/app/ko/hdzero.ko` (disassembly) | BT.1120 "sensör": sabit boyut tablosu (1280×720@60, 1920×1080@30). `sensor_ioctl` üç komut tanıyor; veri döndüren tek komut pencere boyutu kopyalıyor | Yok |
| V536 VI | `mpi_vi.h`, `vi2venc.c` | FPGA'nın **çözülmüş** piksel akışı | Ham piksel bant genişliği; RF verisi değil (kullanımı yasak) |
| Resmî goggle kaynağı | `hd-zero/hdzero-goggle` `b084683` | `kbps` yalnızca DVR `venc` ayarında | Yok |
| HDZero VTX kaynağı | `hd-zero/hdzero-vtx` `ddb7c35`: `dm6300b.c`, `hardware.c`, `msp_displayport.c` | Yalnızca bant genişliği seçimi (`BW_27M` / `BW_17M`). Yapılandırma paketi (`get_tx_data_5680`) kamera modu, FC tipi, LQ sayacı, sıcaklık, font, kilit, oran, sürüm taşıyor | Gönderilen byte sayısı veya hız yok |

`BW_27M` / `BW_17M` RF kanal genişliğidir, Mbps değildir. Ekranda hız olarak
kullanılmadı.

## Neden prototip okuyucu yazılmadı

Okunacak, anlamı bilinen bir sayaç yok. 0x19 ile adres taramak, yan etkisi
bilinmeyen yazmaçlara körlemesine erişim olurdu. Var olmayan bir sayaç için
okuyucu ve sentetik test, ölçüm varmış izlenimi verirdi.

## Okunamayan belgeler

FCC'deki DVM-DM5680 / HDZero modül PDF'leri (fccid.io, fcc.report) otomatik
erişimi 403 ile reddetti. İçerikleri bu sonuca **dahil değil**.

## Ne bulunursa yapılabilir

Üreticiden (Divimath / HDZero) DM5680 için: monoton bir alınan-veri sayacının
sayfa/adresi, birimi (byte, sembol, paket), bit genişliği, okuma yan etkisi, ve
iki alıcının (çeşitleme) aynı veriyi iki kez sayıp saymadığı. O zaman
`Mbps = 8 × Δbyte / Δt`, wrap/reset ve bayatlama korumasıyla yazılabilir.
