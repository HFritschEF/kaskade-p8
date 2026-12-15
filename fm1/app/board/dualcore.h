/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DUALCORE_H
#define DUALCORE_H
int dc_start(void);    /* 0 = Kern 2 läuft und rechnet mit */
void dc_stop(void);
int dc_on(void);
int dc_failed(void);   /* 1 = bis zum Ausschalten nur ein Kern */
#endif
