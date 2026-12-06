# -*- coding: utf-8 -*-
"""Messreihe ueber die beiden Snare-Kriterien.

  --snareverh    <f>  Snare-Band muss das Hi-Hat-Band um diesen Faktor uebersteigen
  --snarekoerper <f>  Koerperzuwachs (150-400 Hz) darf hoechstens f x Snare-Zuwachs sein
                      (0 = Kriterium aus)

Gemessen wird am Testsignal mit bekannten Zeitpunkten. Ausgewiesen sind Erkennung
(Anteil der echten Snares, die getroffen werden) und Genauigkeit (Anteil der Meldungen,
die auf einer echten Snare liegen) - und zur Kontrolle Kick und Hi-Hat, denn ein
Kriterium, das die Snare rettet und die Hi-Hat verdirbt, waere keiner.

Aufruf:  python test\\werkzeuge\\snare.py [wav ...]
"""
import os
import re
import subprocess
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
WURZEL = os.path.dirname(os.path.dirname(HIER))
OFFLINE = os.path.join(WURZEL, "build", "bb_offline.exe")

# Werte der Messreihe
VERH = [1.0, 1.3, 2.0, 3.0, 5.0, 8.0]
KOERPER = [0.0, 1.0, 2.0, 3.0, 5.0, 8.0]

ZEILE = re.compile(
    r"^(Kick|Snare|Hi-Hat):\s+(\d+) % erkannt /\s+(\d+) % richtig\s+\((\d+) erkannt, (\d+) echte\)")
FEHLER = re.compile(r"^\s+auf einer (Hi-Hat|Kick):\s+(\d+)")


def messe(wav, verh=None, koerper=None):
    """Liefert {instrument: (erkannt, richtig, gemeldet, echte)} und die Fehleraufteilung."""
    cmd = [OFFLINE, wav]
    if verh is not None:
        cmd += ["--snareverh", str(verh)]
    if koerper is not None:
        cmd += ["--snarekoerper", str(koerper)]
    p = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    werte, fehler = {}, {}
    for z in p.stdout.splitlines():
        m = ZEILE.match(z)
        if m:
            werte[m.group(1)] = (int(m.group(2)), int(m.group(3)), int(m.group(4)), int(m.group(5)))
        m = FEHLER.match(z)
        if m:
            fehler[m.group(1)] = int(m.group(2))
    return werte, fehler


def tabelle(wav):
    print("\n" + "=" * 78)
    print(os.path.basename(wav))
    print("=" * 78)

    print("\n--- Snare/Hi-Hat-Verhaeltnis (Koerperkriterium aus) ---")
    print("  Faktor | Snare erk/ric | gemeldet | Hi-Hat erk/ric | Kick erk/ric")
    for v in VERH:
        w, f = messe(wav, verh=v, koerper=0.0)
        if "Snare" not in w:
            print("  %6.1f | (keine Begleitdatei)" % v)
            continue
        s, h, k = w["Snare"], w["Hi-Hat"], w["Kick"]
        print("  %6.1f | %3d %% / %3d %%   | %8d | %4d %% / %3d %%    | %3d %% / %3d %%"
              % (v, s[0], s[1], s[2], h[0], h[1], k[0], k[1]))

    print("\n--- Koerper/Snare-Obergrenze (Verhaeltnis auf dem Standard 1,3) ---")
    print("  Grenze | Snare erk/ric | gemeldet | davon auf Kick | Hi-Hat erk/ric")
    for b in KOERPER:
        w, f = messe(wav, verh=1.3, koerper=b)
        if "Snare" not in w:
            continue
        s, h = w["Snare"], w["Hi-Hat"]
        print("  %6s | %3d %% / %3d %%   | %8d | %14d | %4d %% / %3d %%"
              % ("aus" if b == 0 else "%.1f" % b, s[0], s[1], s[2],
                 f.get("Kick", 0), h[0], h[1]))


def main():
    wavs = sys.argv[1:] or [os.path.join(WURZEL, "test", "testbeat.wav")]
    if not os.path.exists(OFFLINE):
        print("bb_offline.exe fehlt - erst .\\build.ps1 aufrufen")
        return 2
    for w in wavs:
        if not os.path.exists(w):
            print("fehlt: " + w)
            continue
        tabelle(w)
    return 0


sys.exit(main())
