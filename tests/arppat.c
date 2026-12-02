/* (dougjberman's fork) The ARP's rhythm patterns, on the core alone. Run by tests/run_tests.sh.
 *
 * C, E and G held (over MIDI) at 120 BPM, RATE 1/16: each pattern played for two passes, and what goes out checked
 * against the figure written out here apart from synth.c's table: a note on each of its steps and none on a rest,
 * each step's note (1 the lowest held, 4 the lowest an octave up, A all three), the accents louder than the rest,
 * the second pass an octave up with RANGE 2, a long note held across its steps, and the page naming them all.
 * A stab of everything held: up to three notes as they are, four to six no louder together than three. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

#define NMO 4096
static uint8_t mo[NMO][3];
static uint32_t mo_at[NMO];
static int nmo;
static void mo_fn(uint8_t s, uint8_t a, uint8_t b)
{
    if (nmo < NMO) {
        mo[nmo][0] = s;
        mo[nmo][1] = a;
        mo[nmo][2] = b;
        mo_at[nmo] = frames;
        nmo++;
    }
}
static void go(int msec)
{
    static int32_t out[2 * CTRL];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u, next = frames;
    while (frames < end) {
        h1_render(out, CTRL);
        frames += CTRL;
        if (frames >= next) {
            h1_frame(ms += 17);
            next = frames + 750u;
        }
    }
}

/* the figures, a character a sixteenth: a digit the note (1 the lowest held), A all held, . nothing new */
static const struct { const char *name, *steps; } FIG[] = {
    {"TRESIL", "1..3..2.1..4..3."},
    {"CLAVE", "1..3..2...3.4..."},
    {"GALLOP", "1.231.24"},
    {"DOTTED", "1..23..2"},
    {"PUSH", "1..3...2..4...3."},
    {"THREES", "1..2..3..4..2.3."},
    {"CINQUI", "1.23.24."},
    {"RUMBA", "1..3...2..3.4..."},
    {"BEMBE", "1.2.32.4.3.2"},
    {"BAIAO", "1..33...1..34.3."},
    {"OFFBT", "1.A..1A."},
    {"CHARL", "A.....A.1..23.1."},
    {"SKANK", "1.A...A31.A...A2"},
    {"MONTU", "A..2A..3.A..2.A."},
    {"STRIDE", "1.A.3.A."},
    {"HOUSE", "A..A..A...A..A.2"},
    {"FUNK", "A..1.1A..A.1A..4"},
    {"BOSSA", "1..A..3.1.A.A.3."},
    {"GARAGE", "1..A..A...1A..A."},
    {"ONEDROP", "..A...A.1.A...A."},
    {"CUMBIA", "1...A.3.1...A.A."},
    {"DISCO", "1.4.A.4.1.4.A.41"},
};
#define NFIG ((int)(sizeof FIG / sizeof FIG[0]))
static const int HELD[3] = {60, 64, 67};

