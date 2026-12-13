/* (dougjberman's fork) MIDI IN's SNAP: notes in go to the KEYS page's scale, as the panel's keys do. On the core
 * alone, run by tests/run_tests.sh.
 *
 *   off         a note plays as it came (61 is 61)
 *   on          ROOT C, MAJOR: 61 (C#) plays 60, and its note-off lets 60 go; CHROM: every note as it came
 *   two to one  60 and 61 held (both 60): 61 let go, 60 sounds on; 60 let go, it stops
 *   ROOT moved  61 held under C MAJOR (60), ROOT to D, 61 let go: 60 stops, nothing hangs
 *   a hush      CC 123 with notes held: all stop, and a note after it plays and stops as it should
 *   twice on    a note-on twice without a note-off: one note-off lets it go
 *   the bottom  note 0 under a scale whose snap goes below 0: an octave up, in range
 *   the arp     ARP UP over notes snapped: every note it plays in the scale
 *   the page    MIDI IN: CLOCK (OFF, FOLLOW, START, BOTH), NOTES, SNAP, CC; SNAP on from its knob
 *   the state   SNAP kept; a state of the fork from before SNAP (MIDI IN's CLOCK and START apart) comes over as it was */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static int fails, checks;
static uint32_t ms;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static void go(int msec)
{
    static int32_t out[2 * CTRL];
    int n = msec * 441 / 10 / CTRL + 1, f = 0;
    while (n--) {
        h1_render(out, CTRL);
        if (++f % 23 == 0)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }
static int held(int note)                        /* a voice on this note, its key down */
{
    int i;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate && voices[i].note == note)
            return 1;
    return 0;
}
static int gated(void)
{
    int i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += voices[i].stage && voices[i].gate;
    return n;
}
static void on(int n) { h1_midi(0x90, (uint8_t)n, 100); go(30); }
static void off(int n) { h1_midi(0x80, (uint8_t)n, 0); go(30); }
static void open_pg(int pg)
{
    int i;
    if (ui_page() == pg)
        return;
    if (ui_page() != PG_SEQ)
        tap(H1_BTN_SEQ);
    for (i = PG_SEQ; i < pg; i++) {
        h1_encoder(H1_ENC_SELECT, 1);
        go(60);
    }
}

