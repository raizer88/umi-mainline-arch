import io
import os
import struct
import sys

if len(sys.argv) < 2:
    sys.exit(f"uso: {os.path.basename(sys.argv[0])} <boot.img> [destinazione]")
path = sys.argv[1]
outdir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(path) or ".", "out")

d = open(path, "rb").read()
print("file size", len(d))

if len(d) < 40 or d[:8] != b"ANDROID!":
    sys.exit(f"{path}: non sembra una boot image Android (magic {d[:8]!r})")

if len(d) < 1632:
    sys.exit(f"{path}: header troncato ({len(d)}/1632 byte)")

magic = d[:8]
hver = struct.unpack("<I", d[40:44])[0]
min_header = 1660 if hver >= 2 else 1648 if hver == 1 else 1632
if len(d) < min_header:
    sys.exit(f"{path}: header v{hver} troncato ({len(d)}/{min_header} byte)")
page = struct.unpack("<I", d[36:40])[0]
print("magic", magic, "page", page)
if page < 2048 or page & (page - 1):
    sys.exit(f"{path}: page_size non valido ({page}, serve una potenza di due >= 2048)")
if len(d) < page:
    sys.exit(f"{path}: file troncato ({len(d)} byte < page_size {page})")
ksize = struct.unpack("<I", d[8:12])[0]
kaddr = struct.unpack("<I", d[12:16])[0]
rsize = struct.unpack("<I", d[16:20])[0]
ssize = struct.unpack("<I", d[24:28])[0]
print("kernel_size", ksize, "kernel_addr", hex(kaddr), "ramdisk_size", rsize)

rec_size = 0
if hver >= 1:
    rec_size, rec_off, header_size = struct.unpack("<IQI", d[1632:1648])
    if header_size < min_header or header_size > page:
        sys.exit(f"{path}: header_size non valido ({header_size}, atteso fra {min_header} e {page})")
    if rec_size and (rec_off < page or rec_off + rec_size > len(d)):
        sys.exit(f"{path}: recovery_dtbo_offset oltre il file ({rec_off} + {rec_size} > {len(d)} byte)")
dtb_size = 0
if hver >= 2:
    dtb_size, dtb_addr = struct.unpack("<IQ", d[1648:1660])

# il boot header dichiara i size: su un'immagine tronca le slice si accorciano in
# silenzio; controlla header, offset e fine allineata di tutte le sezioni
# (second/recovery_dtbo/dtb comprese, anche se non vengono estratte) prima di scrivere.
sections = [("kernel", ksize), ("ramdisk", rsize), ("second", ssize)]
if hver >= 1:
    sections.append(("recovery_dtbo", rec_size))
if hver >= 2:
    sections.append(("dtb", dtb_size))
off = page
for name, size in sections:
    end = off + ((size + page - 1) // page) * page
    if off < page or end > len(d):
        sys.exit(f"{path}: sezione {name} oltre il file (offset {off}, size {size}, fine {end}, file {len(d)} byte)")
    if name == "kernel":
        kernel = d[off:off + size]
    elif name == "ramdisk":
        ramdisk = d[off:off + size]
    off = end

# il boot header dichiara ksize/rsize: su un'immagine tronca lo slice si accorcia in
# silenzio, quindi il confronto esplicito blocca la scrittura di file corti.
if len(kernel) != ksize:
    sys.exit(f"{path}: kernel troncato ({len(kernel)}/{ksize} byte)")
if len(ramdisk) != rsize:
    sys.exit(f"{path}: ramdisk troncato ({len(ramdisk)}/{rsize} byte)")

os.makedirs(outdir, exist_ok=True)
open(os.path.join(outdir, "kernel.bin"), "wb").write(kernel)
open(os.path.join(outdir, "ramdisk.bin"), "wb").write(ramdisk)


def kind(b):
    if b[:2] == b"\x1f\x8b":
        return "gzip"
    if b[:4] == b"\x28\xb5\x2f\xfd":
        return "zstd"
    if b[:4] == b"\x02\x21\x4c\x18":
        return "lz4"
    if b[:3] == b"\x5d\x00\x00":
        return "lzma"
    if b[:4] == b"\x04\x22\x4d\x18":
        return "lz4legacy"
    if b[0x38:0x3c] == b"ARMd":
        return "arm64 Image"
    if b[:4] == b"0707" or b[:6] == b"070701":
        return "cpio"
    return "unknown"


print("kernel:", kind(kernel), "ramdisk:", kind(ramdisk))
print("ramdisk head:", ramdisk[:16].hex())
