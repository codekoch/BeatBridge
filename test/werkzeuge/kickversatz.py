# -*- coding: utf-8 -*-
"""Messreihe ueber die Traegheit des Kick-Versatzes (--kickversatz N MIN GAIN RASTER).

Anlass (6.12.2026): Der Nutzer hat den Fehler eingegrenzt - „Der neue Klick stimmt ja
auch zur Szene. Nur driftet der kuenstliche Kick zum Beat immer wieder mal, obwohl sich
der Beat nicht aendert." Es ist also nicht die Ausgabe, sondern die Phase.

Der Kick-Versatz soll das abfangen: Er zieht das Grafikraster auf die erkannten Kicks.
In der ersten Fassung mittelt er den Median ueber 16 Kicks - bei Creep, dessen Kick nur
auf 40 % der Schlaege liegt, sind das 26 Sekunden. Die gemessene Wanderung passiert aber
in 10 Sekunden. Zu traege.

Gewertet wird zweifach:
  * 'verschoben mit' - Anteil der Schlaege, die mehr als 30 ms von der naechsten Kick
    entfernt liegen, MIT Versatz. Das ist die Zielgroesse.
  * Testsignal gegen die bekannten Soll-Zeiten: Der Versatz darf dort nicht schaden.
    Dort ist der Haupttaktgeber schon bei 3,6 ms Median, ein zu schneller Versatz
    verschlechtert das (er erbt die Streuung der Kick-Erkennung).

Aufruf:  python test\\werkzeuge\\kickversatz.py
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

# (Fenster, Mindestzahl, Nachfuehrung, Annahmefenster in Perioden)
VARIANTEN = [
    (16, 6, 0.25, 0.18),   # heutiger Stand
    (8, 4, 0.25, 0.18),
    (8, 4, 0.40, 0.18),
    (6, 3, 0.50, 0.18),
    (4, 2, 0.50, 0.18),
    (8, 4, 0.40, 0.25),    # weiteres Annahmefenster
]


def messen(datei, v):
    pfad = os.path.join(TEST, datei)
    if not os.path.exists(pfad):
        return None
    arg = [EXE, pfad, "--kickversatz", str(v[0]), str(v[1]), str(v[2]), str(v[3])]
    aus = subprocess.run(arg, capture_output=True, text=True, errors="replace").stdout
    e = {}
    m = re.search(r"mit Kick-Versatz:\s+Median\s+([\d.]+) ms, 90 %\s+([\d.]+) ms, Maximum\s+([\d.]+) ms,"
                  r" groesster Sprung\s+([\d.]+)", aus)
    if m:
        e["median"] = float(m.group(1))
        e["p90"] = float(m.group(2))
        e["max"] = float(m.group(3))
        e["sprung"] = float(m.group(4))
    m = re.search(r"sichtbar verschoben \(> 30 ms\): ohne (\d+) %, mit (\d+) %", aus)
    if m:
        e["weitOhne"] = int(m.group(1))
        e["weitMit"] = int(m.group(2))
    return e


def main():
    if not os.path.exists(EXE):
        print("bb_offline.exe fehlt - zuerst build.ps1 laufen lassen")
        return 1
    print("Messreihe Kick-Versatz. Heutiger Stand: 16 / 6 / 0,25 / 0,18.")
    print("Zielgroesse ist 'verschoben mit' - je kleiner, desto besser.\n")
    # erst je Lied, dann die Summe
    summe = {}
    for datei in LIEDER:
        if not os.path.exists(os.path.join(TEST, datei)):
            print("  %s - fehlt" % datei)
            continue
        print("=== %s" % datei)
        print("  %-22s %-34s %-10s %s"
              % ("Fenster/Min/Gain/Raster", "mit Versatz (Med/90%/Max)", "Sprung", "verschoben o./m."))
        for v in VARIANTEN:
            e = messen(datei, v)
            if not e or "median" not in e:
                continue
            kennz = " (Stand)" if v == VARIANTEN[0] else ""
            print("  %-22s %5.1f / %5.1f / %6.1f ms        %6.1f ms   %d / %d %%%s"
                  % ("%d/%d/%.2f/%.2f" % v, e["median"], e["p90"], e["max"], e["sprung"],
                     e.get("weitOhne", -1), e.get("weitMit", -1), kennz))
            if "weitMit" in e:
                summe.setdefault(v, []).append(e["weitMit"])
        print("")
    if summe:
        print("=== Mittel über alle Lieder (Anteil sichtbar verschoben, mit Versatz)")
        for v in VARIANTEN:
            w = summe.get(v)
            if w:
                print("  %-22s %.1f %%   (%d Lieder)" % ("%d/%d/%.2f/%.2f" % v,
                                                         sum(w) / len(w), len(w)))
    print("\nAchtung: Am Testsignal darf der Wert NICHT steigen - dort ist der")
    print("Haupttaktgeber schon sehr gut, und ein schneller Versatz erbt die")
    print("Streuung der Kick-Erkennung.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
