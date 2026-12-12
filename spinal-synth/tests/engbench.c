/* R5 the CPU gate's bench (host, -O2 like the device unit): where eng_render's time goes.
 * cc -O2 -Wall -I include -I spinal-synth -o /tmp/engbench spinal-synth/tests/engbench.c spinal-synth/dsp/engine.c && /tmp/engbench */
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

static double bench(const char *name)
{
    double t0, dt;
    int r;
    for (r = 0; r < REPS * 5; r++)       /* past the arena's 2.5 s flush, so the gate is settled */
        eng_render(buf, BLOCK, 3000u);
    t0 = ns_now();
    for (r = 0; r < REPS; r++)
        eng_render(buf, BLOCK, 3000u);
    dt = (ns_now() - t0) / (REPS * (double)BLOCK);
    printf("%-34s %6.1f ns/sample   %5.1f%% of one core @%g MHz-equivalent budget\n", name, dt,
           100.0 * dt / (1e9 / SR), SR / 1000.0);
    return dt;
}

int main(void)
{
    double idle, idle_arena, v1, v6;
    int i;

    /* the panel's idle: no voices, arena zeroed (the page 5 dials down) */
    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.0f);
    idle = bench("idle, arena zeroed");

    /* idle with the boot defaults in the arena (chorus .2 / delay .15 / reverb .25) */
    eng_init();
    idle_arena = bench("idle, arena at boot dials");

    /* one RIFF voice, sustained at the top of its release-safe envelope */
    eng_init();
    eng_param(P_CHOR, 0.0f); eng_param(P_DEL, 0.0f); eng_param(P_REV, 0.0f);
    eng_note_on(64, 100);
    v1 = bench("one voice, arena zeroed");

    /* six: the gate's full polyphony */
    eng_note_on(67, 100); eng_note_on(69, 100); eng_note_on(71, 100); eng_note_on(74, 100); eng_note_on(76, 100);
    v6 = bench("six voices, arena zeroed");

    printf("\narena alone at idle:  %6.1f ns/sample\n", idle_arena - idle);
    printf("first voice:          %6.1f ns/sample\n", v1 - idle);
    printf("each further voice:   %6.1f ns/sample\n", (v6 - v1) / 5.0);
    (void)i;
    return 0;
}
