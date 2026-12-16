/* SPDX-License-Identifier: GPL-3.0-only */
/* Kern-2-Steuerung, eigene Übersetzungseinheit ohne -mcpu=r3/-mfprev1 (wie MC-1) */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#define KC1_IMPL
#include "k_cpu1.h"
