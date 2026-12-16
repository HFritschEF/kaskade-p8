/* SPDX-License-Identifier: GPL-3.0-only
 * Zweiter Kern für Kaskade Raw.
 * Start, Anhalten und Stapel: aus MC-1 (firmware/hal/fm1_cpu1.h, dspaudio), dort nach
 * X0X (Charles Vestal) / Melodee (Kerem Kilic), sicheres Anhalten nach SLOOP 2.7.1
 * (Leo Kuroshita, Andre Rezemini). Wächter für Kern 1 (Stapelgrenze, keine Div-0-Falle)
 * wie X0X fm1_cpu1.h. Hier: ein allgemeiner Auftrag fn(arg) statt der MC-1-Effektbänke. */
#pragma once
#include "fm1_time.h"
#include "fm1_guard.h"
#define K_C1_CON (*(volatile uint32_t *)0x1eee004u)
#define K_C1_CLK (*(volatile uint32_t *)0x10008u)
#define K_C1_MARK 0x43314d4bu
#define K_SYNC() __asm__ volatile("csync" ::: "memory")
typedef volatile uint32_t KAtomic;
static inline __attribute__((always_inline)) uint32_t k_acq(const KAtomic *p) { uint32_t v=*p;K_SYNC();return v; }
static inline __attribute__((always_inline)) void k_rel(KAtomic *p,uint32_t v) { K_SYNC();*p=v;K_SYNC(); }
enum { K_C1_OFF, K_C1_READY, K_C1_BOOT_FAILED, K_C1_TIMEOUT, K_C1_PROTOCOL };
/* Jeder Kern schreibt nur auf seine eigenen Cache-Zeilen (Aufteilung wie X0X/Jangada);
 * Kern 2 nimmt einen Auftrag nur an, wenn das Prüfwort zu fn, arg und Nummer passt
 * (manche FM-1 lesen auf Kern 2 ab und zu falsche Werte, siehe X0X fm1-x0x#10). */
#define K_C1_CHECK(fn,arg,job) ((uint32_t)(uintptr_t)(fn) ^ ((arg) * 0x9e3779b1u) ^ ((job) * 0x85ebca6bu) ^ 0x4b415346u)
typedef struct {
    KAtomic request;                         /* Kern 0 */
    void (*volatile fn)(uint32_t);
    volatile uint32_t arg, check;
    uint32_t pad0[12];
    KAtomic done, alive;                     /* Kern 2 */
    volatile uint32_t bad, bad_job, job_ticks, peak_ticks, beat, stage, seen;
    uint32_t pad1[7];
    volatile uint32_t status, failures, jobs, wait_ticks, peak_wait;   /* nur Kern 0 */
    uint32_t sent;
} kc1_t;
#ifndef KC1_IMPL
/* Nur Deklarationen: der Code für Kern 2 liegt in k_cpu1.c und wird wie MC-1 OHNE -mcpu=r3/-mfprev1 übersetzt */
extern kc1_t kc1;
extern unsigned kc1_held;
extern uint32_t kc1_budget_ticks;
void kc1_halt(void);
void kc1_boot(void);
int kc1_submit(void (*fn)(uint32_t),uint32_t arg);
int kc1_wait(void);
void kc1_idle(void);
int kc1_flash_safe(void);
void kc1_bench_int(uint32_t n);
#else
kc1_t kc1 __attribute__((section(".pool"),aligned(64)));   /* wie MC-1: Postfach im Pool-RAM */
unsigned kc1_held;
extern void mc_c1_entry(void);
extern uint32_t _mc_c1_ustack[],_mc_c1_sstack[];
extern uint32_t _mc_c1_guard0[],_mc_c1_guard1[],_mc_c1_guard2[];
void kc1_halt(void) {
    uint32_t saved=fm1_icfg();fm1_irq_off();
    uint32_t locked=!(FM1_DBG_WR_EN&1u),bus=0x003f0030u;
    __asm__("" : "+r"(bus));
    if(locked)FM1_DBG_WR_EN=0xe7u;
    uint32_t enabled=FM1_DBG_EN;
    FM1_DBG_EN=enabled&~bus;
    K_SYNC();
    K_C1_CON|=2u;K_C1_CON&=~8u;
    K_SYNC();
    for(volatile unsigned n=0;n<256u;n++) {}
    FM1_DBG_MSG_CLR=bus;
    K_SYNC();
    FM1_DBG_EN=enabled;
    if(locked&&(FM1_DBG_WR_EN&1u))FM1_DBG_WR_EN=0xe7u;
    K_SYNC();
    kc1_held=(K_C1_CON&10u)==2u;
    fm1_icfg_set(saved);
}
static void kc1_fail(unsigned why) { kc1.status=why;kc1.failures++;kc1_halt(); }
static __attribute__((noinline)) uint32_t kc1_selftest(void) {
    uint32_t value=20261216u;
    for(unsigned i=0;i<64;i++)value=value*1664525u+1013904223u;
    return value;
}
static uint32_t (*volatile kc1_test_fn)(void)=kc1_selftest;
static void kc1_work(uint32_t job);
static void (*volatile kc1_job_fn)(uint32_t)=kc1_work;
/* Kern 1: Leerlauf im RAM, die Arbeit selbst läuft aus dem Flash.
 * done wird erst geschrieben, wenn jeder Flash-Aufruf zurück ist. */
