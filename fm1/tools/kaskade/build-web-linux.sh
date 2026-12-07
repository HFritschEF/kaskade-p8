#!/bin/bash
# Baut den Browser-Simulator von FM1 Open unter Linux (entspricht tools/Build-Web.ps1 -LocalPreview)
set -e
ROOT=${1:-$(cd "$(dirname "$0")/../.." && pwd)}; W=${FM1_WASI_SDK:?FM1_WASI_SDK auf ein entpacktes WASI SDK 27 setzen}
OUT=$ROOT/build/preview; mkdir -p $OUT
cd $ROOT
SRC=$( (find app web third_party/synth -type f -name '*.c' 2>/dev/null | grep -v '^app/board/' | LC_ALL=C sort) )
INC="-Iweb/engine -Iweb/synth -Ithird_party/synth -Isdk/include -Iapp/synth -Iapp"
$W/bin/clang --sysroot=$W/share/wasi-sysroot -std=c11 -O2 -fwrapv -fno-fast-math -ffp-contract=off \
  -DFM1_HOST_TEST -DFM1_OPEN_WEB -Wall -Wextra -Werror -Wno-unused-function -Wno-array-parameter -mexec-model=reactor \
  $INC $SRC -Wl,--strip-all -Wl,-z,stack-size=131072 -Wl,--initial-memory=4194304 -Wl,--max-memory=33554432 -o $OUT/simulator.wasm
python3 - "$ROOT" <<'PY'
import sys,base64,hashlib,json,re,os
r=sys.argv[1];w=open(r+'/build/preview/simulator.wasm','rb').read()
ver=re.search(r'#define FM1_RELEASE_VERSION "(V\d+)"',open(r+'/app/version.h').read()).group(1)
sim=json.dumps({'schema':1,'release_version':ver,'sha256':hashlib.sha256(w).hexdigest(),'source_sha256':'local','sample_bank':'synthesized-demo','data':base64.b64encode(w).decode()},separators=(',',':'))
h=open(r+'/sdk/Update.html.in',encoding='utf-8').read()
h=re.sub(r'<a\b[^>]*href="/\*FM1_SOURCE_URL\*/"[^>]*>(.*?)</a>',r'<span>\1 (local preview)</span>',h)
import html
rep={'/*FM1_SOURCE_URL*/':'','/*FM1_PAYLOAD*/':'const FM1_PACKAGE = null;','/*FM1_SIMULATOR*/':'const FM1_SIMULATOR = '+sim+';',
 '/*FM1_I18N*/':open(r+'/sdk/I18n.js',encoding='utf-8').read(),'/*FM1_SCRIPT*/':open(r+'/sdk/WebUpdate.js',encoding='utf-8').read(),
 '/*FM1_SIM_SCRIPT*/':open(r+'/sdk/Simulator.js',encoding='utf-8').read(),'/*FM1_SAMPLE_SCRIPT*/':open(r+'/sdk/Samples.js',encoding='utf-8').read()}
notes='APP: GPLv3 with the FM1 SDK linking exception; no warranty. Local preview.'
for f in ['THIRD_PARTY.md','LICENSE.md']: notes+='\n===== '+f+' =====\n'+open(r+'/'+f,encoding='utf-8').read()
rep['/*FM1_NOTICES*/']=html.escape(notes)
for k,v in rep.items(): h=h.replace(k,v)
assert not re.search(r'/\*FM1_[A-Z_]+\*/',h)
open(r+'/build/preview/index.html','w',encoding='utf-8').write(h)
print('preview',len(w),'bytes wasm')
PY
