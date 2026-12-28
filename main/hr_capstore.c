#include "hr_capstore.h"

size_t hr_capstore_budget(size_t partition)
{
    return partition / 2;
}

static size_t projected(const size_t *sz, unsigned n, size_t ceiling)
{
    size_t total = 0;
    for (unsigned i = 0; i < n; i++) {
        total += sz[i] > ceiling ? sz[i] : ceiling;
    }
    return total;
}

size_t hr_capstore_fit(size_t *sz, unsigned n, unsigned active, size_t budget,
                       unsigned *drop)
{
    *drop = 0;
    if (n == 0 || budget == 0) {
        return 0;
    }
    for (;;) {
        size_t ceiling = budget / n;
        while (projected(sz, n, ceiling) > budget &&
               ceiling >= HR_CAPSTORE_SEG_MIN + HR_CAPSTORE_SEG_STEP) {
            ceiling -= HR_CAPSTORE_SEG_STEP;
        }
        if (projected(sz, n, ceiling) <= budget) {
            return ceiling;
        }
        unsigned biggest = n;
        for (unsigned i = 0; i < n; i++) {
            if (i != active && sz[i] > 0 &&
                (biggest == n || sz[i] > sz[biggest])) {
                biggest = i;
            }
        }
        if (biggest == n) {
            return ceiling; /* only the active one left; it rotates soon */
        }
        sz[biggest] = 0;
        *drop |= 1u << biggest;
    }
}

hr_store_result_t hr_store_write(hr_store_t *st, const hr_store_ops_t *ops,
                                 void *ctx, uint32_t now_ms)
{
    if (ops->write(ctx)) {
        st->held = false;
        return HR_STORE_OK;
    }
    if (st->held && (uint32_t)(now_ms - st->held_at) < HR_STORE_HOLD_MS) {
        st->failed++;
        return HR_STORE_HELD;
    }
    st->held = false;

    ops->make_room(ctx);
    if (ops->write(ctx)) {
        st->recovered++;
        return HR_STORE_MADE_ROOM;
    }
    if (ops->remount(ctx)) {
        bool ok = ops->write(ctx);
        if (!ok) {
            ops->make_room(ctx);
            ok = ops->write(ctx);
        }
        if (ok) {
            st->recovered++;
            return HR_STORE_REMOUNTED;
        }
    }
    st->held = true;
    st->held_at = now_ms;
    st->failed++;
    return HR_STORE_FAILED;
}

bool hr_graph_save_due(size_t have, size_t saved)
{
    if (have <= saved) {
        return false;
    }
    return saved == 0 || have - saved >= HR_GRAPH_SAVE_EVERY;
}
