/* SPDX-License-Identifier: GPL-3.0-only */
/* Einstieg des zweiten Kerns (AC79). Übernommen aus fm1-x0x (Charles Vestal, GPL-3.0,
 * firmware/hal/fm1_cpu1.S), dort nach dem AC79-SDK und Melodee (keremimo, GPL-3.0):
 * Interrupts aus, eigene Stapel, dann nach dc_c1_main (im RAM), das nie zurückkehrt. */
	.section .text.dc_cpu1,"ax",@progbits
	.balign 4
	.globl dc_c1_entry
dc_c1_entry:
	cli
	r1 = dc_c1_trace
	r2 = 0xC1000001
	[r1 + 0] = r2
	icfg = 0
	usp = dc_c1_ustack_top
	sp = dc_c1_sstack_top
	ssp = dc_c1_sstack_top
	reti = dc_c1_main
	rti

	.section .bss.dc_c1stack,"aw",@nobits
	.balign 8
	.globl dc_c1_ustack
dc_c1_ustack:
	.space 3072
dc_c1_ustack_top:
	.space 256
	.globl dc_c1_sstack_top
dc_c1_sstack_top:
