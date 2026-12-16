# Canlı RX bitrate araştırması — 14 Aralık 2026

Sonuç: incelenen açık kaynakta güvenilir RX byte/frame sayacı bulunamadı. UI LIVE RX Mbps=N/A gösterir. Bu sonuç donanımda böyle bir sayaç kesinlikle yok demek değildir.

DM5680 UART cevapları RSSI/DLQ/status/validity/sürüm bilgisi taşır; bunlardan saniyelik RF/payload bit sayısı türetilemez. MSP DisplayPort byte veya paket sayısı yalnızca OSD kontrol trafiğidir. FPGA register yazımları için tam bit haritası/RTL bulunmadı; deneme amaçlı register erişimi eklenmedi.

Softwinner mpi_vi.h AW_MPI_VI_GetVippAttr yapılandırma döndürür. AW_MPI_VI_GetFrame tüketici API'sidir; çalışan VI bağını değiştirmeden pasif ölçüm yaptığı kanıtlanmadı. mpi_venc.h encoder FrameRate/Query/CacheState DVR tarafıdır. DVR preset Mbps, encoded dosya boyutu/zaman, VI ham piksel bant genişliği ve RF bitrate birbirinin yerine kullanılamaz. Paketlenmiş kernel modülleri açık kaynak bir RX sayaç sözleşmesi sağlamaz.

Resmî [BoxPro kılavuzu](https://docs.hd-zero.com/box-operation) Record OSD davranışını açıklar; canlı RX byte sayacı belgesi değildir. [DVM-DM5680 eski modül belgesi](https://fccid.io/m/c23e4c3e5f8ba6568be0a2bd234dd070fa734bb2eb4a27cd1e400871c7391f3a.pdf) arayüz bilgisi sağlar, mevcut BoxPro receiver register haritasını sağlamaz. Oradaki transmitter değerleri BoxPro ölçümü gibi kullanılmadı.

Güvenilir gelecek yöntem: üreticinin anlamı tanımlı monoton payload byte sayacı bulunursa Mbps=8*delta_bytes/delta_monotonic_seconds/1e6. Wrap, reset, tekrar paketleri, iki receiver diversity çift sayımı, örnek bayatlaması ve sayacın RF mi decoded payload mı olduğu doğrulanmalı. VI frame timestamp sayacı bulunursa gerçek VI FPS ayrı adla hesaplanabilir; nominal kamera FPS'si bunun yerine kullanılamaz. Şu an bu iki ölçüm uygulanmış değildir.
