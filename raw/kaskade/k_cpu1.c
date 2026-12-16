/* SPDX-License-Identifier: GPL-3.0-only */
/* Kern-2-Steuerung, eigene Übersetzungseinheit ohne -mcpu=r3/-mfprev1 (wie MC-1) */
#include <stdint.h>
#define fm1_fault_c kc1_unused_fault_c   /* der echte Fehler-Handler ist in app.c */
#define fm1_crash kc1_unused_crash
#include "fm1_time.h"
#include "fm1_guard.h"
static void fm1_fault(const fm1_crash_t *c) { (void)c; }
#define KC1_IMPL
#include "k_cpu1.h"
