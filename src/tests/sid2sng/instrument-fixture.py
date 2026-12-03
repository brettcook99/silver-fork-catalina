"""Write an original PSID test player; no downloaded SID music is required."""
import struct
import sys
from pathlib import Path

code = bytearray()


def emit(*values):
    code.extend(values)


def store(address, value):
    emit(0xa9, value, 0x8d, address & 255, address >> 8)


store(0x02, 0)
store(0xd400, 0x68)
store(0xd401, 0x11)
store(0xd402, 0x57)
store(0xd403, 4)
store(0xd405, 0x08)
store(0xd406, 0xf8)
store(0xd417, 0x21)
store(0xd418, 0x1f)
store(0xd416, 0x40)
store(0xd404, 0x21)
emit(0x60)
play = 0x1000 + len(code)
emit(0xe6, 2, 0xa5, 2, 0x29, 0x7f, 0xc9, 0, 0xd0, 6)
store(0xd404, 0x20)  # Every 128th frame: gate off
emit(0x60)
emit(0xc9, 1, 0xd0, 5)
store(0xd404, 0x21)  # Next frame: saw, gate on
emit(0xc9, 40, 0xd0, 5)
store(0xd404, 0x41)  # Pulse after forty ticks, beyond the song import's cap
emit(0xee, 0x02, 0xd4, 0xee, 0x16, 0xd4, 0x60)  # Pulse + filter sweep
header = bytearray(124)
header[:4] = b'PSID'
struct.pack_into('>7HI', header, 4, 2, 124, 0x1000, 0x1000, play, 1, 1, 0)
header[22:38] = b'Capture fixture!'
Path(sys.argv[1]).write_bytes(header + code)
struct.pack_into('>H', header, 118, 8)  # PSID clock flags: NTSC
Path(sys.argv[1]).with_name('captured-ntsc.sid').write_bytes(header + code)
Path(sys.argv[1]).with_name('invalid.sid').write_bytes(b'PSID\x00\x02')
