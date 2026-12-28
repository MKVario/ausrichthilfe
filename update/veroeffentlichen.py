#!/usr/bin/env python3
"""Neue Firmware fuer das Update aus der App bereitlegen.
Aufruf:  python3 update/veroeffentlichen.py ausrichthilfe|flatpanel <kompilierte .bin> "Was ist neu"
Die Version kommt aus FW_VERSION im Quelltext (vorher dort erhoehen)."""
import hashlib, json, pathlib, re, sys
W = pathlib.Path(__file__).resolve().parent
QUELLE = {'ausrichthilfe': 'firmware/src/main.cpp', 'flatpanel': 'flatpanel/firmware/src/main.cpp'}
geraet, bin_, neu = sys.argv[1:4]
version = int(re.search(r'FW_VERSION = (\d+)', (W.parent / QUELLE[geraet]).read_text(encoding='utf8')).group(1))
d = pathlib.Path(bin_).read_bytes()
assert d[0] == 0xE9 and 500_000 < len(d) <= 0x1E0000, 'keine passende App-.bin (nicht die merged-Datei nehmen)'
kennung = {'ausrichthilfe': b'AH;%d', 'flatpanel': b'FP;%d'}[geraet]
assert kennung in d, 'Das ist die Datei fuer das andere Geraet oder eine alte Version'
datei = f'{geraet}.bin'
(W / datei).write_bytes(d)
j = W / 'firmware.json'
liste = json.loads(j.read_text(encoding='utf8')) if j.exists() else {}
liste[geraet] = {'version': version, 'datei': datei, 'groesse': len(d), 'md5': hashlib.md5(d).hexdigest(), 'sha256': hashlib.sha256(d).hexdigest(), 'neu': neu}
j.write_text(json.dumps(liste, ensure_ascii=False, indent=1) + '\n', encoding='utf8')
print(geraet, version, len(d), 'Bytes')
