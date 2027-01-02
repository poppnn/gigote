"""Teste releve.py sans carte : python test_releve.py"""
import struct
from types import SimpleNamespace as Port

from releve import PART, check_board, decode, find_port


def rec(ms, ax=8192):  # mêmes positions que struct Rec de src/releve.h, une valeur différente par champ
    return struct.pack("<I", ms) + struct.pack("<3h", ax, -4096, 2048) + struct.pack("<3h", 64, -128, 32) + struct.pack("<2h", 250, -700)


values = [1, -0.5, 0.25, 1, -2, 0.5, 0.25, -0.7]
blank = b"\xff" * 20
data = rec(1000) + rec(1050) + rec(5000) + rec(40) + blank + rec(60)  # pause, redémarrage, puis fin
assert decode(data) == [[1, 1, *values], [1, 1.05, *values], [2, 5, *values], [3, 0.04, *values]]
assert decode(blank) == decode(b"") == []
# carte à l'envers au deuxième trajet : seule sa position affichée change de signe
assert decode(rec(1000) + rec(40, -8192)) == [[1, 1, *values], [2, 0.04, -1, *values[1:6], -0.25, 0.7]]

board, other, bluetooth = Port(device="COM9", vid=0x303A), Port(device="COM4", vid=0x303A), Port(device="COM29", vid=None)
assert find_port([bluetooth, board]) == "COM9"
for ports in [bluetooth], [board, other]:
    try:
        find_port(ports)
    except SystemExit:
        continue
    raise AssertionError(f"port choisi au hasard parmi {ports}")
check_board(b"\xaaP" + bytes(30) + PART + b"spiffs")
m5dial = struct.pack("<HBBII", 0x50AA, 0, 0x10, 0x10000, 0x300000) + struct.pack("<HBBII", 0x50AA, 0, 0x11, 0x310000, 0x300000)
try:
    check_board(m5dial)
except SystemExit:
    print("ok")
else:
    raise AssertionError("un M5Dial serait effacé")
