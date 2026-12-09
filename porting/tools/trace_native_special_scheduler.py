"""Small mmap-based retail ELF reference trace for special scheduler evidence."""
from pathlib import Path
import mmap
import re
import struct
import subprocess

BASE = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so")
OBJDUMP = "C:/Program Files/LLVM/bin/llvm-objdump.exe"

with BASE.open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
    phoff = struct.unpack_from("<I", data, 28)[0]
    entsize, count = struct.unpack_from("<HH", data, 42)
    segments = [struct.unpack_from("<8I", data, phoff+i*entsize) for i in range(count)]
    def cstring(addr):
        for typ, off, va, _, size, _, flags, _ in segments:
            if typ == 1 and va <= addr < va+size:
                pos = off+addr-va
                end = data.find(b"\0", pos, min(pos+128, off+size))
                if end >= 0:
                    return data[pos:end].decode("ascii", errors="replace")
        return ""
    # ConVar's parent pointer is at object+0x1c on the retail ELF.
    for address in (0xff33bc, 0xff22bc, 0xfefafc, 0xfef43c, 0xfef49c, 0xff045c):
        print(f"ConVar parent {address:#x}")
        for field in (address-0x1c, address):
            pattern = re.compile(re.escape(struct.pack("<I", field)))
            for typ, off, va, _, size, _, flags, _ in segments:
                if typ != 1 or not flags & 1:
                    continue
                for match in pattern.finditer(data, off, off+size):
                    site = va+match.start()-off
                    # The static initializer region contains constructor
                    # argument pushes and references to the object.
                    if not 0x365810 <= site < 0x460000:
                        continue
                    p = match.start()
                    if data[p-3:p] == bytes.fromhex('c70424') and data[p-11:p-7] == bytes.fromhex('c7442404') and data[p-19:p-15] == bytes.fromhex('c7442408'):
                        name = cstring(struct.unpack_from('<I', data, p-7)[0])
                        default = cstring(struct.unpack_from('<I', data, p-15)[0])
                        print(f'  {site-3:#x}: {name} = {default}')
                        continue
                    start = max(off, match.start()-96)
                    stop = min(off+size, match.start()+96)
                    strings = []
                    for pos in range(start, stop-4):
                        value = struct.unpack_from("<I", data, pos)[0]
                        if 0xb00000 <= value < 0xe00000:
                            s = cstring(value)
                            if re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{6,80}", s) and s not in strings:
                                strings.append(s)
                    print(f"  {site:#x}: {strings}")
