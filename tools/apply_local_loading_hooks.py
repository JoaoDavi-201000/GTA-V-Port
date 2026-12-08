#!/usr/bin/env python3
"""Apply port-authored loading hooks to locally generated TU27 files."""
from pathlib import Path
import hashlib,json,sys
root=Path(__file__).resolve().parents[1]
folder=Path(sys.argv[1]) if len(sys.argv)>1 else root/"gtav/generated/default"
recipe=json.loads((root/"tools/local_loading_hooks.json").read_text())
sha=lambda b:hashlib.sha256(b).hexdigest()
pending=[]
for name,item in recipe.items():
 p=folder/name
 old=p.read_bytes()
 if sha(old)==item["after"]:continue
 if sha(old)!=item["before"]:raise SystemExit("Different codegen revision; no changes applied: "+name)
 lines=old.splitlines(keepends=True)
 for i,insertions in reversed(item["insertions"]):lines[i:i]=[x.encode() for x in insertions]
 data=b"".join(lines)
 if sha(data)!=item["after"]:raise SystemExit("Hook verification failed: "+name)
 pending.append((p,data))
for p,data in pending:
 tmp=p.with_suffix(".cpp.port-tmp")
 with tmp.open("xb") as f:f.write(data)
 tmp.replace(p)
print("Verified loading hooks:",len(recipe),"files;",len(pending),"updated.")
