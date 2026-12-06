"""Schneidet einen Ausschnitt aus einer 16-Bit-Mono-WAV.

Aufruf: python wavschnitt.py <ein.wav> <aus.wav> <start_s> <ende_s>
Gebraucht, um aus einem Mitschnitt genau das Lied herauszuloesen, das untersucht
werden soll - ein Spotify-Mitschnitt enthaelt sonst auch den Anfang des naechsten.
"""
import struct
import sys


def lies_wav(pfad):
    with open(pfad, "rb") as f:
        d = f.read()
    assert d[:4] == b"RIFF" and d[8:12] == b"WAVE", "keine WAV-Datei"
    p = 12
    fmt = None
    daten = None
    while p + 8 <= len(d):
        kid = d[p:p + 4]
        ksz = struct.unpack("<I", d[p + 4:p + 8])[0]
        inhalt = d[p + 8:p + 8 + ksz]
        if kid == b"fmt ":
            fmt = struct.unpack("<HHIIHH", inhalt[:16])
        elif kid == b"data":
            daten = inhalt
        p += 8 + ksz + (ksz & 1)
    assert fmt and daten is not None, "fmt oder data fehlt"
    return fmt, daten


def schreib_wav(pfad, fmt, daten):
    kanaele, sr, bits = fmt[1], fmt[2], fmt[5]
    byterate = sr * kanaele * bits // 8
    block = kanaele * bits // 8
    kopf = (b"RIFF" + struct.pack("<I", 36 + len(daten)) + b"WAVE"
            + b"fmt " + struct.pack("<IHHIIHH", 16, 1, kanaele, sr, byterate, block, bits)
            + b"data" + struct.pack("<I", len(daten)))
    with open(pfad, "wb") as f:
        f.write(kopf + daten)


ein, aus, start, ende = sys.argv[1], sys.argv[2], float(sys.argv[3]), float(sys.argv[4])
fmt, daten = lies_wav(ein)
kanaele, sr, bits = fmt[1], fmt[2], fmt[5]
block = kanaele * bits // 8
a = int(start * sr) * block
b = int(ende * sr) * block
b = min(b, len(daten))
schreib_wav(aus, fmt, daten[a:b])
print("%s: %.1f s -> %s (%.1f bis %.1f s, %d Hz, %d Bit)"
      % (ein.split("\\")[-1], len(daten) / block / sr, aus.split("\\")[-1], start, ende, sr, bits))
