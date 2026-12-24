/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* R5 the riff grid's grammar, run on its own (no platform, no simulator):
 *   cc -O2 -w -I spinal-synth -o /tmp/riff_test spinal-synth/tests/riff_test.c && /tmp/riff_test
 * The same riff.h the firmware runs. */
#include <stdio.h>
#include <string.h>
#include "riff.h"

static int fails, checks;
static char why[256];                          /* what the last round-trip did instead */

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        fails++;
        printf("  FAIL %s%s%s\n", what, why[0] ? ": " : "", why);
    }
}

/* sixty-four tokens, `row` cycled, every group of `each` but the first left as rests */
static void grid(char *t, int cap, const char *row[], int rown, int each)
{
    int i, n = 0;
    for (i = 0; i < RIFF_STEPS; i++) {
        const char *tok = (i % each == 0 || i < each) ? row[i % rown] : ".";
        n += snprintf(t + n, (size_t)(cap - n), i ? " %s" : "%s", tok);
    }
}

static int round_trip(const char *t, riff_step *g)
{
    static char out[4096];
    char tok[16];
    int bad = -1;
    why[0] = 0;
    if (riff_parse(t, g, &bad, tok, sizeof tok) != RIFF_STEPS) {
        snprintf(why, sizeof why, "refused at token %d (%s)", bad, tok);
        return 0;
    }
    if (riff_format(g, out, sizeof out) < 0) {
        snprintf(why, sizeof why, "no room to format");
        return 0;
    }
    if (strcmp(out, t)) {
        snprintf(why, sizeof why, "came back as [%s]", out);
        return 0;
    }
    return 1;
}

