/* SPDX-License-Identifier: GPL-3.0-only */
/* Zweiter Prozessorkern des FM-1 (AC79) für Kaskade: rechnet im Audio-Interrupt einen Teil der Stimmen.
 *
 * Start, Auftragsübergabe und Prüfung übernommen aus fm1-x0x (Charles Vestal, GPL-3.0,
 * firmware/hal/fm1_cpu1.h), dort nach dem AC79-SDK (EnableOtherCpu), Melodee (keremimo) und
 * Jangada (zednaked). Angepasst an FM1 Open: Schutzregister (PC-Grenzen, Schreibschutz oben im RAM)
 * werden nur für den Start geöffnet und danach so wiederhergestellt, wie das SDK sie gesetzt hatte.
 *
 * Sicherheit: Kern 2 wartet in einer Schleife im RAM und arbeitet nur, solange Kern 1 im
 * Audio-Interrupt auf ihn wartet. Jeder Auftrag trägt eine Prüfsumme; liest Kern 2 einen falschen
 * Auftrag (bei manchen Geräten unter Last) oder wird nicht in 8 ms fertig, wird er angehalten und
 * Kaskade rechnet wieder auf einem Kern – bis zum Ausschalten. Eingeschaltet wird er nur von Hand,
 * bei jedem Start neu (nichts wird gespeichert). */
#include <stdint.h>
#include "kaskade.h"
#include "dualcore.h"

#define C1_CON (*(volatile uint32_t *)0x1EEE004u)
#define C1_CLK (*(volatile uint32_t *)0x00010008u)
#define T4 (*(volatile uint32_t *)0x10804u)               /* TIMER4, 24 MHz */
#define SYNC() __asm__ volatile("csync" ::: "memory")
#define X2(off) (*(volatile uint32_t *)(0x1EEE000u + (off)))
#define C0_WR_LIMIT_EN X2(0x348u)
#define PC_LIMIT0_H X2(0x380u)
#define PC_LIMIT0_L X2(0x384u)
#define PC_LIMIT1_H X2(0x388u)
#define PC_LIMIT1_L X2(0x38Cu)
#define DBG_WR_EN (*(volatile uint32_t *)0x1EEE240u)
#define ENTRY_WORD (*(volatile uint32_t *)0x01C7FFF8u)

extern void dc_c1_entry(void);
extern uint32_t dc_c1_ustack[], dc_c1_sstack_top[];
#define STACK_WORDS (3072u / 4u)
#define MARK 0x43314D4Bu

typedef struct {
    volatile uint32_t job, arg;
    void (*volatile fn)(uint32_t);
    volatile uint32_t check;
    uint32_t pad0[12];
    volatile uint32_t alive, done, bad;
    uint32_t pad1[13];
} mb_t;
static mb_t mb __attribute__((aligned(64)));
volatile uint32_t dc_c1_trace __attribute__((used));
static volatile uint8_t c1_on, c1_fail;
static uint32_t c1_con_before = 0xFFFFFFFFu;   /* Diagnose: wie stand Kern 2, bevor wir ihn angefasst haben */
#define CHECK(fn, arg, job) ((uint32_t)(uintptr_t)(fn) ^ (arg) ^ (job) * 0x9E3779B1u)

void dc_c1_main(void);
void __attribute__((section(".volatile_ram_code"), noreturn, used, noinline)) dc_c1_main(void)
{
    /* eigener Stapelwächter von Kern 2 (EMU-Bank von Kern 2, wie bei Melodee/X0X) */
    uint32_t lo = (uint32_t)(uintptr_t)dc_c1_ustack + 256u, hi = (uint32_t)(uintptr_t)dc_c1_sstack_top - 1u;
    *(volatile uint32_t *)0x1EEF2D8u = hi;
    *(volatile uint32_t *)0x1EEF2DCu = lo;
    *(volatile uint32_t *)0x1EEF2E0u = hi;
    *(volatile uint32_t *)0x1EEF2E4u = lo;
    *(volatile uint32_t *)0x1EEF2D0u = (*(volatile uint32_t *)0x1EEF2D0u & ~((1u << 2) | (0x1Fu << 16))) | (1u << 3);
    dc_c1_trace = 0xC1000002;
    uint32_t done = mb.done;
    mb.alive = 1;
    SYNC();
    for (;;) {
        uint32_t j = mb.job;
        SYNC();
        if (j == done) {
            /* nicht ununterbrochen auf den Speicher hämmern: Kern 1 teilt sich Bus und Cache */
            for (unsigned k = 0; k < 24u; ++k) __asm__ volatile("nop");
            continue;
        }
        if (j == done + 1u) {
            void (*fn)(uint32_t) = mb.fn;
            uint32_t arg = mb.arg;
            if (fn && mb.check == CHECK(fn, arg, j)) {
                fn(arg);
                done = j;
                SYNC();
                mb.done = j;
                SYNC();
                continue;
            }
        }
        mb.bad++;
        SYNC();
        for (;;) SYNC();   /* falscher Auftrag: nichts mehr tun, Kern 1 hält ihn an */
    }
}

