# Changelog

## v1.2.4

**The "this run" graph and the frame log no longer stop recording.** The
adapter's storage could jam for good while nearly half of it was still free:
every write failed, across restarts, until the log was cleared. The graph then
lived only in memory and was lost at the next restart. This was not new in
v1.2.3; the storage code had not changed since v1.2.0.

- The frame log now keeps to half the partition instead of nearly all of it.
  **An older, larger log is trimmed at the first start, so download it first if
  you want all of it.**
- A write that fails is retried after giving up the oldest part of the log, and
  then after remounting the storage. The logbook is covered too.
- The graph is saved every 5 minutes instead of every 30 seconds, and once more
  before an update restarts the adapter. A power cut can cost its last few
  minutes, which show as a gap.

## v1.2.3

**Newer encoded dryers are recognised by build number.** `6.3.667160` needs the
handshake `6.0.644170` does, but detection matched that one version exactly.
Build 644170 and later now switch by themselves.

**The web page is sent gzipped, has a tab icon, and can be added as an app.**

**Raw commands keep quoted text whole, and can load recipes.** The MQTT `cmd`
topic and `/api/cmd` split their arguments on every comma, quotes or not, so a
quoted field such as `"a, b"` came apart and the frame was refused. A
field in double quotes is now sent as one field. `SENDCANDY` and `SENDCUSTOM`
sent this way are read back and rebuilt by the recipe editor's own builder, so
the dryer gets the same frame the editor sends. A recipe with the start flag
set is refused there: start a batch from the recipe screen. The frames are
byte-identical to the editor's, but this path is untested on a real dryer.
Batch names with a comma are refused, quoted or not, with a message saying so:
the name command has never been captured from the genuine app, and the dryer
keeps names in comma-separated records.

## v1.0.3

**The adapter now introduces itself to the dryer.** Until this release it
initiated nothing at all - it only ever answered.

A user reported that their dryer talked only while the Wi-Fi settings screen was
open, and even then sent nothing but `REQINFO` on a two-second loop. Their
network appeared correctly on that screen, so the link itself was fine; the
dryer simply never progressed to sending telemetry.

The genuine adapter opens a connection like this, captured over USB:

    STATE 2 0
    UNIQUE      -> dryer answers UID
    FDNAME      -> dryer answers SNM
    REQCFG      -> dryer answers CFG

then emits `STATE` roughly every 15 seconds. We did none of it. One dryer
firmware streams telemetry regardless and hid the gap for months; another waits
to be introduced to.

**If your dryer connects but only ever sends REQINFO, this is the fix to try.**

### Side effect: the dryer's identity is now known

Because nothing ever sent `UNIQUE` or `FDNAME`, `/api/state` has reported an
empty `serial` and `uid` for the entire life of this project. They are populated
now - the machine name and its unique ID - which also gives the logbook a real
machine identity to work with later.

Every verb in the opening exchange is a read or a status report. None changes
machine state.


## v1.0.2

**Four routes were silently dead in 1.0.0 and 1.0.1**, including the captive
portal endpoints a phone uses to find the setup hotspot.

