/*
 * Persistent capture log.
 *
 * The in-RAM history ring only holds ~16 minutes of frames, which is far too
 * short to record a full freeze-drying cycle (24h+). This module appends every
 * inbound frame to a file in a dedicated SPIFFS partition so a whole cycle can
 * be downloaded afterwards - and survives reboots and power cuts.
 *
 * Format: one line per frame, "<millis>\t<frame body>\n" - the same shape the
 * existing /api/capture download produces, so tooling keeps working.
 */
#ifndef HR_CAPTURE_H
#define HR_CAPTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hr_trend.h"

/* Mount the capture partition. Safe to call once at startup. */
/*
 * Start the capture log. Returns immediately: the SPIFFS mount happens on a
 * background task after a short delay, because doing it synchronously on the
 * boot path breaks USB (see hr_capture.c for the full explanation).
 */
/*
 * Why the chip last restarted, as a short word: "poweron", "panic",
 * "brownout", "sw", ... Lives here because the capture log records it, and
 * both this and /api/state need the same answer from one place.
 */
const char *hr_reset_reason_str(void);

void hr_capture_init(void);

/* How long to wait before mounting, so USB enumeration finishes untouched. */
#define HR_CAPTURE_MOUNT_DELAY_MS 8000

/* Perform the mount synchronously. Normally only called by the mount task. */
void hr_capture_mount_now(void);

/* True when the log is mounted and writable. */
bool hr_capture_ready(void);

/*
 * Append one frame line. No-op if not ready.
 *
 * NON-BLOCKING: the line is copied onto a queue and written by a worker task.
 * This is called from the USB RX callback, and doing file I/O there is what
 * overflowed the TinyUSB task stack and panicked the chip on every frame in
 * v0.3-v0.3.3. Nothing on this path may touch flash directly, ever.
 *
 * If the queue is full the line is DROPPED rather than blocking the USB task;
 * hr_capture_dropped() reports how often, so the loss is visible instead of
 * silent.
 */
void hr_capture_append(uint32_t t_ms, const char *body);

/*
 * Record one complete ENCODED frame (the 6.0.644170 transport, see
 * hr_protocol.h) verbatim, header included:
 *
 *     <millis>\t~enc <len> )S$3...
 *
 * The "~" prefix is the log's existing marker for a line that is not a
 * plaintext frame ("~repeat", "~boot"), so tooling that splits frame bodies
 * on commas skips it. Same queue and rules as hr_capture_append().
 */
void hr_capture_enc(uint32_t t_ms, const char *frame, size_t len);

/* Frame lines discarded because the write queue was full. */
unsigned long hr_capture_dropped(void);

/* Bytes currently stored, and the partition's total capacity. */
size_t hr_capture_size(void);
size_t hr_capture_capacity(void);

/* Per-segment view, for diagnosing a download that does not match the size. */
unsigned hr_capture_seg_count(void);
unsigned hr_capture_seg_active(void);
size_t   hr_capture_seg_bytes(unsigned i);

/* Erase the log. Returns false on failure. */
bool hr_capture_clear(void);

/*
 * Open the log for reading. Returns NULL if unavailable. Caller must call
 * hr_capture_close(). Kept opaque so the HTTP layer can stream it.
 */
/*
 * Quiesce, flush and unmount before a deliberate restart, so SPIFFS is not
 * left inconsistent. Waits - bounded, well under a second - for the writer
 * and for anyone inside hr_capture_fs_enter() to finish, and leaves the
 * filesystem mounted rather than pull it from under them if they do not.
 * After this the capture APIs are inert. Safe to call when the capture never
 * mounted. Call it from hr_reboot_request(), not directly.
 */
void hr_capture_shutdown(void);

/*
 * Bracket any file operation on the capture partition that is NOT made by
 * this module's writer - the logbook in hr_batchstore.c, for instance - with
 * these, so the teardown paths can wait for it. enter() returns false once a
 * shutdown or reformat is under way; the caller must then not touch the
 * filesystem. Nests.
 */
bool hr_capture_fs_enter(void);
void hr_capture_fs_leave(void);

/*
 * Append `line` and a newline to a file on the capture partition, recovering
 * the filesystem if it has jammed - see hr_capstore.h - by giving up the
 * oldest part of the frame log. Blocks on flash. Do NOT call it between
 * hr_capture_fs_enter() and _leave(): recovery waits for the gate to empty.
 */
bool hr_capture_append_file(const char *path, const char *line);

/* Reformat the partition. Destroys the capture log, the trend and the
 * logbook - the recovery path when SPIFFS refuses writes with EIO while
 * still reporting free space. */
bool hr_capture_format(void);

void *hr_capture_open(void);
int hr_capture_read(void *handle, char *buf, size_t cap);
void hr_capture_close(void *handle);

/* ------------------------------------------------------------------ */
/* Power-loss recovery for the graph series                            */
/* ------------------------------------------------------------------ */
/*
 * The adapter is powered from the dryer, so a brownout - or any reflash -
 * loses the in-RAM graph. The dryer keeps counting regardless: its batch
 * elapsed value advances whether or not we are alive.
 *
 * So each persisted point carries the batch-elapsed value it was recorded at.
 * On the next boot, comparing the dryer's current elapsed against the last
 * stored one gives the outage duration EXACTLY, with no clock of our own and
 * no guessing. Divided by the bucket width it becomes the number of missing
 * buckets, which are restored as gaps.
 *
 * A LOWER elapsed value means the dryer started a new batch while we were
 * down, so the stored series belongs to a finished run and is discarded.
 */

/*
 * Write the whole series to flash, replacing whatever was there.
 *
 * Call from a normal task - it does file I/O synchronously. NOT from the USB
 * RX callback. Returns false if the write failed.
 */
bool hr_capture_trend_save(const hr_trend_t *tr, uint32_t batch_elapsed_s);

/*
 * Load a persisted series into `tr`. Sets *last_elapsed to the batch-elapsed
 * value of the final stored point. Returns the number of points restored, or 0
 * if there is nothing to resume.
 */
size_t hr_capture_trend_load(hr_trend_t *tr, uint32_t *last_elapsed);

/* Bytes currently in the persisted series file - diagnostics. */
size_t hr_capture_trend_bytes(void);
unsigned long hr_capture_trend_writes(void);
unsigned long hr_capture_trend_fails(void);

/*
 * How many times the log has rotated, and how many repeated frames were
 * collapsed into run summaries. Both are reported so the compression is
 * visible rather than something the user has to infer from a short log.
 */
unsigned long hr_capture_rotations(void);
unsigned long hr_capture_suppressed(void);

/* Discard the stored series (new batch, or a resume that does not apply). */
void hr_capture_trend_reset(void);

#endif /* HR_CAPTURE_H */
