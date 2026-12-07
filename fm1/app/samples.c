/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade-Ausgabe (2026-12): Die Sample-Bank ist abgeschaltet, um Programmspeicher für
 * Kaskade zu gewinnen. Die SAMPLER-Quelle bleibt stumm, die Workbench meldet „keine Bank“
 * und lehnt neue Bänke ab. Alle übrigen Funktionen von FM1 Open bleiben unverändert. */
#include "instrument.h"

void groove_samples_init(void) {}
void groove_samples_poll(void) {}
unsigned groove_samples_status(void) { return 0; }
unsigned groove_samples_size(void) { return 0; }
int groove_samples_begin(unsigned bytes) { (void)bytes; return FM1_FLASH_UNAVAILABLE; }
int groove_samples_write(unsigned offset, const uint8_t *data, unsigned bytes) { (void)offset; (void)data; (void)bytes; return FM1_FLASH_UNAVAILABLE; }
int groove_samples_finish(void) { return FM1_FLASH_UNAVAILABLE; }
void groove_samples_cancel(void) {}
int groove_samples_read(unsigned offset, uint8_t *data, unsigned bytes) { (void)offset; (void)data; (void)bytes; return FM1_FLASH_UNAVAILABLE; }