`max_uri_handlers` was 32 against 37 registered routes. Handlers past the limit
fail to register, and whichever happen to be last simply 404 forever:

    /img/*                 dashboard images
    /generate_204          Android captive-portal probe
    /hotspot-detect.html   Apple captive-portal probe
    /connecttest.txt       Windows captive-portal probe

**If first-time Wi-Fi setup would not open the sign-in page on your phone, this
is the fix.**

This is the second time this limit has been overrun, and both times the only
evidence was a single warning buried in the boot log. So the limit is now 64,
and more importantly `reg()` checks the result and logs `ROUTE LOST` at ERROR
with the route's name. A route that fails to register is a broken build, not
something to mention in passing.


## v1.0.1

Two fixes, both found by users rather than by us.

### Dryers that never sent telemetry

A user on a slightly different firmware version saw the adapter receive 1,300+
frames without a single one being useful - every one was `REQINFO`, repeated
every two seconds forever, and `trend pts=0` throughout.

We were answering `REQINFO` with `GOTIT`, using a payload the source itself
described as UNVERIFIED. The genuine adapter answers with **`WIFIINFO`** - our
own USB capture shows it plainly:

    ->  REQINFO,
    <-  WIFIINFO 2 0 "" 1 HR_aabbccddeeff 0 0 7

`GOTIT` is in fact the DRYER's acknowledgement of a `CLICK`, so we were
answering a question with someone else's answer. One firmware tolerated it and
sent telemetry anyway; another waited for a reply it recognised, indefinitely.

The adapter now reports its real link state, signal strength, SSID and AP name.
A test pins the frame to the captured bytes so this cannot regress quietly.

**If your dryer connects but never shows readings, this is the fix.**

### Personal data removed from the repository

Simulator transcripts containing a dryer serial number and a home network name
had been committed. They are untracked now and the ignore rules cover the
`tools/` copies that the earlier rule missed. Real identifiers in source
comments, tools and notes are replaced with obvious stand-ins.

**Note that git history still contains them.** Untracking removes a file from
future commits, not from the past. A history rewrite is required before this
repository is made public - see the README.


## v1.0.0

The adapter now **remembers** what it did, and can be locked down.

### Batch logbook

Every completed run is recorded on the adapter: name, date, duration, coldest
temperature, deepest vacuum, how long the pump took to pull down, and how much
extra drying was needed. Downloadable as CSV.

It stores extremes rather than last readings, because "how cold did it actually
get" is the question worth answering. Runs ended early or interrupted by a power
cut are recorded too and flagged as such - a batch that died at hour 18 is worth
knowing about when tuning a recipe.

Storage is append-only CSV in two rotating segments. The trend file uses a
whole-file rewrite and that partition has already corrupted once; a torn append
costs one record where a torn rewrite costs everything. Each line carries a
checksum, and a line that fails it is skipped rather than parsed into a
plausible-looking wrong batch.

### The adapter learns the date

It has no clock and deliberately does not use SNTP, so it takes the time from
your browser when you open the app - the same arrangement `SETDATE` already uses
for the dryer. Nothing phones home, and isolated networks still work. Records
written before that ever happens say "date not recorded" rather than claiming
1970.

### Control PIN

Optional, and gates every endpoint that can change the machine - control,
recipes, raw commands, firmware updates. Monitoring stays completely open. Five
wrong attempts lock control for a minute.

Not a login system, and the UI says so. The threat it addresses is a housemate
tapping Start, not a determined attacker. **There is no recovery** - a forgotten
PIN means reflashing.

### Storage recovery

`POST /api/storage/format`, and a button in Settings. SPIFFS can reach a state
where it reports free space and refuses every write while reads keep working -
which this device did, silently, during testing. Without a way back, a device in
that state never records anything again and looks fine doing it.

### Fixed

- **SPIFFS descriptors** raised from 6 to 12. The logbook's streaming reader
  holds one for a whole response, and two browsers plus the frame writer
  exhausted the pool - surfacing as EIO on the trend save.
- **Request fan-out** on page load reduced. Logbook and PIN data now load when
  Settings is opened rather than on every dashboard poll; the extra requests
  were enough to lock a second device out.
- **Unnamed batch records.** The name field was designed and nothing filled it.

### Known gaps

Alerts and a learning time estimator are specified in
`docs/superpowers/specs/` but deferred to 1.1. The estimator cannot honestly be
validated without a body of real batches, which the logbook has only just
started collecting.

`reset_reason` still reports `panic` after an OTA reboot where a clean restart
should say `sw`. The image boots correctly and the filesystem is unmounted
first, but the cause is unfound.


## v0.3.9

UI corrections found by photographing the app for the README, plus new
documentation.

### Fixed: unthemed inputs

The batch name and notes fields rendered as white boxes on the dark theme. Form
styling was scoped to `.field`, and the recipe fields use `.rcpfield`, so they
inherited the browser default and nothing else. Only obvious once someone
looked at a screenshot.

### Fixed: two strings that contradicted the app

With control enabled, the idle screen still said *"Press START on the dryer when
you're ready"* while offering a Start button, and the guidance card tagged every
action `on dryer` directly beneath a Controls card offering the same button.
Both now reflect whether control is switched on.

### Added: screenshot tooling

`tools/shotserver.py` serves the real `main/www/index.html` against canned API
responses, and `tools/shots.sh` captures the set headlessly. The Candy editor
needs STAT type 43 and the Custom editor type 31, so photographing them
otherwise means driving a real freeze dryer between screens for documentation -
a poor reason to press buttons on someone's machine.

The UI itself is unmodified, so the screenshots are photographs of the shipped
interface rather than mock-ups of it.


## v0.3.8

Setup panel appears only when the dryer is on a configuration screen.

### One family at a time, chosen by the machine

The Candy/Custom selector is gone and the panel stays hidden until the dryer is
actually on a configuration screen - reached with Candy Setup or Custom Setup
from the home screen, exactly as on the panel itself. Screen 43 shows the Candy
editor, screen 31 the Custom one, and never both.

The machine already has a Candy/Custom selector. A second one in the app could
disagree with it, and then the panel would be editing a recipe family the dryer
is not showing.

Leaving a configuration screen also clears the edit buffer, so returning to one
reseeds from the machine rather than restoring someone's abandoned edits.

### Added: a way back

The panel now carries **Back to home screen**, which sends the Cancel button
for whichever configuration screen is showing - button 18 on Candy, 26 on
Custom.

This closes a gap introduced in v0.3.7: the mirrored button list hides itself
while the panel is up, so Cancel was not reachable from anywhere. The only ways
off a configuration screen were starting a batch or walking to the machine.


## v0.3.7

The batch setup panel: configure and start a batch entirely from the app.

### Candy and Custom setup screens, replicated

A **Batch setup** card on the dashboard mirrors the dryer's own Candy and
Custom configuration screens, with sliders for every setting we have decoded.
Cooling runs -50..0 F, heating 70..150 F.

A value already outside those limits **widens its own slider** rather than
being clamped into range. Silently pulling a number nobody touched to the
nearest limit is worse than showing an unusual one - and this is not
hypothetical: a captured Candy recipe carried a prewarm temperature of 175.

Values are seeded from the machine when it is already showing the matching
screen, so the panel edits what is genuinely loaded rather than a remembered
default. "Skip prewarm" is presented as a toggle although the wire has no such
flag - it is prewarm time set to zero, and re-enabling restores the default
rather than leaving an enabled prewarm of zero minutes.

### Submit, then Start

Editing a control changes nothing on the machine. **Submit** sends the whole
recipe; only then does **Start** unlock. Change anything afterwards and Start
greys out again until the new values are submitted.

So the dryer is never holding a half-finished set of edits, and Start always
runs settings that were explicitly confirmed. With nothing changed, Submit is
the greyed-out one and Start simply runs what the machine already holds.

Batch names are checked as you type. The dryer matches verbs by substring and
tests `ADD`, `DIR`, `DEL` and others before `SENDCANDY`, so `ADDED SUGAR` would
be routed to a different command. The warning names the offending word and
points out that lower case is fine.

### Also

- `/api/state` exposes the raw `last_stat` frame, which is what lets the editor
  read live recipe values off the configuration screens.
- `/api/recipes/apply` sends explicit values without saving them as a recipe.
- The mirrored on-screen button list hides itself on screens 43 and 31, since
  the setup panel replaces it there. Every other screen still shows its
  buttons.

### Known issues

Unchanged from v0.3.6: `reset_reason` reports `panic` after an OTA reboot, and
`SENDCANDY`/`SENDCUSTOM` through `/api/cmd` or MQTT are still built by the
generic field builder and would be malformed.


## v0.3.6

Remote control, recipes, and a security fix. **Update over Wi-Fi.**

### Security: CLICK was reachable from the web UI

`CLICK` sat in the SAFE allow-list annotated "benign local effects (no state
change)". It is the opposite — it is the dryer's control verb, and

```
POST /api/cmd  verb=CLICK&args=1,10,54779,175300
```

from the raw-command box would have started a 24-hour cycle. `SETSN` and
`FDRENAME` were likewise sendable over MQTT while sitting on our own
"never probe" list. All three are now refused, and the tests assert it by
exercising the call the UI would really have made rather than merely checking a
classification.

Anyone running v0.3.5 or earlier on an untrusted network should update.

### New: remote control

The dashboard can now drive the dryer, **off by default** behind a switch in
Settings → Remote control.

Twelve actions across seven screens, every one captured from the genuine app.
The browser never names a button number: it posts an action name plus the
screen it believed it was showing, and the firmware refuses if telemetry
disagrees. That matters because button numbers are screen-relative — End Batch
is button 4 on Freezing and button 1 on Drying — so a stale view does not
mis-fire, it presses something else entirely.

Screens whose buttons have never been captured offer nothing at all rather than
guesses. Anything that starts, ends or skips part of a cycle asks first, and
names the cost: "You will lose 18h 04m of progress on this batch."

The settings/diagnostics button is deliberately **not** offered. It stops the
dryer servicing USB — telemetry went silent for 147 seconds in testing and only
returned when the panel was dismissed by hand. It is the one control that
destroys the channel it was sent over, and no confirmation dialog makes
"someone must now walk to the machine" acceptable.

### New: recipes

Save, recall and send Candy and Custom recipes, stored on the adapter so they
survive reboots and read the same from every device. Each carries a name, free
notes, and a run count.

Sending with Start begins a batch immediately.

The adapter also **learns**: if drying had to be extended, it counts the
extensions and offers to add that time to the recipe. It detects this from the
screen returning from Complete to Drying, so it works when the button is
pressed by hand on the panel — which is how it usually happens.

Recipe names are validated against the protocol. The dryer matches verbs by
substring over the whole line and checks `ADD`, `DIR`, `DEL` and others
*before* `SENDCANDY`, so a recipe called `ADDED SUGAR` or `RED DIRT` would be
routed to a different command. Those names are refused. Lowercase is safe and
accepted — the dryer's compare is case-sensitive.

### Fixed: five HTTP routes silently failed to register

`max_uri_handlers` was 20 against 25 routes. Handlers past the limit failed at
boot with only a log warning, and whichever fell off the end simply returned
404.

### Fixed: capture downloads returned an empty file

`stat()` reported 26,359 bytes on a log whose first read returned nothing —
SPIFFS metadata and data disagreeing on a partition mounted with
`format_if_mount_failed`, which is how a 270 KB capture silently became 26 KB.
The OTA reboot never unmounted the filesystem; it now does. The download no
longer trusts `stat()` either: a file that reads empty falls back to the RAM
ring and says so, instead of serving a successful download of nothing.

### Also

- `/api/state` reports `uptime_s` and `reset_reason`, so a restart is a reading
  rather than something you notice by catching a counter going backwards.
- `/api/state` carries the actions valid on the current screen, so the UI
  renders from the machine rather than a hardcoded list.

### Known issues

- `reset_reason` reports `panic` after an OTA reboot where a clean restart
  should report `sw`. The new image boots and runs correctly and the clean
  unmount protects the filesystem, but the cause is unfound.
- `SENDCANDY`/`SENDCUSTOM` sent through `/api/cmd` or MQTT are still built by
  the generic field builder and would be malformed. The recipe endpoints build
  them correctly; the raw paths do not.


## v0.3.5

Point fix on top of v0.3.4. **Update over Wi-Fi — no cable needed** (assuming
v0.3.4 is already installed, which is what put the bootloader in place).

### Fixed: web UI unreachable from a phone

Connecting from a mobile browser could fail with nothing in the UI and this in
the device log:

```
W httpd: httpd_server: error accepting new connection
E httpd: httpd_accept_conn: error in accept (23)
```

errno 23 is `ENFILE`, "too many open files in system" — the lwIP descriptor
table was exhausted, so `accept()` had no fd to give an incoming connection.

`esp_http_server` requires `max_open_sockets + 3 <= CONFIG_LWIP_MAX_SOCKETS`.
We ran `max_open_sockets = 7` against the IDF default of 10, so **7 + 3 = 10 of
10 — the web server claimed the entire socket table.** That configuration is
legal and the server starts normally, but once seven clients are connected there
is no spare descriptor, and `accept()` fails with `ENFILE` *before*
`lru_purge_enable` can reclaim a slot.

**Why it looked mobile-specific.** The page runs six poll timers — frames,
state, verbs, MQTT, capture, trend. On a desktop LAN each request completes long
before the next tick. On a phone the higher latency lets them overlap, so the
browser opens extra parallel connections and saturates all seven slots. Same
firmware, same network; only the round-trip time differs.

Two changes, one per half of the cause:

- `CONFIG_LWIP_MAX_SOCKETS` 10 → 16, leaving six spare descriptors for
  `accept()`, MQTT, DNS and the captive-portal responder. A `_Static_assert`
  now encodes the invariant *including* the spare capacity, so a future config
  change becomes a build failure with an explanation rather than an errno in the
  field.
- The web UI no longer starts a poll while its own previous request is still in
  flight, so requests cannot stack up on a slow link.

This is **not** the `/api/trend` socket leak fixed in v0.3.4 (unchecked chunk
sends leaving responses unterminated). They are two independent socket faults
with the same symptom, which is why v0.3.4 did not resolve this one.

v0.3.4 remains usable for a single client and is not withdrawn.

## v0.3.4

The first release after v0.2. **v0.3, v0.3.1, v0.3.2 and v0.3.3 were withdrawn**
— see [Withdrawn versions](#withdrawn-versions) below. If you are on v0.2, this
is your upgrade. If you somehow installed any 0.3.x, upgrade immediately: they
crash on every frame the dryer sends.

### Requires one USB flash

Rollback protection is enforced by the **bootloader**, and OTA never rewrites the
bootloader. So `bootloader.bin` has to be written at `0x0` once, over USB. Every
update after this one can go over Wi-Fi.

```
0x0     bootloader.bin          <-- the one that matters this time
0x8000  partition-table.bin
0xf000  ota_data_initial.bin
0x20000 hr_wifi_adapter.bin
```

All four regions are required. Omitting `ota_data_initial.bin` leaves otadata
pointing at the previous slot, so the bootloader silently boots the *old*
firmware. Confirm **Settings → About** reads `0.3.4` afterwards.

### Fixed: the adapter crashed on every frame the dryer sent

This is the headline fix and the reason 0.3–0.3.3 were withdrawn.

`hr_capture_append()` writes each frame to the flash capture log with
`fopen`/`fprintf`/`fclose`, and the frame observer runs **inside the USB CDC RX
callback** — on the TinyUSB task, whose stack defaulted to 4096 bytes. VFS plus
newlib file I/O needs far more than that, so **the first inbound frame overflowed
the stack and panicked the chip.** It rebooted and re-enumerated fast enough to
look continuously healthy.

Every symptom pointed the wrong way: the adapter appeared enumerated and idle,
and the byte counter read zero *because it reset along with the chip*. It looked
exactly like a dryer that had stopped talking.

Fix: `CONFIG_TINYUSB_TASK_STACK_SIZE` 4096 → 8192.

Found by bisecting v0.2..HEAD using OTA plus `tools/probe_adapter.py` as the
test, then toggling a single line:

| build | result |
|---|---|
| v0.2 | `GOTIT` — works |
| `9ca8b0c` (first commit after v0.2) | dead |
| `9ca8b0c` minus `hr_capture_init()` | `GOTIT` — works |
| with the larger TinyUSB stack | `GOTIT` — works |

Confirmed directly: probing the device made its uptime jump 30,459 ms →
10,466 ms. It was rebooting on every received byte.

### New: temperature trend graph

The dashboard now charts the current run. Hand-rolled inline SVG — no charting
library, because the page is served by the adapter itself with no route to the
internet.

`hr_trend` (portable, host-tested) buckets readings into fixed 30-second slots
and keeps the **median** of each: a median discards a lone outlier outright,
where a mean blends it in. Frames arrive irregularly — roughly every 15 s when
idle, with 76-second gaps observed mid-run — so they cannot feed a
fixed-interval chart directly. Gaps become gaps in the line rather than
interpolated guesses.

**Smoothing that adapts to temperature.** The dryer reports whole degrees
Fahrenheit, and cooling is exponential, so as the chamber nears its target the
true rate of change falls below 1 °F per bucket and the reading *must* alternate
between adjacent integers — there is no third value available to it. That is why
the flapping gets worse the colder it gets. The deadband therefore widens as
temperature falls (±0.5 °F above freezing → ±2 °F at −20 °F), with hysteresis
requiring 2–6 consecutive same-direction buckets before the line moves.

Raw is drawn faintly beneath the smoothed line. Without seeing the noise it
removes, you cannot tell whether smoothing is helping or lying to you.

Verified live mid-freeze at −8 °F: raw `-8,-8,-9,-9,-9,-8`, smoothed line flat.

Known limitation: the series lives in RAM, so a reboot loses the current run's
graph. Persisting it requires moving flash writes onto a worker queue first, so
that no flash I/O ever lands on the USB RX path again.

### New: OTA you can rely on

**A bad update now reverts itself.** Every OTA image boots on trial and is kept
only once the adapter is genuinely *reachable* — Wi-Fi joined, or the setup AP
up — otherwise it rolls back after 120 seconds.

Reachability is deliberately the test rather than "working correctly". A build
that cannot decode a single dryer frame is still keepable, because you can reach
it to upload another. A build that cannot get on the network is not. Failing to
see the dryer is explicitly **not** a rollback trigger — the dryer may simply be
unplugged, and reverting good firmware over that would be worse.

Three fixes to the upload path, each independently able to fail a transfer:

- **HTTP server stack too small.** The OTA handler puts a 1 KB receive buffer on
  it and then calls through `esp_ota_write()` into the SPI flash driver. An
  overflow looked exactly like a failed upload with nothing logged. 4096 → 8192.
- **Wi-Fi power save was on.** The adapter is mains-powered from the dryer's USB
  port, so parking the radio between beacons bought nothing and added
  multi-second stalls to a 1.3 MB push. Now disabled; the web UI is more
  responsive too.
- **The UI fought its own upload.** The server handles everything from a single
  worker, which the upload blocks for the whole transfer, while five poll timers
  kept queueing requests and filling the socket table — and `lru_purge` would
  then close a socket to make room, potentially the upload's own. Polling now
  pauses for the duration.

Failures report where they died (`OTA stalled after N of M bytes`) instead of
just "rejected", and a vanished client times out after ~2.5 minutes rather than
hanging forever.

OTA was exercised roughly a dozen times during development without a failure.

### New: USB link diagnostics

**Settings → Debug & advanced → USB link to dryer** reports USB-level counters
measured *before* any protocol decoding, and states the conclusion they support.
They separate three faults that look identical on the dashboard: never
enumerated (cable/port/power), enumerated but silent, and bytes arriving that we
fail to parse.

This lives in the web UI deliberately. **The serial console cannot reach the
adapter while it is plugged into the dryer**, which is why diagnosing the crash
by console was hopeless — every log cut off within seconds of boot, long before
the dryer's ~15 s idle interval had elapsed once.

Also added: `tud_mount_cb`/`umount`/`suspend`/`resume` hooks, a raw pre-parser
byte counter, `SET_LINE_CODING` logging (which identifies *which* host is on the
wire), and a 10-second heartbeat. Previously the main loop was silent unless the
link state changed, so a short console capture was indistinguishable from a dead
adapter.

### New: Reconnect USB

**Settings → Debug & advanced → Reconnect USB** forces a detach/re-attach
(`tud_disconnect()`, 1.5 s, `tud_connect()`) without rebooting, then watches for
90 seconds and reports whether bytes started flowing. Safe mid-batch: the adapter
is a passive monitor — the protocol exposes no cycle control at all — and the
dryer sees the same detach/attach it gets on every OTA reboot.

### New: `tools/probe_adapter.py`

Plug the adapter's native USB socket into a PC and the PC plays the dryer's role:
it opens the CDC port and sends `REQINFO`, which the adapter must answer with
`GOTIT`. That exercises enumeration, the CDC pipe, reassembly, parsing and
transmit end to end, **with no dryer attached**. It reproduces USB faults in
seconds and is what made the bisection above possible.

### Also in this release

- **Full cycle decoded** from a 22-hour capture: type 4 Freezing → 5 Drying →
  6 Final dry → 7 Complete/vent → 1 Idle. Type 7 is the end-of-cycle marker; the
  vacuum release from ~206 µm to atmosphere is unmistakable.
- **Vacuum is microns (mTorr), not Torr** — proven by the dryer's own firmware
  string `HighmTorr`. Added torr/bar/atm/pascal conversions and contextual
  comparisons. Readings of exactly `10000` mean "pump off" and values above it
  are the uncalibrated at-atmosphere reading; neither is now shown as a vacuum.
- **Persistent capture log** on a 3 MB SPIFFS partition. The old 64-frame RAM
  ring held only ~16 minutes, which lost a full-cycle capture.
- **Fixed: connection flapping every ~15 s while idle.** The link timeout was
  15,000 ms against real idle frame gaps of 15,020–15,041 ms, so it expired
  milliseconds before each frame arrived. Now 45,000 ms.
- **Fixed: "batch running" while idle.** The dryer's elapsed counter retains the
  previous batch's value and simply stops advancing, so `elapsed > 0` does not
  mean a batch is running. The correct test is that it is *increasing*.
- **Fixed: setup screen lockout** on the setup hotspot — no Wi-Fi form and no tab
  bar, so no route to configure anything. The tab bar is now never hidden.
- Phase artwork in the progress ring, a scrolling facts strip, and a mobile-first
  Dashboard/Settings split.

### Withdrawn versions

**v0.3, v0.3.1, v0.3.2, v0.3.3 — do not use.**

All of them contain the TinyUSB stack overflow described above, so the adapter
panics on every frame the dryer sends and never reports telemetry. v0.3.2 and
v0.3.3 were never tagged or released publicly; they existed only as local
development builds. v0.3 and v0.3.1 were published and are now marked
deprecated.

v0.3 and v0.3.1 additionally lack OTA rollback protection, so a failed update
takes remote access away permanently and can only be recovered with a USB cable.

## v0.2

Drying phase (STAT type 5), real vacuum decoding, phase-elapsed timer.

## v0.1

First release: USB CDC-ACM transport, protocol core, Wi-Fi provisioning with
captive portal, web UI, MQTT with Home Assistant discovery, OTA, safe-command
allow-list.
