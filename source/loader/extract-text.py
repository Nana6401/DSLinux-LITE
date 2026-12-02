import struct
from pathlib import Path
import sys
for file in sys.argv[1:]:
    raw = Path(file).read_bytes()
    h = struct.unpack_from("<16sHHIIIIIHHHHHH", raw)
    print(file, "entry", hex(h[4]))
    sections = [struct.unpack_from("<10I", raw, h[6] + i*h[11]) for i in range(h[12])]
    names = raw[sections[h[13]][4]:]
    for s in sections:
        name = names[s[0]:].split(b"\0",1)[0].decode()
        print(name, hex(s[3]), s[5])
        if name == ".text":
            Path(file).with_suffix(".bin").write_bytes(raw[s[4]:s[4]+s[5]])