int main(void)
{
    static uint8_t blob[sizeof(H1State)];
    uint32_t size;
    int i, bad;

    h1_init(44100);
    go(200);
    st.ip[st.inst].arp[0] = 0;
    st.keys[0] = 0;                              /* ROOT C */
    st.keys[1] = 1;                              /* MAJOR */

    /* ---- off ---- */
    on(61);
    CHECK(held(61) && !held(60), "SNAP off: 61 plays 61");
    off(61);
    CHECK(gated() == 0, "and lets it go");

    /* ---- on ---- */
    st.fork[FK_SNAP] = 1;
    on(61);
    CHECK(held(60) && !held(61), "SNAP on, C MAJOR: 61 (C#) plays 60");
    off(61);
    CHECK(gated() == 0, "its note-off lets 60 go");
    st.keys[1] = 0;                              /* CHROM */
    for (bad = 0, i = 48; i < 72; i++) {
        on(i);
        bad += !held(i);
        off(i);
    }
    CHECK(bad == 0 && gated() == 0, "CHROM: every note as it came");
    st.keys[1] = 1;

    /* ---- two to one ---- */
    on(60);
    on(61);
    CHECK(held(60) && gated() == 1, "60 and 61 held: one 60");
    off(61);
    CHECK(held(60), "61 let go: 60 sounds on");
    off(60);
    CHECK(gated() == 0, "60 let go: it stops");

    /* ---- ROOT moved while held ---- */
    on(61);
    CHECK(held(60), "61 under C MAJOR: 60");
    st.keys[0] = 2;                              /* ROOT D */
    off(61);
    CHECK(gated() == 0, "ROOT to D, 61 let go: 60 stops, nothing hangs");
    on(61);
    CHECK(held(61), "under D MAJOR 61 (C#) is in the scale");
    off(61);
    st.keys[0] = 0;

    /* ---- a hush ---- */
    on(60);
    on(64);
    on(65);
    h1_midi(0xB0, 123, 0);
    go(60);
    CHECK(gated() == 0, "CC 123: all stop");
    on(61);
    CHECK(held(60), "a note after it plays");
    off(61);
    CHECK(gated() == 0, "and stops");

    /* ---- twice on ---- */
    on(62);
    on(62);
    off(62);
    CHECK(gated() == 0, "a note-on twice, one note-off: let go");

    /* ---- the bottom ---- */
    st.keys[0] = 2;                              /* D MAJOR: note 0 (C) snaps down to B below 0 */
    on(0);
    for (bad = 1, i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].gate)
            bad = !(voices[i].note == 11);
    CHECK(!bad, "note 0 under D MAJOR: an octave up (11, B), in range");
    off(0);
    CHECK(gated() == 0, "and let go");
    st.keys[0] = 0;

    /* ---- the arp ---- */
    st.ip[st.inst].arp[0] = 1;                   /* UP */
    on(61);
    on(63);
    on(66);
    for (bad = 0, i = 0; i < 200; i++) {
        int v;
        go(10);
        for (v = 0; v < NVOICE; v++)
            if (voices[v].stage && voices[v].gate && scale_snap(voices[v].note) != voices[v].note)
                bad++;
    }
    CHECK(bad == 0, "ARP UP over 61, 63, 66 snapped: every note it plays in C MAJOR");
    off(61);
    off(63);
    off(66);
    st.ip[st.inst].arp[0] = 0;
    go(300);

    /* ---- the page ---- */
    st.fork[FK_SNAP] = 0;
    open_pg(PG_MIN);
    CHECK(ui_page() == PG_MIN, "MIDI IN open");
    CHECK(!strcmp(page_param(PG_MIN, 0)->name, "CLOCK") && !strcmp(page_param(PG_MIN, 1)->name, "NOTES") &&
          !strcmp(page_param(PG_MIN, 2)->name, "SNAP") && !strcmp(page_param(PG_MIN, 3)->name, "CC"),
          "MIDI IN: CLOCK, NOTES, SNAP, CC");
    h1_control_set(H1_ENC_K3, 1);
    go(60);
    CHECK(FK(SNAP) == 1, "SNAP on from its knob");
    h1_control_set(H1_ENC_K1, 2);
    go(60);
    CHECK(!FK_FOLLOW_ON && FK_START_ON, "CLOCK START: Start followed, the clock not");
    h1_control_set(H1_ENC_K1, 3);
    go(60);
    CHECK(FK_FOLLOW_ON && FK_START_ON, "CLOCK BOTH");
    tap(H1_BTN_HOME);

    /* ---- the state ---- */
    {
        const void *p = h1_state(&size);         /* (the size first: an argument's order is not C's to keep) */
        memcpy(blob, p, size);
    }
    CHECK(size == sizeof(H1State), "the state is one H1State");
    h1_init(44100);
    CHECK(FK(SNAP) == 0 && FK(CLKIN) == 0, "a new h1: SNAP off, CLOCK OFF");
    CHECK(h1_state_load(blob, size) == 0 && FK(SNAP) == 1 && FK(CLKIN) == 3, "SNAP and CLOCK kept");
    /* the fork's before SNAP: fork[] of 8, MIDI IN as FOLLOW, START, NOTES, CC */
    blob[offsetof(H1State, fork) + 4] = 1;
    blob[offsetof(H1State, fork) + 5] = 1;
    blob[offsetof(H1State, fork) + 6] = MN_CH1 + 1;
    blob[offsetof(H1State, fork) + 7] = 1;
    h1_init(44100);
    CHECK(h1_state_load(blob, H1_FORK8_SIZE) == 0, "a state of the fork from before SNAP loads");
    CHECK(FK(CLKIN) == 3 && FK(NOTES) == MN_CH1 + 1 && FK(SNAP) == 0 && FK(CCIN) == 1,
          "its CLOCK and START as CLOCK BOTH, NOTES and CC as they were, SNAP off");
    blob[offsetof(H1State, fork) + 5] = 0;
    h1_init(44100);
    CHECK(h1_state_load(blob, H1_FORK8_SIZE) == 0 && FK(CLKIN) == 1, "CLOCK FOLLOW without START: FOLLOW");
    blob[offsetof(H1State, fork) + 4] = 0;
    blob[offsetof(H1State, fork) + 5] = 1;
    h1_init(44100);
    CHECK(h1_state_load(blob, H1_FORK8_SIZE) == 0 && FK(CLKIN) == 2, "START without FOLLOW: START");

    printf("snap: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
