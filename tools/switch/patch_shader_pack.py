#!/usr/bin/env python3
"""Read and update legacy GDKP shader packs without changing their ABI.
Only replace existing BDK3 entries, preserving the shader stage and every other payload.
An overlay contains only replacements and is optional with a compatible runtime.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

ENTRY = struct.Struct("<44sII")
HEADER = struct.Struct("<4sIII")
NAME = re.compile(r"[A-Za-z0-9_.-]{1,43}")
MAX_BLOB = 16 * 1024 * 1024

def sha(data):
    return hashlib.sha256(data).hexdigest()

def decode_blob(blob):
    if not 16 <= len(blob) <= MAX_BLOB:
        raise ValueError("BDK3 size")
    magic, stage, gs, ds = HEADER.unpack_from(blob)
    if magic != b"BDK3" or stage not in (0, 3, 4, 5) or not gs or ds < 64 or 16 + gs + ds != len(blob):
        raise ValueError("BDK3 header")
    glsl = blob[16:16+gs]
    dksh = blob[16+gs:]
    magic, header, control, code, off, count = struct.unpack_from("<4s5I", dksh)
    if magic != b"DKSH" or header != 24 or control + code != len(dksh) or control < header or not code or count != 1 or off < header or off + 24 > control:
        raise ValueError("DKSH bounds")
    ty, entry = struct.unpack_from("<II", dksh, off)
    if ty != {0:0, 3:2, 4:1, 5:5}[stage] or entry >= code:
        raise ValueError("DKSH stage/entry")
    return stage, glsl, dksh

def read_pack(path):
    data = Path(path).read_bytes()
    if len(data) < 8 or data[:4] != b"GDKP":
        raise ValueError("GDKP magic")
    count, = struct.unpack_from("<I", data, 4)
    start = 8 + count * ENTRY.size
    if not 0 < count <= 100000 or start > len(data):
        raise ValueError("GDKP index")
    result = {}
    ranges = []
    for i in range(count):
        field, off, size = ENTRY.unpack_from(data, 8 + ENTRY.size * i)
        if b"\0" not in field:
            raise ValueError("unterminated name")
        name = field.split(b"\0",1)[0].decode("ascii")
        if not NAME.fullmatch(name) or name in result or off < start or off + size > len(data):
            raise ValueError("GDKP entry")
        if name.endswith(".indirect"):
            if size: raise ValueError("marker payload")
        elif name.endswith(".spv") and size:
            decode_blob(data[off:off+size])
        else:
            raise ValueError("unknown entry")
        result[name] = data[off:off+size]
        if size: ranges.append((off, off+size))
    ranges.sort()
    if any(a[1] > b[0] for a,b in zip(ranges, ranges[1:])):
        raise ValueError("overlap")
    return result

def pack_bytes(entries):
    if not entries or len(entries)>100000:
        raise ValueError("entry count")
    offset = 8 + ENTRY.size * len(entries)
    index = bytearray()
    payload = bytearray()
    for name,blob in entries.items():
        if not NAME.fullmatch(name): raise ValueError("name")
        if offset+len(blob)>0xffffffff: raise ValueError("pack too large")
        index += ENTRY.pack(name.encode(),offset,len(blob))
        payload += blob
        offset += len(blob)
    return b"GDKP" + struct.pack("<I",len(entries)) + index + payload

def publish_new(path, entries):
    path=Path(path)
    if path.exists(): raise FileExistsError(path)
    path.parent.mkdir(parents=True,exist_ok=True)
    fd,tmp=tempfile.mkstemp(prefix=path.name+".",dir=path.parent)
    try:
        with os.fdopen(fd,"wb") as f:
            f.write(pack_bytes(entries))
            f.flush()
            os.fsync(f.fileno())
        if read_pack(tmp)!=entries: raise ValueError("readback mismatch")
        # No-clobber publish: never overwrite a prior pack or base.
        os.link(tmp,path)
    finally:
        os.unlink(tmp)

def replace(base, replacements):
    result=dict(base)
    for name,blob in replacements.items():
        if name not in base or not name.endswith(".spv"):
            raise ValueError("replacement must target existing shader")
        if decode_blob(blob)[0] != decode_blob(base[name])[0]:
            raise ValueError("stage change")
        result[name]=blob
    return result

# A2M diagnostic: spatially decorrelate the parity order between 2x2 tiles while preserving
# exactly the same four threshold offsets and the same number of passing pixels for constant alpha.
# Not a claim of guest equivalence, or a general-purpose bug fix.
A2M = re.compile(rb"(uvec2\s+(_[0-9]+)\s*=\s*)uvec2\(gl_FragCoord\.xy\)\s*&\s*uvec2\(1u\);")
def decorrelate(glsl):
    matches=list(A2M.finditer(glsl))
    if len(matches)!=1 or glsl.count(b"g_UboShared.v[33].y >>")!=1:
        raise ValueError("not the expected alpha-to-mask branch")
    m=matches[0]
    if b"g_UboShared.v[39].x & 64u" not in glsl[max(0,m.start()-160):m.start()]:
        raise ValueError("coverage flag not found")
    prefix=m.group(1)
    # All values are unsigned; the XOR maps each 2x2 tile bijectively to its original offsets.
    expr=(b"((uvec2(gl_FragCoord.xy) & uvec2(1u)) ^ "
          b"uvec2((((uint(gl_FragCoord.x) >> 1u) * 1664525u ^ "
          b"(uint(gl_FragCoord.y) >> 1u) * 1013904223u) >> 12u) & 1u, "
          b"(((uint(gl_FragCoord.x) >> 1u) * 1664525u ^ "
          b"(uint(gl_FragCoord.y) >> 1u) * 1013904223u) >> 19u) & 1u));")
    return glsl[:m.start()]+prefix+expr+glsl[m.end():]

def main():
    p=argparse.ArgumentParser()
    p.add_argument("base",type=Path)
    p.add_argument("output",type=Path)
    p.add_argument("--overlay",type=Path)
    p.add_argument("--replace",action="append",default=[],metavar="NAME=BDK3_FILE")
    p.add_argument("--a2m",nargs="+",metavar="PS_HASH")
    p.add_argument("--uam",default="/opt/devkitpro/tools/bin/uam")
    p.add_argument("--evidence",type=Path,required=True)
    a=p.parse_args()
    if any(x.exists() for x in [a.output,a.evidence]+([a.overlay] if a.overlay else [])):
        raise FileExistsError("output already exists")
    base=read_pack(a.base)
    repl={}
    for item in a.replace:
        name,path=item.split("=",1)
        if name in repl: raise ValueError("duplicate replacement")
        repl[name]=Path(path).read_bytes()
    if a.a2m:
        hashes=set(a.a2m)
        if any(not re.fullmatch("[0-9A-F]{16}",h) for h in hashes):
            raise ValueError("invalid shader hash")
        with tempfile.TemporaryDirectory() as td:
            td=Path(td)
            for name,blob in base.items():
                if not name.startswith("ps_") or name[3:19] not in hashes: continue
                if name in repl: raise ValueError("duplicate replacement")
                stage,gl,old=decode_blob(blob)
                if stage!=4: raise ValueError("not fragment")
                gl=decorrelate(gl)
                src=td/(name+".frag")
                dst=td/(name+".dksh")
                src.write_bytes(gl)
                subprocess.run([a.uam,"-s","frag","-o",str(dst),str(src)],check=True,
                               env={**os.environ,"UAM_BANJO_FLAGS":"0"})
                dk=dst.read_bytes()
                repl[name]=HEADER.pack(b"BDK3",stage,len(gl),len(dk))+gl+dk
                decode_blob(repl[name])
                print("compiled",name,flush=True)
        if hashes!={n[3:19] for n in repl if n.startswith("ps_")}:
            raise ValueError("requested shader missing")
    if not repl: raise ValueError("no replacements")
    final=replace(base,repl)
    publish_new(a.output,final)
    if a.overlay: publish_new(a.overlay,repl)
    receipt={"base_sha256":sha(a.base.read_bytes()),"output_sha256":sha(a.output.read_bytes()),
             "entries":len(final),"unchanged":sum(base[k]==v for k,v in final.items()),
             "replacements":{k:{"before":sha(base[k]),"after":sha(v),"bytes":len(v)} for k,v in repl.items()},
             "overlay_sha256":sha(a.overlay.read_bytes()) if a.overlay else None,
             "diagnostic_not_verified_on_hardware":bool(a.a2m)}
    with a.evidence.open("x",encoding="utf-8") as f: json.dump(receipt,f,indent=2)
    print(json.dumps(receipt,indent=2))

if __name__=="__main__": main()

