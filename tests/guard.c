/* (dougjberman's fork) The CPU guard on single slow blocks. On the core alone, run by tests/run_tests.sh.
 *
 *   one block over   the cap goes under what sounds at once, then and there (not after the average climbs);
 *                    with three or fewer sounding, nothing (the voices are not why)
 *   again            one fewer each time, never under three
 *   held             no block over for less than twenty seconds: it stays down (a loop's heavy moment comes
 *                    round each pass and finds it still down); twenty seconds clear: back up, one at a time
 *   light            a loop light on average but over on its heavy moments stays capped for as long as it plays */
#include <stdio.h>
#include "../core/internal.h"
#include "../core/h1.h"

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static void go(int msec)
{
    static int32_t out[2 * 256];
    int n = msec * 441 / 2560 + 1;
    while (n--)
        h1_render(out, 256);
}
static int sounding(void)
{
    int i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += voices[i].stage != 0;
    return n;
}
static void blocks(int n, int pct) { while (n-- > 0) h1_load(pct); }

int main(void)
{
    int i, pass, low = NVOICE;
    h1_init(44100);
    go(200);
    blocks(500, 30);
    CHECK(eng_vcap() == NVOICE, "light: all eight voices");

    for (i = 0; i < 6; i++)                      /* six notes held */
        h1_key(i * 2, 1);
    go(100);
    CHECK(sounding() == 6, "(six sounding)");
    h1_load(120);
    CHECK(eng_vcap() == 5, "one block over: the cap under the six sounding, at once");
    h1_load(110);
    CHECK(eng_vcap() <= 5, "another: no higher");
    for (i = 0; i < 12; i++)
        h1_load(130);
    CHECK(eng_vcap() >= 3, "never under three");
    blocks(4000, 30);                            /* (back up, the six still held) */
    for (i = 0; i < 6; i++)
        h1_key(i * 2, 0);
    go(4000);
    CHECK(sounding() <= 3, "(three or fewer sounding)");
    h1_load(150);
    CHECK(eng_vcap() == NVOICE, "a block over with three or fewer sounding: the cap stays where it is");
    for (i = 0; i < 6; i++)
        h1_key(i * 2, 1);
    go(100);

    h1_load(120);                                /* held: twenty seconds clear before it comes back */
    {
        int capped = eng_vcap();
        blocks(2600, 30);                        /* ~15 s */
        CHECK(eng_vcap() == capped, "fifteen seconds with none over: still down");
        blocks(1200, 30);                        /* past twenty */
        CHECK(eng_vcap() > capped, "past twenty seconds: coming back");
        blocks(800, 30);
        CHECK(eng_vcap() == NVOICE, "and all the way, one at a time");
    }
    blocks(10, 30);

    /* a loop of ~15 s, light on average (40 %) but over on one block each pass: capped as long as it plays */
    for (pass = 0; pass < 6; pass++) {
        blocks(2550, 40);
        h1_load(115);
        if (pass > 0 && eng_vcap() < low)
            low = eng_vcap();
        CHECK(pass == 0 || eng_vcap() < NVOICE, "a heavy moment each pass: the cap stays down between them");
    }
    printf("  the cap over six passes of a loop that clicks once a pass: %d\n", low);

    /* with the port's audio a block ahead (h1_load_over 180): a block at 150 % is no dropout, nothing done */
    blocks(4000, 30);
    h1_load_over(180);
    CHECK(sounding() >= 4, "(six still held)");
    h1_load(150);
    CHECK(eng_vcap() == NVOICE, "audio ahead: 150 % of a block, not a dropout, the cap stays");
    h1_load(190);
    CHECK(eng_vcap() < NVOICE, "near two blocks: in at once");
    h1_load_over(95);

    printf("guard: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
