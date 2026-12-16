# V4 canlı RX Mbps araştırması — 15 Aralık 2026

kestrel-gnd radio/ar8030_link_stats.cpp update_stats(frame_size) doğrudan radyo video frame byte sayısı topluyor, geçen monotonic zamana bölüp model_.video_bandwidth değerine dönüştürüyor. BB_GET_MCS.throughput teorik RX link kapasitesi; iki değer ayrı. Bu AR8030 API HDZero DM5680'e ait değil.

BoxPro DM5680 UART akışında RSSI, DLQ, validity, status, VTX bilgisi var; video payload frame_size/byte counter yok. FPGA register RTL/haritası yok. Softwinner VI GetFrame tüketici API'si; güvenli pasif FPS veya payload sayacı olduğu kanıtlanmadı. DVR encoder byte sayısı, VI raw piksel hesabı, RF PHY kapasitesi canlı video payload yerine kullanılamaz. Bu yüzden VIDEO RX N/A ve LINK CAP N/A; V3 LIVE RX Mbps de N/A. 1/5 s ortalama, peak ve grafik ölçülmediği için eklenmedi.

Gelecekte doğrulanmış monoton transport byte counter olursa Mbps=8*delta_bytes/(delta_ms*1000), receiver diversity tekrar sayımı, sayaç wrap/reset ve staleness ele alınmalı. VI timestamp ayrı bulunursa VI FPS/RAW throughput kendi adıyla gösterilmeli. Bilinmeyen FPGA register yazımı yapılmadı.