int main(void)
{
    const double step = 44100.0 * 60.0 / 120.0 / 4.0;   /* a sixteenth at 120 BPM, frames */
    const ParamDef *mode = page_param(PG_ARP, 0);
    int f, i;

    h1_init(44100);
    h1_midi_out(mo_fn);
    st.glo[0] = 120;
    st.glo[1] = 0;
    go(300);

    CHECK(mode->max == 7 + NFIG - 1, "ARP MODE goes on past CHORD to every pattern");
    for (f = 0; f < NFIG; f++)
        CHECK(!strcmp(mode->opts[7 + f], FIG[f].name), "each pattern named on the page");

    for (f = 0; f < NFIG; f++) {
        int len = (int)strlen(FIG[f].steps), pass, s, n0 = -1, bad = 0, wrong = 0, extra = 0, acc_hi = 0, acc_lo = 127;
        uint32_t t0 = 0;
        InstParams *ip = &st.ip[st.inst];
        ip->arp[0] = (uint8_t)(7 + f);
        ip->arp[1] = 3;                          /* 1/16 */
        ip->arp[2] = 2;                          /* RANGE 2: the second pass an octave up */
        ip->arp[3] = 50;
        nmo = 0;
        for (i = 0; i < 3; i++)
            h1_midi(0x90, (uint8_t)HELD[i], 127);
        go((int)(2.0 * len * step / 44.1) + 40);
        for (i = 2; i >= 0; i--)
            h1_midi(0x80, (uint8_t)HELD[i], 0);
        go(600);
        for (i = 0; i < nmo; i++)                /* (the arpeggiator's notes; MIDI in is never sent back) */
            if ((mo[i][0] & 0xF0) == 0x90) {
                t0 = mo_at[i];
                n0 = i;
                break;
            }
        CHECK(n0 >= 0, FIG[f].name);
        if (n0 < 0)
            continue;
        for (s = 0; FIG[f].steps[s] == '.'; s++)  /* (a figure starting on a rest, ONEDROP: its start before its first note) */
            t0 -= (uint32_t)(step + 0.5);
        for (i = n0; i < nmo; i++) {
            int st_i, want, note = mo[i][1], k;
            double at;
            if ((mo[i][0] & 0xF0) != 0x90)
                continue;
            at = (double)(mo_at[i] - t0) / step;
            st_i = (int)(at + 0.5);
            if (at - st_i > 0.02 || st_i - at > 0.02)
                bad++;                           /* off the grid */
            if (st_i >= 2 * len) {
                extra++;
                continue;
            }
            pass = st_i / len;
            s = st_i % len;
            want = FIG[f].steps[s];
            if (want == '.') {
                wrong++;
                continue;
            }
            k = want == 'A' ? -1 : want - '1';
            if (k >= 0 && note != HELD[k % 3] + 12 * (k / 3) + 12 * pass)
                wrong++;
            if (k < 0 && note != HELD[0] + 12 * pass && note != HELD[1] + 12 * pass && note != HELD[2] + 12 * pass)
                wrong++;
            if (mo[i][2] > acc_hi) acc_hi = mo[i][2];
            if (mo[i][2] < acc_lo) acc_lo = mo[i][2];
        }
        {
            int ons = 0, want_ons = 0;
            for (i = n0; i < nmo; i++)
                ons += (mo[i][0] & 0xF0) == 0x90 && (double)(mo_at[i] - t0) / step < 2 * len - 0.5;
            for (s = 0; s < len; s++)
                want_ons += FIG[f].steps[s] == 'A' ? 3 : FIG[f].steps[s] != '.';
            printf("  %-6s %2d steps: %d notes in two passes (want %d), velocities %d..%d\n", FIG[f].name, len, ons,
                   2 * want_ons, acc_lo, acc_hi);
            CHECK(ons == 2 * want_ons, "a note on each of the figure's steps, two passes");
        }
        CHECK(bad == 0, "every note on the grid");
        CHECK(wrong == 0, "none on a rest, and each the figure's note, the second pass an octave up");
        CHECK(acc_hi > acc_lo && acc_lo >= 60, "accents: the strong steps louder than the others, none faint");
        go(300);
    }

    /* a long note: TRESIL's first is three sixteenths; at GATE 100 % it lasts all three, at 50 % half */
    {
        InstParams *ip = &st.ip[st.inst];
        int g;
        for (g = 0; g < 2; g++) {
            uint32_t on = 0, off = 0;
            ip->arp[0] = 7;
            ip->arp[2] = 1;
            ip->arp[3] = (uint8_t)(g ? 50 : 100);
            nmo = 0;
            for (i = 0; i < 3; i++)
                h1_midi(0x90, (uint8_t)HELD[i], 127);
            go(300);
            for (i = 2; i >= 0; i--)
                h1_midi(0x80, (uint8_t)HELD[i], 0);
            go(300);
            for (i = 0; i < nmo; i++) {
                if (!on && (mo[i][0] & 0xF0) == 0x90 && mo[i][1] == HELD[0])
                    on = mo_at[i];
                else if (on && !off && (mo[i][0] & 0xF0) == 0x80 && mo[i][1] == HELD[0])
                    off = mo_at[i];
            }
            printf("  TRESIL's first note at GATE %d%%: %.2f sixteenths\n", g ? 50 : 100, (double)(off - on) / step);
            CHECK(on && off && (double)(off - on) / step > (g ? 1.4 : 2.9) && (double)(off - on) / step < (g ? 1.6 : 3.1),
                  g ? "GATE 50 %: half its three steps" : "GATE 100 %: its three steps");
            go(300);
        }
    }

    /* a stab of everything held: no louder than three notes, however many are held (CHARL's first step, accented) */
    {
        static const int MANY[6] = {48, 55, 60, 64, 67, 72};
        InstParams *ip = &st.ip[st.inst];
        int nh;
        for (nh = 2; nh <= 6; nh++) {
            int v = -1, same = 1, cnt = 0;
            double g, pw;
            for (f = 0; strcmp(FIG[f].name, "CHARL"); f++)
                ;
            ip->arp[0] = (uint8_t)(7 + f);       /* CHARL */
            ip->arp[2] = 1;
            ip->arp[3] = 50;
            nmo = 0;
            for (i = 0; i < nh; i++)
                h1_midi(0x90, (uint8_t)MANY[i], 127);
            go(60);
            for (i = 0; i < nmo; i++)
                if ((mo[i][0] & 0xF0) == 0x90) {
                    if (v >= 0 && mo[i][2] != v) same = 0;
                    v = mo[i][2];
                    cnt++;
                }
            for (i = nh - 1; i >= 0; i--)
                h1_midi(0x80, (uint8_t)MANY[i], 0);
            go(600);
            g = v >= 127 ? 1.0 : 0.1 + 0.9 * (v / 127.0) * (v / 127.0);
            pw = nh * g * g / (nh < 3 ? nh : 3.0);   /* the chord's power against as many at full, up to three */
            printf("  a stab of %d notes: each at %d, together %.2f dB from three at full\n", nh, v, 10.0 * log10(pw));
            CHECK(cnt == nh && same, "every note held, at one velocity");
            CHECK(nh <= 3 ? v == 127 : (pw > 0.93 && pw < 1.07), "up to three at full; more, as loud as three (within 0.3 dB)");
        }
    }

    printf("arppat: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
