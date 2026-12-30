# Recovery and rollback review

> **Historical.** This review covers an early revision without firmware. For V4 Stable, use
> [INSTALL.md](INSTALL.md), which has the install and rollback steps.


AIRYFIRM is unofficial and experimental. This revision is not device validated and has no flashable artifact. Do not install it on a working BoxPro. There is no automatic installer, `develop.sh`, OTA action or device test in this repository change.

For a future human review, first verify an independent clean video path and complete a stationary bench plan with propellers removed, stable power and ventilation, external observation and known-good official recovery media. Preserve original recordings and settings before any separately authorized hardware stage. Review the firmware binary hash and target identifier against its manifest. If validation fails, stop the experiment and use the vendor's documented recovery process; this document is not a flashing procedure.
