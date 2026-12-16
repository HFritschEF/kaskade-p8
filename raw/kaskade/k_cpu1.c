/* SPDX-License-Identifier: GPL-3.0-only */
/* Kern-2-Steuerung, eigene Übersetzungseinheit ohne -mcpu=r3/-mfprev1 (wie MC-1) */
#include <stdint.h>
static inline uint32_t fm1_icfg(void) { uint32_t v; __asm__ volatile("%0 = icfg" : "=r"(v)); return v; }
static inline void fm1_icfg_set(uint32_t v) { __asm__ volatile("icfg = %0" ::"r"(v) : "memory"); }
static inline void fm1_irq_off(void) { __asm__ volatile("cli" ::: "memory"); }
#include "fm1_time.h"
#include "fm1_guard.h"
#define KC1_IMPL
#include "k_cpu1.h"
