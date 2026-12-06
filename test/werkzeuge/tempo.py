"""Misst die Tempoerkennung an allen Testliedern mit bekanntem Soll-Tempo.

Die wichtigste Groesse ist nicht das mittlere BPM, sondern **wie viel Prozent der Zeit
das Tempo auf dem Soll liegt** - ein Mittelwert von 90 BPM kann auch heissen, dass die
Erkennung zwischen 72 und 145 pendelt. Ausgewiesen wird deshalb auch, auf welchem
Vielfachen sie sonst laeuft:

  halb, 2/3, SOLL, 4/3, 1,5x, doppelt

Das 4/3-Verhaeltnis ist der Hemiolen-Fehler (vier Schlaege ueber drei), der bei Egmont
auftrat; doppelt und halb sind die gewoehnlichen Oktavfehler.

Aufruf: python tempo.py [--prior <bpm> <oktaven>] [--okt <anteil>]
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import TEMPO_LIEDER, PROJ

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def messe(wav, soll, extra):
    a = subprocess.run([OFFLINE, wav, "--soll", "%.1f" % soll] + extra, capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    erg = {"median": 0.0, "stab": 0, "treffer": {}}
    m = re.search(r"^Median:\s+([\d.]+) BPM, davon (\d+) %", txt, re.M)
    if m:
        erg["median"] = float(m.group(1))
        erg["stab"] = int(m.group(2))
    # Zeile "Gegen Soll 80.0 BPM: doppelt 75 %  Soll 12 % ..."
    m = re.search(r"^Gegen Soll [\d.]+ BPM:(.*)$", txt, re.M)
    if m:
        for name, wert in re.findall(r"(\S+)\s+(\d+) %", m.group(1)):
            erg["treffer"][name] = int(wert)
    return erg


def main():
    extra = sys.argv[1:]
    titel = " ".join(extra) if extra else "Standardwerte"
    print("Tempoerkennung, %s\n" % titel)
    print("%-14s %5s %8s %6s   %s" % ("Lied", "Soll", "Median", "stabil", "Anteil der Zeit"))
    print("-" * 78)
    summe_soll = 0
    n = 0
    for name, wav, soll in TEMPO_LIEDER:
        if not os.path.exists(wav):
            print("%-14s FEHLT" % name)
            continue
        n += 1
        e = messe(wav, soll, extra)
        auf_soll = e["treffer"].get("Soll", 0)
        summe_soll += auf_soll
        rest = "  ".join("%s %d %%" % (k, v) for k, v in sorted(e["treffer"].items(),
                                                                key=lambda x: -x[1]))
        print("%-14s %5.0f %8.2f %5d %%   %s" % (name, soll, e["median"], e["stab"], rest))
    print("\nIm Mittel %.0f %% der Zeit auf dem Soll (%d Lieder)" % (summe_soll / max(1, n), n))


main()
