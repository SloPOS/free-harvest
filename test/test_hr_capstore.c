/*
 * The rules that keep the capture partition writable: how much the log may
 * hold, and what happens when a write fails anyway.
 */
#include "hr_capstore.h"
#include "test_util.h"

#define PART 2884241u /* the 3 MB partition, as SPIFFS reports it */

static size_t total(const size_t *sz, size_t ceiling)
{
    size_t t = 0;
    for (int i = 0; i < 4; i++) {
        t += sz[i] > ceiling ? sz[i] : ceiling;
    }
    return t;
}

static void test_fit(void)
{
    TEST_CASE("an empty log gets an even share of half the partition");
    unsigned drop = 99;
    size_t budget = hr_capstore_budget(PART);
    CHECK(budget <= PART / 2);
    size_t none[4] = {0, 0, 0, 0};
    CHECK_INT(hr_capstore_fit(none, 4, 0, budget, &drop), budget / 4);
    CHECK_INT(drop, 0);

    TEST_CASE("a moderately oversized segment lowers the ceiling, drops nothing");
    size_t some[4] = {500000, 0, 0, 1000};
    size_t c = hr_capstore_fit(some, 4, 3, budget, &drop);
    CHECK_INT(drop, 0);
    CHECK(c >= HR_CAPSTORE_SEG_MIN && c < budget / 4);
    CHECK(total(some, c) <= budget);

    TEST_CASE("the log an older version left behind is brought inside the budget");
    /* Read off a jammed adapter: segment 1 active. */
    size_t old[4] = {688279, 326911, 0, 688332};
    c = hr_capstore_fit(old, 4, 1, budget, &drop);
    CHECK_INT(drop, 1u << 3);
    CHECK_INT(old[3], 0);
    CHECK_INT(old[0], 688279);
    CHECK(total(old, c) <= budget);
    /* Worked out afresh after the drop, not left at the floor. */
    CHECK(c > HR_CAPSTORE_SEG_MIN + HR_CAPSTORE_SEG_STEP);

    TEST_CASE("the active segment is never dropped, and the search ends");
    size_t big[4] = {0, 0, 2000000, 0};
    c = hr_capstore_fit(big, 4, 2, budget, &drop);
    CHECK_INT(drop, 0);
    CHECK_INT(big[2], 2000000);
    CHECK(c > 0);

    size_t tiny[4] = {0, 0, 0, 0};
    CHECK_INT(hr_capstore_fit(tiny, 4, 0, 0, &drop), 0);
    CHECK_INT(hr_capstore_fit(tiny, 4, 0, 40000, &drop), 10000);
    CHECK_INT(drop, 0);
}

/* A store whose write starts working after a given number of steps. */
typedef struct {
    int  works_after; /* steps needed; -1 = never */
    int  steps;
    bool can_remount;
    char trace[32];
    int  n;
} fake_t;

static void note(fake_t *f, char c)
{
    if (f->n < (int)sizeof(f->trace) - 1) {
        f->trace[f->n++] = c;
        f->trace[f->n] = '\0';
    }
}
static bool f_write(void *ctx)
{
    fake_t *f = ctx;
    note(f, 'w');
    return f->works_after >= 0 && f->steps >= f->works_after;
}
static void f_room(void *ctx)
{
    fake_t *f = ctx;
    note(f, 'r');
    f->steps++;
}
static bool f_remount(void *ctx)
{
    fake_t *f = ctx;
    note(f, 'm');
    f->steps++;
    return f->can_remount;
}
static const hr_store_ops_t k_ops = {f_write, f_room, f_remount};

static void test_steps(void)
{
    static const struct {
        int works_after;
        const char *trace;
        hr_store_result_t want;
    } k[] = {
        {0, "w", HR_STORE_OK},
        {1, "wrw", HR_STORE_MADE_ROOM},
        {2, "wrwmw", HR_STORE_REMOUNTED},
        {3, "wrwmwrw", HR_STORE_REMOUNTED},
        {-1, "wrwmwrw", HR_STORE_FAILED},
    };
    TEST_CASE("a failed write works through the steps in order, and stops");
    for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        fake_t f = {.works_after = k[i].works_after, .can_remount = true};
        hr_store_t st = {0};
        hr_store_result_t r = hr_store_write(&st, &k_ops, &f, 1000);
        CHECK_INT(r, k[i].want);
        CHECK_STR(f.trace, k[i].trace);
        CHECK_INT(hr_store_ok(r), k[i].works_after >= 0);
        CHECK_INT(st.held, k[i].works_after < 0);
        CHECK_INT(st.recovered, k[i].works_after > 0);
    }

    TEST_CASE("no write is attempted on a filesystem that would not remount");
    fake_t f = {.works_after = 2, .can_remount = false};
    hr_store_t st = {0};
    CHECK_INT(hr_store_write(&st, &k_ops, &f, 1000), HR_STORE_FAILED);
    CHECK_STR(f.trace, "wrwm");
}

static void test_hold(void)
{
    TEST_CASE("broken flash does not cost a segment per frame");
    fake_t f = {.works_after = -1, .can_remount = true};
    hr_store_t st = {0};
    uint32_t t0 = UINT32_MAX - 1000; /* the clock wraps during the hold */
    CHECK_INT(hr_store_write(&st, &k_ops, &f, t0), HR_STORE_FAILED);
    int steps = f.steps;
    for (uint32_t dt = 5000; dt < HR_STORE_HOLD_MS; dt += 5000) {
        CHECK_INT(hr_store_write(&st, &k_ops, &f, t0 + dt), HR_STORE_HELD);
    }
    CHECK_INT(f.steps, steps);

    TEST_CASE("recovery is tried again once the hold has run out");
    CHECK_INT(hr_store_write(&st, &k_ops, &f, t0 + HR_STORE_HOLD_MS),
              HR_STORE_FAILED);
    CHECK(f.steps > steps);

    TEST_CASE("a write that succeeds ends the hold");
    f.works_after = 0;
    CHECK_INT(hr_store_write(&st, &k_ops, &f, 5), HR_STORE_OK);
    CHECK(!st.held);
}

static void test_graph_due(void)
{
    TEST_CASE("the graph is saved at once, then every few minutes");
    CHECK(!hr_graph_save_due(0, 0));
    CHECK(hr_graph_save_due(1, 0));
    CHECK(!hr_graph_save_due(1, 1));
    CHECK(!hr_graph_save_due(HR_GRAPH_SAVE_EVERY, 1));
    CHECK(hr_graph_save_due(HR_GRAPH_SAVE_EVERY + 1, 1));
    CHECK(!hr_graph_save_due(3, 50)); /* reset under us */
}

int main(void)
{
    test_fit();
    test_steps();
    test_hold();
    test_graph_due();
    return TEST_REPORT();
}
