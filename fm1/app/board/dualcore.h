/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DUALCORE_H
#define DUALCORE_H
int dc_start(void);    /* 0 = Kern 2 läuft und rechnet mit */
void dc_stop(void);
int dc_on(void);
int dc_failed(void);   /* 1 = ausgefallen, 2 = vom SDK belegt: bis zum Ausschalten nur ein Kern */
unsigned dc_c1con(void);   /* Diagnose: Steuerregister von Kern 2 vor dem ersten Start */
#endif
