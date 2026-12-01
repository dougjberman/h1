/* MIDI clock out by the port's timer (h1_clock_timer), on the core alone, with the FM-1's timing simulated: the sound
 * rendered in bursts of 256 frames, each when its buffer starts, and a 1 kHz timer between them. Run by
 * tests/run_tests.sh.
 *
 *   from the render (the old way, still the simulators'): a pulse leaves when its burst runs, up to a buffer off
 *   from the timer: every gap between pulses within a millisecond of the tempo's, at 87.3, 120 and 233 BPM, for a
 *                   minute each, and as many pulses as the tempo makes (none lost, none doubled)
 *   +START          Start at once, then beat one's pulse after it, within the buffer
 *   CLOCK OFF       nothing after it, nothing left queued */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../core/internal.h"
#include "../core/h1.h"

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

#define NP 20000
static double sent_at[NP];                       /* each pulse's time, ms */
static int np, nfa, nfc;
static double fa_at;
static double now_ms;                            /* the simulated time, set before each call that may send */
static void mo_fn(uint8_t s, uint8_t a, uint8_t b)
{
    (void)a; (void)b;
    if (s == 0xF8u && np < NP)
        sent_at[np++] = now_ms;
    if (s == 0xFAu) { nfa++; fa_at = now_ms; }
    if (s == 0xFCu) nfc++;
}

static uint64_t frames, next_buf;
static uint32_t ms_frame;
static uint32_t t24(double ms) { return (uint32_t)(uint64_t)(ms * 24000.0); }
/* run the simulated FM-1 for msec: a render at each buffer's start, the timer every millisecond */
static void run(double msec, int timer)
{
    static int32_t out[512];
    double end = now_ms + msec;
    while (now_ms < end) {
        double next_ms = floor(now_ms) + 1.0;
        while ((double)next_buf * 1000.0 / 44100.0 < next_ms) {
            now_ms = (double)next_buf * 1000.0 / 44100.0;
            h1_render_time(t24(now_ms));
            h1_render(out, 256);
            next_buf += 256;
            if (++ms_frame % 6 == 0)
                h1_frame((uint32_t)now_ms);
        }
        now_ms = next_ms;
        if (timer)
            h1_clock_tick(t24(now_ms));
    }
}

/* the pulses since index a: how many, and the widest gap off the tempo's, ms */
static int gaps(int a, double bpm, double *worst)
{
    int i;
    double want = 60000.0 / bpm / 24.0;
    *worst = 0.0;
    for (i = a + 1; i < np; i++) {
        double d = fabs(sent_at[i] - sent_at[i - 1] - want);
        if (d > *worst) *worst = d;
    }
    return np - a;
}

static void tempo(int bpm10)
{
    st.glo[0] = (uint8_t)(bpm10 / 10);           /* (GLOBAL holds whole BPM) */
}

int main(void)
{
    double worst;
    int a, n;
    static const int bpms[3] = {87, 120, 233};

    h1_init(44100);
    h1_midi_out(mo_fn);
    st.fork[FK_CLOCK] = MC_CLOCK;
    st.fork[FK_SEND] = MS_OFF;

    /* ---- the old way: from the render ---- */
    tempo(1200);
    run(500, 0);
    a = np;
    run(10000, 0);
    n = gaps(a, 120.0, &worst);
    printf("  from the render, 120 BPM: %d pulses, the widest gap %.2f ms off\n", n, worst);

    /* ---- by the timer ---- */
    h1_clock_timer(1);
    for (int k = 0; k < 3; k++) {
        double bpm = (double)bpms[k];
        tempo(bpms[k] * 10);
        run(500, 1);
        a = np;
        run(60000, 1);
        n = gaps(a, bpm, &worst);
        printf("  by the timer, %.0f BPM: %d pulses in a minute (%.0f due), the widest gap %.2f ms off\n", bpm, n,
               bpm * 24.0, worst);
        CHECK(fabs((double)n - bpm * 24.0) <= 2.0, "as many pulses as the tempo makes");
        CHECK(worst <= 1.05, "every gap within a millisecond of the tempo's");
    }

    /* ---- +START: Start, then beat one ---- */
    tempo(1200);
    st.fork[FK_CLOCK] = MC_START;
    st.seq[0] = SEQ_STEP;
    st.seq[1] = 0;
    st.seq[4] = 1;
    st.steps[0][0] = 61;
    run(300, 1);
    a = np;
    h1_button(H1_BTN_PLAY, 1);
    run(40, 1);
    h1_button(H1_BTN_PLAY, 0);
    run(200, 1);
    CHECK(nfa == 1, "PLAY: one Start");
    {
        int i, first = -1;
        for (i = a; i < np; i++)
            if (sent_at[i] >= fa_at) { first = i; break; }
        CHECK(first >= 0 && sent_at[first] - fa_at <= 6.0, "beat one's pulse within the buffer after the Start");
        if (first >= 0)
            printf("  +START: beat one's pulse %.2f ms after the Start\n", sent_at[first] - fa_at);
    }
    h1_button(H1_BTN_PLAY, 1);
    run(40, 1);
    h1_button(H1_BTN_PLAY, 0);
    run(100, 1);
    CHECK(nfc == 1, "PLAY again: Stop");

    /* ---- CLOCK OFF: nothing after ---- */
    st.fork[FK_CLOCK] = MC_OFF;
    run(20, 1);
    a = np;
    run(1000, 1);
    CHECK(np == a, "CLOCK OFF: no pulse after, none left queued");

    printf("clocktimer: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
