/*
 * hr_capstore - keeping the capture partition writable.
 *
 * WHY THIS EXISTS
 *
 * SPIFFS can stop accepting writes for good while half the partition is free.
 * Every rewrite leaves dead pages behind, and it reclaims them by copying the
 * live pages out of a block, which itself needs free pages. Rewrite enough,
 * with enough live data in the way, and the two starve each other: every write
 * returns ENOSPC, across reboots, until something is deleted. Replayed against
 * ESP-IDF's own SPIFFS sources, the old settings (the log allowed ~95% of the
 * partition, the whole graph rewritten every 30 s) got there within a day.
 *
 * A second fault makes it worse: when the flush inside SPIFFS_close() fails,
 * the descriptor is never returned. A dozen failed writes and nothing on the
 * partition can be opened at all, until it is mounted again. A file damaged by
 * a power cut gets there the same way.
 *
 * So the log keeps to half the partition, and a write that fails anyway works
 * through a fixed set of steps. No ESP-IDF dependency: host-testable.
 */
#ifndef HR_CAPSTORE_H
#define HR_CAPSTORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The most the log may occupy of a partition of this size. */
size_t hr_capstore_budget(size_t partition);

/*
 * The per-segment ceiling that keeps `n` segments inside `budget`, given what
 * is on flash already (`sz`, `active` being written). Every segment reaches
 * the ceiling before rotation comes round to delete it, and an oversized one
 * stays oversized, so each is counted at the larger of the two.
 *
 * The ceiling gives way first, down to HR_CAPSTORE_SEG_MIN: that costs future
 * headroom, where dropping a segment costs recorded frames. Only if the floor
 * does not fit either are segments dropped, biggest first and never the active
 * one; `drop` gets a bit per segment, and its entry in `sz` becomes 0. The
 * ceiling is then worked out afresh for what is left.
 */
#define HR_CAPSTORE_SEG_MIN  (64 * 1024)
#define HR_CAPSTORE_SEG_STEP (4 * 1024)
size_t hr_capstore_fit(size_t *sz, unsigned n, unsigned active, size_t budget,
                       unsigned *drop);

typedef struct {
    bool (*write)(void *ctx);     /* one attempt; true if it reached flash */
    void (*make_room)(void *ctx); /* give up the oldest data */
    bool (*remount)(void *ctx);   /* unmount and mount again */
} hr_store_ops_t;

typedef enum {
    HR_STORE_OK = 0,       /* first try */
    HR_STORE_MADE_ROOM,    /* after giving up old data */
    HR_STORE_REMOUNTED,    /* after a remount */
    HR_STORE_FAILED,       /* nothing worked; steps are now held off */
    HR_STORE_HELD,         /* failed, and recovery was tried recently */
} hr_store_result_t;

typedef struct {
    bool          held;
    uint32_t      held_at;
    unsigned long recovered;
    unsigned long failed;
} hr_store_t;

/*
 * How long to leave recovery alone once it has failed outright. Each pass
 * costs recorded data, so flash that is simply broken must not be allowed to
 * delete a segment for every frame that arrives. Plain writes carry on, and
 * one that succeeds ends the hold.
 */
#define HR_STORE_HOLD_MS (10u * 60u * 1000u)

/*
 * Write, and if that fails: make room and retry, remount and retry, make room
 * once more and retry. `now_ms` may wrap.
 */
hr_store_result_t hr_store_write(hr_store_t *st, const hr_store_ops_t *ops,
                                 void *ctx, uint32_t now_ms);

static inline bool hr_store_ok(hr_store_result_t r)
{
    return r <= HR_STORE_REMOUNTED;
}

/*
 * When to rewrite the saved graph. The first point goes out at once, so a run
 * always has something on flash, then every HR_GRAPH_SAVE_EVERY points (5
 * minutes): the rewrite is what wore the filesystem down. A planned restart
 * saves regardless, so only a power cut can cost those minutes.
 */
#define HR_GRAPH_SAVE_EVERY 10
bool hr_graph_save_due(size_t have, size_t saved);

#endif /* HR_CAPSTORE_H */
