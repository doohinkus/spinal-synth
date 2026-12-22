/* R5 the CPU gate's bench (host, -O2 like the device unit): where eng_render's time goes.
 * cc -O2 -DPLAT_HOST -Wall -I include -I spinal-synth -o /tmp/engbench spinal-synth/tests/engbench.c spinal-synth/dsp/engine.c && /tmp/engbench */
#include <stdio.h>
#include <time.h>
#include "dsp/engine.h"

#define SR 44117.0
#define BLOCK 256
#define REPS 400                          /* blocks per case: ~2.3 s of audio */

static int32_t buf[BLOCK * 2];

static double ns_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

static double bench(const char *name, int kit_mode)
{
    double t0, dt;
    int r, i;
    for (r = 0; r < REPS * 5 + 1; r++)    /* past the arena's 2.5 s flush, so the gate is settled */
        eng_render(buf, BLOCK, 3000u);
    t0 = ns_now();
    for (r = 0; r < REPS; r++) {
        if (kit_mode == 1)                /* every lane struck every block: no envelope ever rests */
            for (i = 0; i < DR_N; i++)
                eng_drum(i, 127);
        if (kit_mode == 2 && (r & 1) == 0)  /* a gallop's density: kick, snare, hats on the sixteenth */
            eng_drum(DR_KICK, 120), eng_drum(DR_SNARE, 112), eng_drum(DR_CHAT, 90);
        eng_render(buf, BLOCK, 3000u);
    }
    dt = (ns_now() - t0) / (REPS * (double)BLOCK);
    printf("%-34s %6.1f ns/sample   %5.1f%% of one core @%g MHz-equivalent budget\n", name, dt,
           100.0 * dt / (1e9 / SR), SR / 1000.0);
    return dt;
}

static void six_notes(void)
{
    eng_note_on(64, 100); eng_note_on(67, 100); eng_note_on(69, 100);
    eng_note_on(71, 100); eng_note_on(74, 100); eng_note_on(76, 100);
}

int main(void)
{
    double idle, idle_arena, v1, v6, kit, band, chor, del, rev, all;
    int i;

    /* the panel's idle: no voices, arena zeroed (the page 5 dials down) */
    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.0f);
    idle = bench("idle, arena zeroed", 0);

    /* idle with the boot defaults in the arena (chorus .2 / delay .15 / reverb .25) */
    eng_init();
    idle_arena = bench("idle, arena at boot dials", 0);

    /* one RIFF voice, sustained at the top of its release-safe envelope */
    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.0f);
    eng_note_on(64, 100);
    v1 = bench("one voice, arena zeroed", 0);

    /* six: the gate's full polyphony (64 is already held from the one-voice case) */
    eng_note_on(67, 100); eng_note_on(69, 100); eng_note_on(71, 100); eng_note_on(74, 100); eng_note_on(76, 100);
    v6 = bench("six voices, arena zeroed", 0);

    /* D4: the gate open (six voices held) and one stage at a time at its boot dial, then all
     * three at 11 — the dial-zero skip is what separates these from v6 above */
    eng_init();
    eng_param(P_CHOR, 0.2f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.0f);
    six_notes();
    chor = bench("six voices, chorus only", 0);

    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.15f); eng_param(P_REV, 0.0f);
    six_notes();
    del = bench("six voices, delay only", 0);

    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.25f);
    six_notes();
    rev = bench("six voices, reverb only", 0);

    eng_init();
    eng_param(P_CHOR, 0.2f); eng_param(P_DEL, 0.15f); eng_param(P_REV, 0.25f);
    six_notes();
    all = bench("six voices, arena at boot dials", 0);

    /* R5 slice C's two kit states: the worst the eight lanes can do, and the band on top */
    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.0f);
    kit = bench("eight lanes, every block", 1);

    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.0f);
    eng_note_on(64, 100); eng_note_on(67, 100); eng_note_on(69, 100); eng_note_on(71, 100); eng_note_on(74, 100); eng_note_on(76, 100);
    band = bench("six voices + gallop kit", 2);

    printf("\narena alone at idle:  %6.1f ns/sample\n", idle_arena - idle);
    printf("first voice:          %6.1f ns/sample\n", v1 - idle);
    printf("each further voice:   %6.1f ns/sample\n", (v6 - v1) / 5.0);
    printf("the eight lanes, always struck: %6.1f ns/sample\n", kit - idle);
    printf("gallop kit beside six voices:   %6.1f ns/sample\n", band - v6);
    printf("chorus beside six voices:       %6.1f ns/sample\n", chor - v6);
    printf("delay beside six voices:        %6.1f ns/sample\n", del - v6);
    printf("stones beside six voices:       %6.1f ns/sample\n", rev - v6);
    printf("whole arena beside six voices:  %6.1f ns/sample\n", all - v6);
    (void)i;
    return 0;
}
