#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Turn audited SDK paths into a build-time table. Do not copy .ko files."""
import argparse, json, re
from pathlib import Path

ap=argparse.ArgumentParser()
ap.add_argument("closure",type=Path)
ap.add_argument("modroot",type=Path)
ap.add_argument("out",type=Path)
args=ap.parse_args()
j=json.loads(args.closure.read_text(encoding="utf-8"))
if j["missing_deps"] or j["cycle_breaks"] or len(j["ordered"])!=j["count"]:
    raise ValueError("unresolved hard dependencies, cycle or bad count")
root=args.modroot.resolve(strict=True)
seen=set()
lines=[]
for row in j["ordered"]:
    p=row["relpath"]
    if row["source"]!="vendor_boot" or not re.fullmatch(r"lib/modules/[a-zA-Z0-9_./+-]+\.ko",p):
        raise ValueError(p)
    rel=p[len("lib/modules/"):]
    if len(rel)>294 or any(i in ("",".","..") for i in rel.split("/")):
        raise ValueError(rel)
    src=(root/rel).resolve(strict=True)
    name=src.name
    if (not src.is_relative_to(root) or not src.is_file() or name in seen or
        src.stat().st_size!=row["size"] or name in ("kmod_protect.ko","xring-xhci-hcd.ko")):
        raise ValueError(p)
    seen.add(name)
    lines.append('    "' + rel + '",')
if not {"hwid.ko","xr_ufs.ko","dw_wdt.ko","xring-dwc3.ko","xring_usb.ko"}<=seen:
    raise ValueError('incomplete O80 subset')
args.out.write_text("// O80 offline path check only. Review soft dependencies before deployment.\n"+"\n".join(lines)+"\n",encoding="ascii")
print("checked",len(lines),"vendor_boot module paths. Unresolved soft dependencies:",len(j["missing_softdeps"]))
