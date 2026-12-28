#!/usr/bin/env python3
"""Rebuild the embedded browser renderer from this release's desktop C++ sources.
Only the rigWasm field is replaced in the otherwise self-contained local HTML.
Needs Zig 0.14.1 on PATH or --zig. No downloads or network access.
"""
import argparse, base64, json, os, pathlib, re, subprocess, tempfile
here=pathlib.Path(__file__).resolve().parent;root=here.parent
ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--zig',default='zig')
ap.add_argument('--html',type=pathlib.Path,default=root/'PhotoCoatStudio.html');args=ap.parse_args()
with tempfile.TemporaryDirectory() as t:
    wasm=pathlib.Path(t)/'preview_rig.wasm';src=here/'preview_model.cpp'
    cmd=[args.zig,'c++','-target','wasm32-wasi','-std=c++20','-O2','-s','-fno-exceptions','-fno-rtti','-mexec-model=reactor','-I'+str(root/'src'),str(src),'-Wl,--export=skin_buffer','-Wl,--export=set_skin','-Wl,--export=draw_frame','-Wl,-z,stack-size=2097152','-Wl,--max-memory=67108864','-o',str(wasm)]
    subprocess.run(cmd,check=True);raw=wasm.read_bytes();assert raw[:4]==b'\0asm'
    s=args.html.read_text(encoding='utf-8');pat=r'(<script id="payload" type="application/json">)(.*?)(</script>)'
    m=re.search(pat,s,re.S);d=json.loads(m[2])
    assert 'rigWasm' in d and 'photos' in d
    d['rigWasm']=base64.b64encode(raw).decode('ascii')
    updated=s[:m.start(2)]+json.dumps(d,separators=(',',':'))+s[m.end(2):]
    tmp=args.html.with_suffix('.v113.new.html');tmp.write_text(updated,encoding='utf-8');os.replace(tmp,args.html)
    print(f'{len(raw)} byte embedded WASM, {args.html.name} updated.')
