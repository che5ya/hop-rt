"""Keep the ARM base relocations ahead of NSIS's resizable .ndata and .rsrc."""
from pathlib import Path
import struct
import sys

path = Path(sys.argv[1])
pe = bytearray(path.read_bytes())
nt = struct.unpack_from("<I", pe, 60)[0]
count = struct.unpack_from("<H", pe, nt + 6)[0]
opt = nt + 24
first = opt + struct.unpack_from("<H", pe, nt + 20)[0]
alignment = struct.unpack_from("<I", pe, opt + 32)[0]
sections = {bytes(pe[h:h+8]).rstrip(b"\0"): h for h in range(first, first + count * 40, 40)}

def section(header):
    return struct.unpack_from("<IIII", pe, header + 8)  # virtual size/RVA, raw size/file offset

slot, variables, resources, tail = [sections[n] for n in (b".hfixup", b".ndata", b".rsrc", b".reloc")]
assert slot < variables < resources < tail == first + (count-1)*40
_, slot_rva, capacity, slot_file = section(slot)
_, tail_rva, tail_raw, tail_file = section(tail)
rva, size = struct.unpack_from("<II", pe, opt + 96 + 5*8)
assert rva == tail_rva and 0 < size <= min(capacity, tail_raw)
assert tail_file + tail_raw == len(pe), "expected stripped stub without overlay"
pe[slot_file:slot_file+size] = pe[tail_file:tail_file+size]
# makensis moves sections following .ndata but updates only the resource
# directory. The new .reloc occupies our link-time reservation, so both
# absolute addends and unwind addresses retain their original linked RVAs.
pe[slot:slot+8] = b".reloc\0\0"
pe[slot+36:slot+40] = pe[tail+36:tail+40]
# Keep the link-time reservation's full virtual size. makensis computes
# SizeOfImage by summing aligned section sizes after growing .ndata.
struct.pack_into("<II", pe, opt+96+5*8, slot_rva, size)
struct.pack_into("<H", pe, nt+6, count-1)
pe[tail:tail+40] = bytes(40)
rsz, rrva, _, _ = section(resources)
struct.pack_into("<I", pe, opt+56, (rrva+rsz+alignment-1)//alignment*alignment)
initialized = struct.unpack_from("<I", pe, opt+8)[0]
struct.pack_into("<I", pe, opt+8, initialized-tail_raw)
struct.pack_into("<I", pe, opt+64, 0)
path.write_bytes(pe[:tail_file])
