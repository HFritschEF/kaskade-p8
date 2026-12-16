#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Kaskade Raw, volle Version: fm1/app + fm1/web/engine (statt SDK) + Geräte-API (kaskade/full.c) + MC-1-HAL.
import json, os, re, subprocess, hashlib, sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
root=Path(__file__).resolve().parents[1]; os.chdir(root)
out=root/'build'; out.mkdir(exist_ok=True); (out/'o').mkdir(exist_ok=True)
tc=Path(os.environ['JIELI_TOOLCHAIN']).resolve()
def run(tool,*args):
    return subprocess.check_output([str(tc/tool),*map(str,args)],text=True,stderr=subprocess.STDOUT,timeout=300)
base=['-target','pi32v2','-ffunction-sections','-fdata-sections','-fno-builtin','-Wall','-Wno-unused-function']
fpu=['-mcpu=r3','-mfprev1','-ffp-contract=off','-cl-single-precision-constant']
F='../fm1'
appinc=[f'-I{F}/web/engine',f'-I{F}/web/synth',f'-I{F}/third_party/synth',f'-I{F}/sdk/include',f'-I{F}/app/synth',f'-I{F}/app','-isystem',f'{F}/sdk/include/libc']
appdef=['-DFM1_HOST_TEST','-DFM1_OPEN_WEB','-DKASKADE_VOICES_N=12','-DKASKADE_ENGINE_LITE','-fwrapv']
srcs=sorted(str(p) for d in ('app','web','third_party/synth') for p in Path(F,d).rglob('*.c') if 'board' not in p.parts and p.name!='Simulator.c')
units=[('firmware/crt0.S','crt0',['-Os']),('firmware/hal/fm1_vec.S','vec',['-Os']),('firmware/hal/fm1_isr.S','isr',['-Os']),
       ('firmware/hal/fm1_cpu1.S','cpu1',['-Os']),
       ('firmware/update/ota_flash.c','ota_flash',['-Os','-Ifirmware/hal','-Isrc']),
       ('kaskade/k_cpu1.c','k_cpu1',['-Os','-DMC_DUAL_CORE=1','-Ikaskade','-Ifirmware/hal']),
       ('kaskade/libc_full.c','libc_full',['-O2']),
       ('kaskade/full.c','full',['-Os',*fpu,'-DMC_DUAL_CORE=1','-DFM1_HOST_TEST','-DKASKADE_VOICES_N=12','-Ikaskade','-Ifirmware/hal','-Ifirmware',f'-I{F}/sdk/include',f'-I{F}/app',f'-I{F}/app/synth','-isystem',f'{F}/sdk/include/libc'])]
for s in srcs:
    n='app_'+Path(s).stem
    if Path(s).stem=='emu2149':   # der FM-1 rechnet nur float: die eine double-Rechnung dort auf float umstellen
        g=out/'gen'; g.mkdir(exist_ok=True); t=g/'emu2149.c'
        t.write_text(Path(s).read_text().replace('(double)','(float)')); s=str(t)
    units.append((s,n,['-O2',*fpu,*appdef,*appinc,'-I'+F+'/third_party/synth']))
def comp(u):
    source,name,flags=u
    try: return run('pi32v2/bin/clang',*base,*flags,'-c',source,'-o',f'build/o/{name}.o')
    except subprocess.CalledProcessError as e: return 'FEHLER '+source+'\n'+e.output
with ThreadPoolExecutor(4) as ex: res=list(ex.map(comp,units))
bad=[r for r in res if r.startswith('FEHLER')]
for r in res:
    if r.strip(): print(r[:4000])
if bad: sys.exit(1)
objs=[f'build/o/{n}.o' for _,n,_ in units]
try:
    print(run('pi32v2/bin/ld','--gc-sections','-e','_start','-T','kaskade/full.ld',*objs,'-o','build/kaskade.elf'),end='')
except subprocess.CalledProcessError as e:
    print(e.output[:20000]); sys.exit(1)
symbols=run('common/bin/objdump','-t','build/kaskade.elf'); (out/'kaskade.symbols').write_text(symbols)
ram=run('common/bin/objdump','-d','-j','.ram_text','build/kaskade.elf')
def sym(n):
    m=re.search(r'^([0-9a-f]+) .*\s'+re.escape(n)+r'$',symbols,re.M)
    if not m: raise RuntimeError('Missing symbol '+n)
    return int(m[1],16)
image=bytearray()
for section,load in [('.text',0x02000120),('.ram_text',sym('_rt_load')),('.c1_text',sym('_c1_load')),('.data',sym('_data_load'))]:
    dest=f'build/{section[1:]}.bin'; run('common/bin/objcopy','-O','binary','-j',section,'build/kaskade.elf',dest)
    data=Path(dest).read_bytes();off=load-0x02000120
    if not data: continue
    if off<len(image) or off%4: raise RuntimeError('Invalid load layout')
    image.extend(b'\xff'*(off-len(image)));image.extend(data)
image.extend(b'\xff'*(-len(image)%4))
assert sym('_start')==0x02000120 and image[:4]==bytes.fromhex('04818000'), 'Invalid entry'
assert len(image)<=0x8dfbc, 'Flash app slot overflow'
assert not re.search(r'\bcall\b',ram), 'Flash-off RAM code contains calls'
used=sym('_bss_end')-0x01c08000; pool=sym('_pool_end')-sym('_pool_start')
assert used<=98304, 'RAM'
soft=sorted(set(re.findall(r'\s(__\w+df\w*)$',symbols,re.M)))
(out/'mc-1.app.bin').write_bytes(image)
rep={'status':'Kaskade Raw voll','app_bytes':len(image),'data_bss_bytes':used,'pool_bytes':pool,'heap_bytes':0x01C72000-sym('_pool_end'),'soft_double':soft,'sha256':hashlib.sha256(image).hexdigest()}
(out/'target-report.json').write_text(json.dumps(rep,indent=2)+'\n'); print(json.dumps(rep,indent=2))
