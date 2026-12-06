# -*- coding: utf-8 -*-
"""Messreihe ueber die Staerke der Phasenregelung des Taktgebers (--phasen).

Hintergrund: Der Nutzer berichtete, der Puls der Grafik sei "immer wieder synchron und
dann auseinander". Gemessen ist das bestaetigt - der Taktgeber wandert in kickarmen
Passagen gegen die Musik und rastet wieder ein (Abschnitt 20 der Messwerte).

Ein Verdacht war, dass die Phasenregelung mit Faktor 0,35 je Schlag zu schnell ist und
jede Schwankung der Vorhersage direkt auf die Phase uebertraegt. Dieses Skript probiert
den Faktor an allen Testliedern durch.

Zwei Groessen werden gewertet:
  * Testsignal: Abweichung gegen die bekannten Soll-Schlagzeiten (harte Referenz).
  * echte Musik: groesster Sprung des Versatzes zwischen zwei 10-s-Fenstern - das ist
    genau das, was der Nutzer als Auseinanderlaufen sieht.

Aufruf:  python test\\werkzeuge\\phasenregelung.py
"""
import os
import re
import subprocess
import sys

WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.path.join(WURZEL, "build", "bb_offline.exe")
TEST = os.path.join(WURZEL, "test")

LIEDER = [
    "testbeat.wav",
    "93BPM_G_Dur_Creep.wav",
    "120BPM_D_Moll_See You.wav",
    "80BPM_F_Moll_Egmont.wav",
    "116BPM_G_Moll_Siver_Cord.wav",
    "120BPM_G_Moll_Ginger.wav",
]
FAKTOREN = [0.35, 0.25, 0.18, 0.12, 0.08]


def messen(datei, faktor):
    """Ruft bb_offline und liest die drei Kennzahlen aus."""
    pfad = os.path.join(TEST, datei)
    if not os.path.exists(pfad):
        return None
    aus = subprocess.run([EXE, pfad, "--phasen", str(faktor)],
                         capture_output=True, text=True, errors="replace").stdout
    erg = {}
    # Schlagabweichung gegen truth (nur beim Testsignal vorhanden)
    m = re.search(r"Schlagabweichung:\s+Median\s+([\d.]+) ms, 90 %\s+([\d.]+) ms, Maximum\s+([\d.]+)", aus)
    if m:
        erg["medianSoll"] = float(m.group(1))
        erg["p90Soll"] = float(m.group(2))
        erg["maxSoll"] = float(m.group(3))
    # Verlauf: groesster Sprung Taktgeber gegen Kick
    m = re.search(r"Groesster Sprung zwischen zwei Fenstern: ([\d.]+) ms", aus)
    if m:
        erg["sprung"] = float(m.group(1))
    # Anteil sichtbar verschoben, ohne Kick-Versatz
    m = re.search(r"sichtbar verschoben \(> 30 ms\): ohne (\d+) %, mit (\d+) %", aus)
    if m:
        erg["weitOhne"] = int(m.group(1))
        erg["weitMit"] = int(m.group(2))
    # Tempo, um einen Oktavfehler zu erkennen
    m = re.search(r"BPM nach dem Einrasten:\s+Min ([\d.]+), Max ([\d.]+), Mittel ([\d.]+)", aus)
    if m:
        erg["bpm"] = float(m.group(3))
    return erg


def main():
    if not os.path.exists(EXE):
        print("bb_offline.exe fehlt - zuerst build.ps1 laufen lassen")
        return 1
    print("Messreihe Phasenregelung (--phasen). Standard ist 0,35.\n")
    for datei in LIEDER:
        if not os.path.exists(os.path.join(TEST, datei)):
            print("  %s - fehlt, uebersprungen" % datei)
            continue
        print("=== %s" % datei)
        kopf = "  %-8s %-34s %-12s %s" % ("Faktor", "gegen Soll (Median/90%/Max)",
                                          "Sprung", "sichtbar verschoben")
        print(kopf)
        for f in FAKTOREN:
            e = messen(datei, f)
            if e is None:
                continue
            soll = "-"
            if "medianSoll" in e:
                soll = "%5.1f / %5.1f / %6.1f ms" % (e["medianSoll"], e["p90Soll"], e["maxSoll"])
            spr = "%6.1f ms" % e["sprung"] if "sprung" in e else "-"
            weit = "%d %% / %d %%" % (e.get("weitOhne", -1), e.get("weitMit", -1)) \
                if "weitOhne" in e else "-"
            print("  %-8.2f %-34s %-12s %s" % (f, soll, spr, weit))
        print("")
    print("Lesart: 'gegen Soll' ist die harte Referenz (nur Testsignal). 'Sprung' ist der")
    print("groesste Schritt des Versatzes zwischen zwei 10-s-Fenstern - das ist das")
    print("Auseinanderlaufen. 'sichtbar verschoben' steht ohne / mit Kick-Versatz.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