int main(void)
{
    riff_step g[RIFF_STEPS], h[RIFF_STEPS];
    static char t[4096], out[4096];
    char tok[16];
    int i, bad;

    /* nothing, and sixty-four rests */
    ok(riff_parse("", g, &bad, tok, sizeof tok) < 0 && bad == 0, "no tokens is not a riff");
    {
        char all[512];
        int n = 0;
        for (i = 0; i < RIFF_STEPS; i++)
            n += snprintf(all + n, sizeof all - (size_t)n, i ? " ." : ".");
        ok(riff_parse(all, g, &bad, tok, sizeof tok) == RIFF_STEPS, "sixty-four rests parse");
        ok(g[0].pit == 0 && g[63].pit == 0, "and every step is a rest");
        ok(riff_format(g, out, sizeof out) == n && !strcmp(out, all), "and come back the same");
    }

    /* tokens, one at a time */
    {
        riff_step s;
        struct { const char *t; int pit; unsigned art; int rat; } good[] = {
            { ".",          0,          0,                             1 },
            { "1",          1,          0,                             1 },
            { "7",          7,          0,                             1 },
            { "5m",         5,          R_MUTE,                        1 },
            { "3^",         3,          R_TIE,                         1 },
            { "6>",         6,          R_ACC,                         1 },
            { "1+",         1,          R_FIFTH,                       1 },
            { "2r2",        2,          1u << 3,                       2 },
            { "2r4",        2,          3u << 3,                       4 },
            { "C4",         0x80 | 60,  0,                             1 },
            { "C#4",        0x80 | 61,  0,                             1 },
            { "Bb2",        0x80 | 46,  0,                             1 },
            { "G9",         0x80 | 127, 0,                             1 },
            { "A0",         0x80 | 21,  0,                             1 },
            { "F#3r3m^>",   0x80 | 54,  R_MUTE | R_TIE | R_ACC | (2u << 3), 3 },
            { "F#3r3m^>+",  0x80 | 54,  R_MUTE | R_TIE | R_ACC | R_FIFTH | (2u << 3), 3 },
        };
        for (i = 0; i < (int)(sizeof good / sizeof good[0]); i++) {
            char msg[96];
            why[0] = 0;
            snprintf(msg, sizeof msg, "token %s", good[i].t);
            if (!riff_token(good[i].t, (int)strlen(good[i].t), &s))
                ok(0, msg);
            else {
                snprintf(msg, sizeof msg, "token %s: pitch %d, art %02X, ratchet %d",
                         good[i].t, good[i].pit, good[i].art, good[i].rat);
                ok(s.pit == good[i].pit && s.art == (uint8_t)good[i].art && riff_ratchet(&s) == good[i].rat, msg);
            }
        }
        {
            static const char *no[] = { "..", ".m", ".>", "0", "8", "r5", "1r1", "1r5", "1r3r4",
                                        "mm", "1^^", "1++", ".+", "+1", "1+2", "H4", "C", "C#", "4C",
                                        "1x", "-3", "G#9", "c4", "1 " };
            for (i = 0; i < (int)(sizeof no / sizeof no[0]); i++) {
                char msg[96];
                snprintf(msg, sizeof msg, "token '%s' is refused", no[i]);
                ok(!riff_token(no[i], (int)strlen(no[i]), &s), msg);
            }
        }
    }

    /* a busy grid, cycled over all sixty-four steps, is the identity */
    {
        static const char *row[] = { "1", "1m", "1m", "1m", "1", "1", "1", "3^", "5r2", "5r2",
                                     "5r3", "5r3m", "5r4", "5", "C4+", "F#3r2" };
        int n = (int)(sizeof row / sizeof row[0]);
        grid(t, sizeof t, row, n, 1);
        ok(round_trip(t, g), "a gallop with notes, mutes, ties, fifths and ratchets round-trips");
        why[0] = 0;
        ok(riff_parse(t, h, &bad, tok, sizeof tok) == RIFF_STEPS && memcmp(g, h, sizeof g) == 0,
           "and parses the same grid twice");
        ok(g[8].pit == 5 && riff_ratchet(&g[8]) == 2, "step 9 is the ratchet of two");
        ok(g[11].pit == 5 && (g[11].art & R_MUTE) && riff_ratchet(&g[11]) == 3, "step 12 is r3 and muted");
        ok(g[12].pit == 5 && riff_ratchet(&g[12]) == 4, "step 13 is the ratchet of four");
        ok(g[14].pit == (0x80 | 60) && (g[14].art & R_FIFTH), "step 15 is C4 with the fifth");
    }

    /* flags typed in any order come back canonical, once */
    {
        static const char *row[] = { "5^m+>r2", "." };
        grid(t, sizeof t, row, 2, 2);
        why[0] = 0;
        ok(riff_parse(t, g, &bad, tok, sizeof tok) == RIFF_STEPS, "tie, mute, fifth, accent, ratchet parses");
        ok(riff_format(g, out, sizeof out) > 0, "and formats");
        ok(!strncmp(out, "5r2m^>+", 7), "written in the canonical order");
        ok(!strstr(out, "5^m"), "and never the untidy form again");
        ok(riff_parse(out, h, &bad, tok, sizeof tok) == RIFF_STEPS && memcmp(g, h, sizeof g) == 0,
           "the canonical text is the same grid");
        ok(!round_trip(t, g), "the untidy form does not come back as typed");
        ok(round_trip(out, h), "so the canonical text round-trips");
        ok(memcmp(g, h, sizeof g) == 0, "without changing the grid");
    }

    /* counts, and where the refusal points */
    ok(riff_parse("1 2 3", g, &bad, tok, sizeof tok) < 0 && bad == 3, "three steps is short by three");
    {
        int n = 0;
        for (i = 0; i <= RIFF_STEPS; i++)
            n += snprintf(t + n, sizeof t - (size_t)n, i ? " 1" : "1");
        ok(riff_parse(t, g, &bad, tok, sizeof tok) < 0 && bad == RIFF_STEPS, "sixty-five is one too many");
    }
    {
        int n = 0;
        for (i = 0; i < RIFF_STEPS; i++)
            n += snprintf(t + n, sizeof t - (size_t)n, i ? " %s" : "%s", i == 4 ? ".m" : "1");
        ok(riff_parse(t, g, &bad, tok, sizeof tok) < 0 && bad == 4 && !strcmp(tok, ".m"),
           "a muted rest names itself");
    }
    {
        int n = 0;
        for (i = 0; i < RIFF_STEPS; i++)
            n += snprintf(t + n, sizeof t - (size_t)n, i ? " %s" : "%s", i == 63 ? "1r9" : "1");
        ok(riff_parse(t, g, &bad, tok, sizeof tok) < 0 && bad == 63, "ratchet nine is refused at the last step");
    }

    /* the fullest grid, and the room it needs */
    {
        static const char *row[] = { "7r4m^>+", "F#3r4m^>+" };
        grid(t, sizeof t, row, 2, 2);
        why[0] = 0;
        ok(riff_parse(t, g, &bad, tok, sizeof tok) == RIFF_STEPS, "the fullest grid parses");
        ok(riff_format(g, out, sizeof out) > 0, "and formats with room");
        ok(round_trip(t, g), "and round-trips");
        ok(riff_format(g, out, 8) < 0, "a tight buffer refuses instead of writing past it");
    }

    printf("riff: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
