/* (dougjberman's fork) The layer view pinned: PLAY held a second, nothing else touched, and the view stays once
 * PLAY is let go; the keys and SELECT then work it with PLAY up. On the core alone, run by tests/run_tests.sh.
 *
 *   pinning     a second of PLAY pins it; less does not (the view goes with PLAY, as in h1)
 *   pinned      a tap of a key mutes (a soloed one's: the solo off), a second's hold solos, held with SELECT turned its volume (and no solo),
 *               held with REC it is cleared; a quick tap of PLAY stops and starts the loop, the view staying
 *   put away    HOME, or a page's button: the keys play notes again
 *   SELECT      with no layer key held, nothing: not the tempo, as on the home screen under the view
 *   stopped     PLAY held to pin the view does not start the loop: with LAYERS on it starts on a tap's way up */
#include <stdio.h>
#include "../core/internal.h"
#include "../core/h1.h"

static int fails, checks;
static uint32_t ms;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void go(int msec)
{
    static int32_t out[512];
    int blocks = msec * 441 / 2560 + 1, i;
    for (i = 0; i < blocks; i++) {
        h1_render(out, 256);
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }
static void key_tap(int k) { h1_key(k, 1); go(40); h1_key(k, 0); go(40); }
static void note(int key, int msec) { h1_key(key, 1); go(msec); h1_key(key, 0); go(60); }
static int state(void) { SeqInfo si; eng_seq_info(&si); return si.loop_state; }
static int muted(int lay) { return (st.layer[lay].rsv[1] & LAY_MUTE) != 0; }
static int solo(int lay) { return (st.layer[lay].rsv[1] & LAY_SOLO) != 0; }

int main(void)
{
    int v;
    h1_init(44100);
    go(300);
    st.seq[6] = 1;                               /* LAYERS */
    st.seq[3] = 0;
    st.seq[1] = 0;                               /* a bar */
    tap(H1_BTN_REC);                             /* two layers */
    note(0, 1500);
    go(2500);
    tap(H1_BTN_REC);
    h1_encoder(H1_ENC_PRESET, 2);
    go(600);
    note(7, 1500);
    go(2500);
    tap(H1_BTN_REC);
    go(200);
    CHECK(eng_layer_count() == 2 && state() == LOOP_PLAY, "two layers, the loop playing");

    /* ---- under a second of PLAY: not pinned (and past the 0.6 s a tap is: the loop plays on) ---- */
    h1_button(H1_BTN_PLAY, 1);
    go(750);
    h1_button(H1_BTN_PLAY, 0);
    go(60);
    key_tap(0);
    CHECK(!muted(0), "PLAY held 0.75 s and let go: the view went with it, a key plays");
    CHECK(state() == LOOP_PLAY, "and the loop plays on");

    /* ---- a second: pinned ---- */
    h1_button(H1_BTN_PLAY, 1);
    go(1200);
    h1_button(H1_BTN_PLAY, 0);
    go(60);
    CHECK(state() == LOOP_PLAY, "PLAY held a second: the loop plays on");
    key_tap(0);
    CHECK(muted(0), "PLAY let go, the view stays: a tap of a key mutes its layer");
    key_tap(0);
    CHECK(!muted(0), "and again unmutes it");
    h1_key(2, 1);
    go(1100);
    h1_key(2, 0);
    go(60);
    CHECK(solo(1), "a key held a second: its layer alone (solo)");
    h1_key(2, 1);
    go(1100);
    h1_key(2, 0);
    go(60);
    CHECK(!solo(1), "again: all heard");
    h1_key(2, 1);
    go(1100);
    h1_key(2, 0);
    go(60);
    key_tap(2);
    CHECK(!solo(1) && !muted(1), "soloed, a tap of its key: the solo off, and not muted under it");
    v = 100 - st.layer[1].rsv[0];
    h1_key(2, 1);
    go(100);
    h1_encoder(H1_ENC_SELECT, -10);
    go(1200);                                    /* (held past the solo's second: turning took it) */
    h1_key(2, 0);
    go(60);
    CHECK(100 - st.layer[1].rsv[0] < v && !solo(1), "a key held and SELECT turned: its volume, and no solo");

    v = st.glo[0];
    h1_encoder(H1_ENC_SELECT, 30);               /* SELECT with no key held: nothing (not the tempo) */
    go(100);
    CHECK(st.glo[0] == v, "SELECT with no layer key held leaves the tempo alone");

    tap(H1_BTN_PLAY);                            /* a quick tap: the transport */
    go(300);
    CHECK(state() != LOOP_PLAY, "a quick tap of PLAY stops the loop");
    key_tap(0);
    CHECK(muted(0), "the view still up");
    key_tap(0);
    tap(H1_BTN_PLAY);
    go(300);
    CHECK(state() == LOOP_PLAY, "another starts it");

    h1_key(2, 1);
    go(100);
    tap(H1_BTN_REC);
    h1_key(2, 0);
    go(200);
    CHECK(st.layer[1].part == 0 && eng_layer_count() == 1, "a key held and REC: its layer cleared");

    /* ---- put away ---- */
    tap(H1_BTN_HOME);
    key_tap(0);
    CHECK(!muted(0), "HOME puts it away: a key plays again");
    CHECK(ui_page() == PG_HOME, "(home, as it was)");
    h1_button(H1_BTN_PLAY, 1);
    go(1200);
    h1_button(H1_BTN_PLAY, 0);
    go(60);
    tap(H1_BTN_FX);
    key_tap(0);
    CHECK(ui_page() == PG_FX && !muted(0), "a page's button puts it away too, and opens its page");

    /* ---- stopped: holding PLAY to pin the view does not start the loop; a tap does ---- */
    tap(H1_BTN_PLAY);
    go(100);
    CHECK(state() != LOOP_PLAY, "a tap of PLAY stops the loop");
    h1_button(H1_BTN_PLAY, 1);
    go(1200);
    CHECK(state() != LOOP_PLAY, "PLAY held a second, stopped: the view pinned, the loop still stopped");
    h1_button(H1_BTN_PLAY, 0);
    go(100);
    CHECK(state() != LOOP_PLAY, "and PLAY let go: still stopped");
    tap(H1_BTN_PLAY);
    go(100);
    CHECK(state() == LOOP_PLAY, "pinned, a tap of PLAY starts it");
    tap(H1_BTN_HOME);
    tap(H1_BTN_PLAY);
    go(100);
    tap(H1_BTN_PLAY);
    go(100);
    CHECK(state() == LOOP_PLAY, "not pinned, a tap stops it and another starts it, on the way up");

    printf("layview: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
