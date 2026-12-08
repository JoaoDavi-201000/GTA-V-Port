#!/usr/bin/env python3
"""Stage locally built files for the user's own SD card. No game files are copied."""
from pathlib import Path
import argparse,shutil,struct,tomllib
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--nro",type=Path,required=True)
p.add_argument("--pack",type=Path,required=True)
p.add_argument("--out",type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[1]
if a.out.exists():p.error("Output directory already exists; select a new one.")
with a.nro.open("rb") as f:
 f.seek(16)
 if f.read(4)!=b"NRO0":p.error("Invalid NRO magic.")
with a.pack.open("rb") as f:
 header=f.read(8)
 if len(header)!=8 or header[:4]!=b"GDKP" or not 0<struct.unpack_from("<I",header,4)[0]<=100000:p.error("Invalid shader pack.")
profiles=[root/"perfis"/(name+".toml") for name in ("Performance","Equilibrio","Qualidade")]
for q in profiles:
 with q.open("rb") as f:tomllib.load(f)
a.out.mkdir(parents=True)
(a.out/"perfis").mkdir()
shutil.copy2(a.nro,a.out/"GTA-V-Port.nro")
shutil.copy2(a.pack,a.out/"shaders.pack")
for q in profiles:shutil.copy2(q,a.out/"perfis"/q.name)
print("Private staging folder:",a.out)
print("Copy to sdmc:/switch/GTA-V-Port/. Keep your own data and saves separately.")
