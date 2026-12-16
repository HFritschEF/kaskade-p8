#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Kaskade Raw: baut die App (nach MC-1 tools/build_target.py, dspaudio). Spielt nichts auf.
import json, os, re, subprocess, hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
os.chdir(root)
out=root/'build';out.mkdir(exist_ok=True)
tc=Path(os.environ['JIELI_TOOLCHAIN']).resolve()
def run(tool,*args):
    return subprocess.check_output([str(tc/tool),*map(str,args)],text=True,stderr=subprocess.STDOUT,timeout=120)
base=['-target','pi32v2','-ffunction-sections','-fno-builtin','-Wall','-Wno-unused-function']
fpu=['-mcpu=r3','-mfprev1','-ffp-contract=off','-cl-single-precision-constant']
inc=['-Ikaskade','-Ikaskade/shim','-Ifirmware/hal','-Ifirmware','-I../fm1/app']
kdefs=['-DKASKADE_RAW=1','-DKASKADE_SYNTH=1','-DMC_DUAL_CORE=1','-DKASKADE_VOICES_N=12']   # MC_DUAL_CORE: PC-Fenster der Wächter schließt .c1_text ein (fm1_guard.h)
try:
    version=run('pi32v2/bin/clang','--version')
    units=[('firmware/crt0.S','crt0',['-Os']),('firmware/hal/fm1_vec.S','vec',['-Os']),('firmware/hal/fm1_isr.S','isr',['-Os']),
           ('firmware/hal/fm1_cpu1.S','cpu1',['-Os']),
           ('kaskade/app.c','app',['-Os',*fpu,*inc,*kdefs]),
           ('kaskade/k_cpu1.c','k_cpu1',['-Os','-DMC_DUAL_CORE=1','-Ikaskade','-Ifirmware/hal']),
           ('firmware/update/ota_flash.c','ota_flash',['-Os','-Ifirmware/hal','-Isrc']),
           ('../fm1/app/kaskade.c','kaskade',['-O2',*fpu,*inc,*kdefs,'-Wno-error'])]
    objects=[]
    for source,name,flags in units:
        o=f'build/{name}.o'
        print(run('pi32v2/bin/clang',*base,*flags,'-c',source,'-o',o),end='');objects.append(o)
    print(run('pi32v2/bin/ld','-T','kaskade/app.ld',*objects,'-o','build/kaskade.elf'),end='')
    symbols=run('common/bin/objdump','-t','build/kaskade.elf')
    (out/'kaskade.symbols').write_text(symbols)
    (out/'kaskade.dis').write_text(run('common/bin/objdump','-d','build/kaskade.elf'))
    ram=run('common/bin/objdump','-d','-j','.ram_text','build/kaskade.elf')
    def sym(n):
        m=re.search(r'^([0-9a-f]+) .*\s'+re.escape(n)+r'$',symbols,re.M)
        if not m: raise RuntimeError('Missing symbol '+n)
        return int(m[1],16)
    image=bytearray()
    for section,load in [('.text',0x02000120),('.ram_text',sym('_rt_load')),('.c1_text',sym('_c1_load')),('.data',sym('_data_load'))]:
        if section=='.c1_text' and sym('_c1_end')==sym('_c1_start'): continue
        dest=f'build/{section[1:]}.bin'
        run('common/bin/objcopy','-O','binary','-j',section,'build/kaskade.elf',dest)
        data=Path(dest).read_bytes();off=load-0x02000120
        if not data: continue
        if off<len(image) or off%4: raise RuntimeError('Invalid load layout')
        image.extend(b'\xff'*(off-len(image)));image.extend(data)
    image.extend(b'\xff'*(-len(image)%4))
    assert sym('_start')==0x02000120 and image[:4]==bytes.fromhex('04818000'), 'Invalid entry'
    assert len(image)<=0x8dfbc, 'Flash app slot overflow'
    assert not re.search(r'\bcall\b',ram), 'Flash-off RAM code contains calls'
    used=sym('_bss_end')-0x01c08000; pool=sym('_pool_end')-sym('_pool_start')
    assert used<=98304 and pool<=0x54000-8192, 'RAM headroom violation'
    assert sym('_rt_end')-sym('_rt_start')<=0x6000, 'RAM code overflow'
    idle=run('common/bin/objdump','-d','-j','.c1_text','build/kaskade.elf')
    (out/'c1.dis').write_text(idle)
    calls=[l for l in idle.splitlines() if re.search(r'\bcall\b',l)]
    assert calls and all(re.search(r'\bcall r\d+\b',l) for l in calls), 'CPU1 RAM loop: only indirect XIP calls'
    assert sym('_c1_start')>=sym('_rt_end') and sym('_c1_end')<=0x01c06000
    soft=[n for n in ('__adddf3','__muldf3','__divdf3','__extendsfdf2','__truncdfsf2') if re.search(r'\s'+n+r'$',symbols,re.M)]
    (out/'mc-1.app.bin').write_bytes(image)
    report={'status':'Kaskade Raw Phase A; pi32v2 compiled','app_bytes':len(image),'app_limit':0x8dfbc,'data_bss_bytes':used,
            'pool_bytes':pool,'pool_limit':0x54000-8192,'ram_text_bytes':sym('_rt_end')-sym('_rt_start'),
            'cpu1_ram_text_bytes':sym('_c1_end')-sym('_c1_start'),'soft_double':soft,
            'sha256':hashlib.sha256(image).hexdigest(),'compiler':version.splitlines()[0]}
    (out/'target-report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
except subprocess.CalledProcessError as e:
    print(e.output);raise SystemExit(e.returncode)