void __attribute__((section(".c1_text"),noreturn,used)) mc_c1_main(void) {
#ifdef KC1_EMU_X0X
    uint32_t lo=(uint32_t)(uintptr_t)_mc_c1_ustack+256u,hi=(uint32_t)(uintptr_t)_mc_c1_sstack+512u-1u;
    *(volatile uint32_t *)0x1eef2d8u=hi;*(volatile uint32_t *)0x1eef2dcu=lo;
    *(volatile uint32_t *)0x1eef2e0u=hi;*(volatile uint32_t *)0x1eef2e4u=lo;
    *(volatile uint32_t *)0x1eef2d0u=(*(volatile uint32_t *)0x1eef2d0u&~((1u<<2)|(0x1fu<<16)))|(1u<<3);
#else
    /* A7: wie MC-1 nichts an den Wächtern von Kern 2 ändern, nur die Div-0-Falle aus
     * (der Compiler zieht float-Divisionen vor ihre Prüfung) */
    *(volatile uint32_t *)0x1eef2d0u&=~(1u<<2);
#endif
    k_rel(&kc1.alive,kc1_test_fn());
    kc1.stage=1;
    for(uint32_t loops=0;;loops++) {
        kc1.beat=loops;K_SYNC();                           /* A10: jeder Durchlauf */
        if(loops<4u) { kc1.stage=10u+loops*4u;K_SYNC(); }
        uint32_t job=k_acq(&kc1.request);
        if(loops<4u) { kc1.stage=11u+loops*4u;K_SYNC(); }
        uint32_t done=k_acq(&kc1.done);
        if(loops<4u) { kc1.stage=12u+loops*4u;K_SYNC(); }
        if(job!=kc1.seen) { kc1.seen=job;K_SYNC(); }
        if(loops<4u) { kc1.stage=13u+loops*4u;K_SYNC(); }
        if(job!=done) {
            uint32_t next=done+1u;if(!next)next=1u;
            if(job==next&&kc1.check==K_C1_CHECK(kc1.fn,kc1.arg,job)) { kc1.stage=2;K_SYNC();kc1_job_fn(job);kc1.stage=3;k_rel(&kc1.done,job); }
            else if(kc1.bad_job!=job) { kc1.bad_job=job;K_SYNC();kc1.bad=kc1.bad+1u;K_SYNC(); }
        }
        /* A8: keine Warteschleife mehr: Kern 2 blieb genau dort stehen (MC-1 hat auch keine) */
    }
}
static void kc1_work(uint32_t job) {
    (void)job;
    uint32_t t=fm1_ticks();
    void (*fn)(uint32_t)=kc1.fn;
    if(fn)fn(kc1.arg);
    t=fm1_ticks()-t;kc1.job_ticks=t;if(t>kc1.peak_ticks)kc1.peak_ticks=t;
}
static int kc1_guards(void) {
    for(unsigned i=0;i<8;i++)
        if(_mc_c1_guard0[i]!=K_C1_MARK||_mc_c1_guard1[i]!=K_C1_MARK||_mc_c1_guard2[i]!=K_C1_MARK)return 0;
    return 1;
}
void kc1_boot(void) {
    kc1_halt();
    if(!kc1_held) { kc1.status=K_C1_BOOT_FAILED;return; }
    for(unsigned i=0;i<4096u/4u;i++)_mc_c1_ustack[i]=K_C1_MARK;
    for(unsigned i=0;i<512u/4u;i++)_mc_c1_sstack[i]=K_C1_MARK;
    for(unsigned i=0;i<8;i++)_mc_c1_guard0[i]=_mc_c1_guard1[i]=_mc_c1_guard2[i]=K_C1_MARK;
    kc1.request=kc1.done=kc1.sent=0;kc1.bad=0;kc1.bad_job=0;
    for(unsigned i=0;i<32;i++)*(volatile uint32_t *)(0x1eef300u+4u*i)=0;
    *(volatile uint32_t *)0x01c7fff8u=(uint32_t)(uintptr_t)mc_c1_entry;
    fm1__dbg_unlock();
    uint32_t low=FM1_PC_LIMIT0_L,high=FM1_PC_LIMIT0_H;
    FM1_PC_LIMIT0_L=0;FM1_PC_LIMIT0_H=0xffffffffu;
    fm1__dbg_lock();
    uint32_t clock=K_C1_CLK;
    K_C1_CLK=clock|8u;
    K_SYNC();
    kc1_held=0;K_C1_CON|=8u;K_C1_CON&=~2u;
    uint32_t begin=fm1_ticks();unsigned spins=0;
    while(!k_acq(&kc1.alive)&&fm1_ticks()-begin<480000u&&spins++<2000000u) {}
    K_C1_CLK=clock;
    if(k_acq(&kc1.alive)!=kc1_selftest()) { kc1.status=K_C1_BOOT_FAILED;kc1_halt(); }
    else kc1.status=K_C1_READY;
    fm1__dbg_unlock();FM1_PC_LIMIT0_L=low;FM1_PC_LIMIT0_H=high;fm1__dbg_lock();
}
/* Audio-Interrupt: Auftrag abgeben (1 = angenommen) und auf ihn warten (0 = fertig) */
int kc1_submit(void (*fn)(uint32_t),uint32_t arg) {
    if(kc1.status!=K_C1_READY)return 0;
    if(k_acq(&kc1.done)!=kc1.sent||k_acq(&kc1.request)!=kc1.sent) { kc1_fail(K_C1_PROTOCOL);return 0; }
    uint32_t job=kc1.sent+1u;if(!job)job=1u;
    kc1.fn=fn;kc1.arg=arg;kc1.check=K_C1_CHECK(fn,arg,job);K_SYNC();
    kc1.sent=job;
    k_rel(&kc1.request,kc1.sent);
    return 1;
}
uint32_t kc1_budget_ticks=60000u;   /* 2,5 ms für die Stimmen; der Test wartet länger */
int kc1_wait(void) {
    uint32_t begin=fm1_ticks();
    for(uint32_t spins=0;;spins++) {
        if(k_acq(&kc1.done)==kc1.sent)break;
        if(kc1.bad) { kc1.wait_ticks=fm1_ticks()-begin;kc1_fail(K_C1_PROTOCOL);return -1; }
        if(fm1_ticks()-begin>=kc1_budget_ticks||spins>=4000000u) {   /* zu spät: Kern 0 rechnet nach */
            kc1.wait_ticks=fm1_ticks()-begin;kc1_fail(K_C1_TIMEOUT);return -1;
        }
    }
    uint32_t w=fm1_ticks()-begin;kc1.wait_ticks=w;if(w>kc1.peak_wait)kc1.peak_wait=w;
    kc1.jobs++;
    return 0;
}
void kc1_idle(void) {
    if(kc1.status==K_C1_READY&&(k_acq(&kc1.request)!=k_acq(&kc1.done)||!kc1_guards()))kc1_fail(K_C1_PROTOCOL);
}
int kc1_flash_safe(void) {
    kc1_idle();
    return kc1.status==K_C1_OFF||kc1_held||(kc1.status==K_C1_READY&&k_acq(&kc1.request)==k_acq(&kc1.done));
}
volatile uint32_t kc1_bench_out;
void kc1_bench_int(uint32_t n) { uint32_t x = 12345u; for (uint32_t i = 0; i < n; i++) x = x * 1664525u + 1013904223u; kc1_bench_out = x; }
#endif
