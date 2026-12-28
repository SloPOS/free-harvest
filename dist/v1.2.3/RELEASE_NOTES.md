# Free Harvest v1.2.3

**Newer dryer firmware is recognised by itself, the page loads faster and can
be opened like an app, and recipes can be loaded over MQTT.**

Everything in this release was contributed by **ilikehamradio** (PRs #12, #14,
#15, #16 and #17). Thank you.

## Dryer firmware 6.3.667160

A dryer on `6.3.667160` needs the same encoded handshake as `6.0.644170`, but
the adapter only recognised that one exact version. The link came up and the
dashboard stayed empty until the handshake was switched on by hand.

The adapter now goes by the build number: `644170` or later gets the encoded
handshake automatically. A setting you chose by hand is still never overridden,
and `641041` is still treated as plaintext.

Only `644170` and `667160` are known to need this. Applying it to every later
build is an assumption. If a newer dryer goes quiet, the switch is in
Settings → Debug.

## The web page

- **Faster to load.** The page is sent compressed: about 52 KB instead of
  168 KB. If you fetch it from a shell, use `curl --compressed`.
- **Open it like an app.** Add it to your home screen or desktop and it opens in
  its own window. The README has the steps for each platform. Android Chrome only
  makes a shortcut, because it installs apps from HTTPS pages only.
- **A tab icon**, the leaf from the page header.

## Raw commands, over MQTT and `/api/cmd`

- **Text in double quotes stays in one piece**, commas included. It used to be
  split at every comma and then refused.
- **Candy and custom recipes can be loaded**, with `SENDCANDY` and
  `SENDCUSTOM`. The adapter reads the recipe, applies the recipe editor's name
  and range checks, and rebuilds it with the editor's own code, so the dryer gets
  the same frame either way. The README has the format.
- **This only loads a recipe. It cannot start a batch.** A recipe with the start
  flag set is refused; start from the recipe screen.
- **Batch names with a comma are refused**, with a message saying so. The dryer
  keeps names in comma-separated records, and nobody has captured how the genuine
  app sends one (#13).

As before, commands that change the dryer need control switched on in Settings.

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

**Verified:** 18 host test suites, about 10,600 checks; an `esp32s3` build with
zero warnings (36% of the app partition free); the same partition layout as
1.2.2; and the compressed page driven in a browser against a stand-in for the
adapter, including the icons, the app manifest, and the batch-name check in both
places a name can be typed.

**Reported by ilikehamradio on a real dryer:** `6.3.667160` connects and shows
Ready with every encoded frame decoded, and the compressed page loads correctly.
Those tests used their own builds, not this one.

**Not yet:**

- This exact build on any dryer.
- The automatic handshake switch on a live `6.3.667160` machine. That adapter
  already had it switched on by hand.
- A batch running on `6.3.667160`. It has only been seen idle.
- Loading a recipe over MQTT or `/api/cmd` on a real dryer.
- Adding the page to an actual phone or desktop.
