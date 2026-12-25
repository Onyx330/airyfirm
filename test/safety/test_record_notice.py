#!/usr/bin/env python3
"""The Record Option page offers only what this hardware records.

Until V4 Hardware Fix it had a row "AIRY Rec Mode" whose "No OSD" and "Dual DVR"
answered "Unavailable" (BUG-12). Clean video is the original "Record OSD: No"; a
second recording at the same time has no video input of its own."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
page = (ROOT / "src/ui/page_record.c").read_text()
for word in ("Unavailable", "Dual DVR", "AIRY Rec Mode", "airyfirm_mode"):
    assert word not in page, word
assert '_lang("Record OSD"), _lang("Yes"), _lang("No")' in page
assert "One recording at a time" in page
# A stored mode of an older version cannot bring one of them back.
settings = (ROOT / "src/core/settings.c").read_text()
assert re.search(r"\(void\)airyfirm_mode;\s*g_setting\.record\.airyfirm_mode = AIRYFIRM_RECORD_WITH_OSD;", settings)
print("Record Option offers only what works: PASS")
