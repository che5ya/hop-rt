"""Check the portable program's target, minimum OS, and packaged dependencies."""
from pathlib import Path
import re
import struct
import subprocess
import sys

exe = Path(sys.argv[1])
data = exe.read_bytes()
pe = struct.unpack_from("<I", data, 0x3c)[0]
optional = pe+24
def field(offset, fmt):
    return struct.unpack_from(fmt, data, optional+offset)
assert data[pe:pe+4] == b"PE\0\0"
assert struct.unpack_from("<H",data,pe+4)[0] == 0x1c4, "expected ARMNT"
assert field(0,"<H") == (0x10b,), "expected PE32"
assert field(40,"<HH") == (6,3), "minimum OS"
assert field(48,"<HH") == (6,3), "minimum subsystem"
assert field(68,"<H") == (2,), "expected Windows GUI"
assert field(96+4*8,"<II") == (0,0), "unexpected Authenticode signature"
# Check all nonempty RVA directories and raw sections. A movable resource
# section in the installer can otherwise overlap the Thumb relocation table.
nsections = struct.unpack_from("<H",data,pe+6)[0]
first = optional + struct.unpack_from("<H",data,pe+20)[0]
sections = [struct.unpack_from("<IIII",data,first+i*40+8) for i in range(nsections)]
ranges = sorted((raw,raw+size) for vs,va,size,raw in sections if size)
assert all(va+max(vs,rs) <= field(56,"<I")[0] for vs,va,rs,raw in sections), "image size truncates a section"
assert all(end <= len(data) for _,end in ranges)
assert all(left[1] <= right[0] for left,right in zip(ranges,ranges[1:])), "overlapping raw sections"
for index in range(16):
    rva,size = field(96+8*index,"<II")
    if size and index != 4:
        assert any(va <= rva and rva+size <= va+max(vs,rs) for vs,va,rs,raw in sections), (index,hex(rva))
reloc, reloc_size = field(96+5*8, "<II")
assert reloc and reloc_size and field(70, "<H")[0] & 0x40, "expected dynamic base relocations"
output = subprocess.check_output(["llvm-readobj","--coff-imports",str(exe)],text=True)
dlls = sorted(set(re.findall(r"^  Name: (.*)$",output,re.M)))
forbidden = {"webview2loader.dll","libunwind.dll","libc++.dll","ucrtbase.dll","libwinpthread-1.dll"}
for lib in dlls:
    assert lib.lower() not in forbidden and not lib.lower().startswith(("api-ms-win-crt","vcruntime")), lib
print("ARMNT / PE32 / GUI / OS 6.3 / unsigned")
print("DLLs:", ", ".join(dlls))
