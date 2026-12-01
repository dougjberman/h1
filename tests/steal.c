/* (dougjberman's fork) Which voice a new note takes over when all eight sound: the quietest of those letting go
 * (by its envelope and velocity), not the oldest; a held one only when none is letting go. On the core alone, run
 * by tests/run_tests.sh.
 *
 * Eight notes over MIDI, the first four let go at once, a fifth let go later: the ninth note takes the quietest of
 * the five letting go, wherever it is in the order they started. */
#include <stdio.h>
#include "../core/internal.h"
#include "../core/h1.h"

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)
static void go(int msec)
{
    static int32_t out[2 * CTRL];
    int n = msec * 441 / 10 / CTRL + 1;
    while (n--)
        h1_render(out, CTRL);
}
static int voice_of(int note)
{
    int i;
    for (i = 0; i < NVOICE; i++)
        if (voices[i].stage && voices[i].note == note)
            return i;
    return -1;
}

int main(void)
{
    int i, quiet = -1, oldest = -1, took;
    f32 lo = 1e9f;
    uint32_t st0 = 0xFFFFFFFFu;

    h1_init(44100);
    go(200);
    st.ip[st.inst].arp[0] = 0;
    for (i = 0; i < 8; i++) {                    /* eight notes, the first the oldest */
        h1_midi(0x90, (uint8_t)(48 + i), (uint8_t)(i == 6 ? 60 : 120));
        go(20);
    }
    for (i = 0; i < 4; i++)                      /* the first four let go together */
        h1_midi(0x80, (uint8_t)(48 + i), 0);
    go(150);
    h1_midi(0x80, 54, 0);                        /* and a soft one later: the quietest is not the oldest */
    go(10);
    for (i = 0; i < NVOICE; i++) {
        const Voice *v = &voices[i];
        CHECK(v->stage, "all eight sounding");
        if (v->stage && !v->gate) {
            if (v->env * v->vamp < lo) { lo = v->env * v->vamp; quiet = i; }
            if (v->stamp < st0) { st0 = v->stamp; oldest = i; }
        }
    }
    CHECK(quiet >= 0 && oldest >= 0 && quiet != oldest, "(the quietest letting go is not the oldest)");
    h1_midi(0x90, 72, 120);
    go(5);
    took = voice_of(72);
    printf("  the ninth note took voice %d: the quietest letting go was %d, the oldest %d\n", took, quiet, oldest);
    CHECK(took == quiet, "a new note takes over the quietest voice letting go, not the oldest");
    CHECK(voice_of(55) >= 0 && voices[voice_of(55)].gate, "the held ones keep sounding");

    for (i = 0; i < 128; i++)                    /* all eight held: the oldest held one is taken */
        h1_midi(0x80, (uint8_t)i, 0);
    go(3000);
    for (i = 0; i < 8; i++) {
        h1_midi(0x90, (uint8_t)(60 + i), 120);
        go(20);
    }
    h1_midi(0x90, 80, 120);
    go(5);
    CHECK(voice_of(80) >= 0 && voice_of(60) < 0, "none letting go: the oldest held note is taken over, as before");

    printf("steal: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
