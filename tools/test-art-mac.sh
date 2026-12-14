#!/bin/bash
# Optional live test. Only the sample artist and album are sent.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -f "$work"/{apple,deezer}.{jpg,json}; rmdir "$work"' EXIT
curl -fLsS --max-time 20 'https://itunes.apple.com/search?term=Daft+Punk+Random+Access+Memories&media=music&entity=album&country=US&limit=5' -o "$work/apple.json"
curl -fLsS --max-time 20 'https://api.deezer.com/search/album?q=Daft+Punk+Random+Access+Memories&limit=5' -o "$work/deezer.json"
python3 - "$work" <<'PY'
import json, pathlib, subprocess, sys
folder = pathlib.Path(sys.argv[1])
for name in ('apple','deezer'):
    data = json.loads((folder/(name+'.json')).read_text())
    if name == 'apple':
        url = data['results'][0]['artworkUrl100'].replace('100x100','200x200')
    else:
        url = data['data'][0]['cover_medium']
    subprocess.run(['curl','-fLsS','--max-time','20','--proto','=https',url,'-o',str(folder/(name+'.jpg'))],check=True)
PY
tools/test-mac.sh "$work"