static void c1_halt(void) { C1_CON |= 0x2u; C1_CON &= ~0x8u; SYNC(); }

static FM1_AUDIO_CODE int job_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (!c1_on) return 0;
    uint32_t job = mb.job + 1u;
    mb.fn = fn; mb.arg = arg; mb.check = CHECK(fn, arg, job);
    SYNC();
    mb.job = job;
    SYNC();
    return 1;
}
static FM1_AUDIO_CODE int job_wait(void)
{
    uint32_t t0 = T4;
    for (;;) {
        SYNC();
        if (mb.bad) break;
        if (mb.done == mb.job) return 0;
        if (T4 - t0 > 24000u * 8u) break;
    }
    /* ausgefallen: anhalten, ab jetzt ein Kern */
    kaskade_core2 = 0; kaskade_core2_wait = 0;
    c1_halt(); c1_on = 0; c1_fail = 1;
    return -1;
}

int dc_start(void)
{
    if (c1_on) return 0;
    if (c1_fail) return -1;
    if (c1_con_before == 0xFFFFFFFFu) c1_con_before = C1_CON;
    /* Läuft Kern 2 schon (eingeschaltet und nicht angehalten)? Dann benutzt ihn das SDK: nicht anfassen */
    if ((c1_con_before & 0x8u) && !(c1_con_before & 0x2u)) { c1_fail = 2; return -2; }
    c1_halt();
    for (uint32_t i = 0; i < STACK_WORDS; i++) dc_c1_ustack[i] = MARK;
    mb.alive = 0; mb.bad = 0; mb.done = mb.job; mb.fn = 0;
    SYNC();
    /* Schutzregister öffnen (Kern 2 startet im ROM, sein Einstiegswort liegt oben im RAM) */
    uint32_t dbg = DBG_WR_EN & 1u;
    if (!dbg) DBG_WR_EN = 0xE7u;
    uint32_t p0l = PC_LIMIT0_L, p0h = PC_LIMIT0_H, p1l = PC_LIMIT1_L, p1h = PC_LIMIT1_H, wr = C0_WR_LIMIT_EN;
    C0_WR_LIMIT_EN = wr & ~4u;
    PC_LIMIT0_L = 0u; PC_LIMIT0_H = 0xFFFFFFFFu; PC_LIMIT1_L = 0u; PC_LIMIT1_H = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < 32u; i++) *(volatile uint32_t *)(0x1EEF300u + 4u * i) = 0;   /* Interrupts von Kern 2 aus */
    ENTRY_WORD = (uint32_t)(uintptr_t)&dc_c1_entry;
    uint32_t saved = C1_CLK;
    C1_CLK = saved | 0x8u;
    SYNC();
    C1_CON |= 0x8u;
    C1_CON &= ~0x2u;
    uint32_t t0 = T4;
    while (!mb.alive && T4 - t0 < 24000u * 20u) SYNC();   /* 20 ms */
    C1_CLK = saved;
    /* Schutz wie vorher (Kern 2 läuft jetzt im RAM) */
    PC_LIMIT0_L = p0l; PC_LIMIT0_H = p0h; PC_LIMIT1_L = p1l; PC_LIMIT1_H = p1h; C0_WR_LIMIT_EN = wr;
    if (!dbg && (DBG_WR_EN & 1u)) DBG_WR_EN = 0xE7u;
    if (!mb.alive) { c1_halt(); c1_fail = 1; return -1; }
    c1_on = 1;
    kaskade_core2_wait = job_wait;
    kaskade_core2 = job_run;
    return 0;
}
void dc_stop(void)
{
    kaskade_core2 = 0; kaskade_core2_wait = 0;
    SYNC();
    /* einen laufenden Auftrag noch fertig werden lassen (Kern 1 wartet im Interrupt darauf) */
    uint32_t t0 = T4;
    while (c1_on && mb.done != mb.job && T4 - t0 < 24000u * 10u) SYNC();
    c1_halt(); c1_on = 0;
}
int dc_on(void) { return c1_on; }
int dc_failed(void) { return c1_fail; }
unsigned dc_c1con(void) { return c1_con_before; }
