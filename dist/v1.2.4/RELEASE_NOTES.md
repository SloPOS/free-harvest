# Free Harvest v1.2.4

**Fixes the "this run" graph and the frame log, which could stop recording for
good.** If your graph is empty or keeps disappearing, this is the update to get.

**Download your log before updating if you want all of it.** An older, larger
log is trimmed the first time this version starts.

## What went wrong

The adapter's storage could jam while nearly half of it was still free. From
then on every write failed, across restarts, until the log was cleared. The
graph lived only in memory, so the next restart wiped it. Reading still worked,
so nothing looked broken.

This was not new in v1.2.3. The storage code had not changed since v1.2.0.

Two things in the ESP32's file system (SPIFFS) combined:

- It needs free space to tidy up after rewrites. A nearly full log, next to a
  graph file rewritten every 30 seconds, left it none.
- Some failed writes leave a file handle open. After about a dozen, no file on
  the storage can be opened until it is mounted again.

## What changed

- **The frame log uses at most half the storage**, down from about 95%, so it
  holds roughly half as much history.
- **A jam now clears itself.** A write that fails is retried after deleting the
  oldest part of the log, and then after remounting the storage. The logbook's
  writes are covered too.
- **The graph is saved every 5 minutes** instead of every 30 seconds, and once
  more before an update restarts the adapter. A power cut usually costs up to 5
  minutes of it, shown as a gap. One that lands during a save can cost more.

You do not need to clear the log or format the storage. A graph that was lost
before the update cannot be brought back.

The restart that installs this update is still handled by the old version, so
the extra save before a restart starts with the update after this one.

## Installing

**Over the air** — Settings → Firmware update, upload `hr_wifi_adapter.bin`.
If a PIN is set you are asked for it before the upload starts. The adapter
restarts, so wait until a running batch has finished.

**First-time flash over USB** — all four files. Omitting `ota_data_initial.bin`
boots the old image and looks exactly like a failed flash.

| file | offset |
|---|---|
| `bootloader.bin` | `0x0` |
| `partition-table.bin` | `0x8000` |
| `ota_data_initial.bin` | `0xf000` |
| `hr_wifi_adapter.bin` | `0x20000` |

## What has and has not been tested

**Verified:** 19 host test suites, about 10,800 checks; an `esp32s3` build with
zero warnings (36% of the app partition free); and the same partition layout as
1.2.3.

**Simulated on a PC:** the adapter's own storage code, old and new, run on
ESP-IDF's SPIFFS sources. The old code jammed and never recovered. Started from
that jammed storage, the new code wrote every log line and saved every graph in
four runs of 6 to 8 simulated days, two of them with power cuts. Old parts of the
log were deleted along the way, as designed.

**Not yet:** this build on a real adapter or dryer, including how long a
recovery takes on real flash.
