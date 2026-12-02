"""Wrap the verified position-independent ARM text in a bFLT v4 header."""
from pathlib import Path
import struct
import sys

text = Path(sys.argv[1]).read_bytes()
end = 64 + len(text)
header = struct.pack(">4s15I", b"bFLT", 4, 64, end, end, end, 4096,
                     end, 0, 1, 0, 0, 0, 0, 0, 0)
Path(sys.argv[2]).write_bytes(header + text)

