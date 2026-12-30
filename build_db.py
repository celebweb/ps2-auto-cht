import os
import re
import struct
import zlib

CHT_FOLDER = "ws_repo"
OUTPUT_HEADER = "cheats_db.h"

VALID_PREFIXES = (
    "SLUS", "SCUS", "SLES", "SCES", "SLPM", "SLPS", "SCPS",
    "SLAJ", "SCAJ", "SLKA", "SCKA", "SIPS", "PAPX", "PBPX", "PCPX"
)

games = {}
ignored = []
id_pattern = re.compile(r'^([A-Z]{4}_\d{3}\.\d{2})\.cht$', re.IGNORECASE)

def clean_cht_content(raw_text):
    text = raw_text.lstrip('\ufeff').replace('\x00', '')
    text = text.replace('\r\n', '\n').replace('\r', '\n')
    lines = [line.rstrip() for line in text.split('\n') if line.strip()]
    return "\n".join(lines) + "\n" if lines else ""

for root, _, files in os.walk(CHT_FOLDER):
    if "BROKEN" in root.upper():
        continue
    for fname in files:
        if not fname.lower().endswith(".cht"):
            continue
        match = id_pattern.match(fname)
        if match:
            gid = match.group(1).upper()
            if not gid.startswith(VALID_PREFIXES):
                ignored.append(fname)
                continue
            fpath = os.path.join(root, fname)
            with open(fpath, "r", encoding="utf-8", errors="ignore") as f:
                cleaned = clean_cht_content(f.read())
            if cleaned:
                games[gid] = cleaned
        else:
            ignored.append(fname)

sorted_ids = sorted(games.keys())
data_blob = bytearray()
index_blob = bytearray()

for gid in sorted_ids:
    raw_bytes = games[gid].encode("utf-8")
    comp_bytes = zlib.compress(raw_bytes, level=9)
    offset = len(data_blob)
    data_blob.extend(comp_bytes)
    id_padded = gid.encode("ascii").ljust(12, b'\x00')[:12]
    index_blob.extend(struct.pack("<12sIII", id_padded, offset, len(comp_bytes), len(raw_bytes)))

final_bin = struct.pack("<I", len(sorted_ids)) + index_blob + data_blob

with open(OUTPUT_HEADER, "w", encoding="utf-8") as out:
    out.write("#ifndef CHEATS_DB_H\n#define CHEATS_DB_H\n\n")
    out.write(f"const unsigned int cheats_db_size = {len(final_bin)};\n")
    out.write("const unsigned char cheats_db[] = {\n")
    for i in range(0, len(final_bin), 16):
        chunk = ", ".join(f"0x{b:02x}" for b in final_bin[i:i+16])
        out.write(f"    {chunk},\n")
    out.write("};\n\n#endif\n")

print(f"Listo: {len(sorted_ids)} juegos empaquetados ({len(final_bin) / 1024:.1f} KB totales).")
if ignored:
    print(f"Archivos .cht ignorados por formato no estandar ({len(ignored)}): {', '.join(ignored[:10])}")
