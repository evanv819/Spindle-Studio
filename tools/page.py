"""Embed the companion page in flash. No filesystem or build-time npm dependency."""
import gzip
from pathlib import Path
base=Path(__file__).resolve().parents[1]
out=base/'include'/'studio_web.h'
raw=gzip.compress((base/'web'/'index.html').read_bytes(),compresslevel=9,mtime=0)
payload='#pragma once\nstatic const unsigned char studio_web[] = {\n'
payload+=''.join(','.join(str(x) for x in raw[i:i+24])+',\n' for i in range(0,len(raw),24))+'};\n'
if not out.exists() or out.read_text()!=payload: out.write_text(payload)
