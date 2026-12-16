#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Kaskade-Rettung: ändert den FM-1 Transporter (kurogedelic, MIT) so, dass er GENAU einen
# Sektor zusätzlich beschreiben darf: den Update-Vermerk bei 0xE7000, und nur mit lauter 0xFF
# (= löschen, wie es ein erfolgreicher Update-Lader selbst tut). Alles andere bleibt gesperrt.
import sys
from pathlib import Path
root = Path(sys.argv[1])
h = root / 'src/jieli_uboot.h'; c = root / 'src/jieli_uboot.c'; p = root / 'src/transporter_proto.c'
s = h.read_text()
a = '#define JL_WRITE_END 0x93000\n'
assert s.count(a) == 1
s = s.replace(a, a + '#define JL_RECORD_SECTOR 0xE7000\nbool jl_all_ff(const uint8_t *data);\n'
              '#define JL_RECORD_ONLY_ERASE(addr, data) ((addr) == JL_RECORD_SECTOR && jl_all_ff(data))\n')
h.write_text(s)
s = c.read_text()
a = 'bool jl_flash_write_sector(uint32_t addr, const uint8_t *data) {\n    if (addr < JL_WRITE_MIN'
assert s.count(a) == 1
s = s.replace(a, 'bool jl_all_ff(const uint8_t *data) {\n    for (uint32_t i = 0; i < JL_SECTOR_SIZE; i++)\n'
              '        if (data[i] != 0xFF) return false;\n    return true;\n}\n\n'
              'bool jl_flash_write_sector(uint32_t addr, const uint8_t *data) {\n    if (!JL_RECORD_ONLY_ERASE(addr, data) && (addr < JL_WRITE_MIN')
a = '(addr % JL_SECTOR_SIZE)) {\n        dlog("JL: write to'
assert s.count(a) == 1
s = s.replace(a, '(addr % JL_SECTOR_SIZE))) {\n        dlog("JL: write to')
c.write_text(s)
s = p.read_text()
a = '    if (addr < JL_WRITE_MIN || addr >= JL_WRITE_END || (addr % JL_SECTOR_SIZE)) {\n        tx_line("ERR range");\n        return;\n    }\n    dlog("PROTO: write sector'
assert s.count(a) == 1
s = s.replace(a, '    if (!JL_RECORD_ONLY_ERASE(addr, sector) && (addr < JL_WRITE_MIN || addr >= JL_WRITE_END || (addr % JL_SECTOR_SIZE))) {\n        tx_line("ERR range");\n        return;\n    }\n    dlog("PROTO: write sector')
p.write_text(s)
print('patched')
