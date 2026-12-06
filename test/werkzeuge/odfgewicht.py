# -*- coding: utf-8 -*-
"""Messreihe ueber die Frequenzgewichtung der Anschlagsfunktion (--odfgew).

Anlass (6.12.2026): Der Nutzer hat den Fehler eingegrenzt - „Der neue Klick stimmt ja
auch zur Szene. Nur driftet der kuenstliche Kick zum Beat immer wieder mal, obwohl sich
der Beat nicht aendert." Damit ist es nicht die Ausgabe (Blitz und Klick fallen zusammen),
sondern die PHASE DER TAKTERKENNUNG.

Die Phase wird gegen die Anschlagsfunktion geregelt, und die enthaelt jeden Transienten.
Wo die Kick aussetzt, folgt sie Hi-Hats, Gitarren und Gesang - gemessen bis 75 ms
Wanderung bei einem Lied, dessen Kick nur auf 40 % der Schlaege liegt.

Dieses Skript probiert die Bandgewichtung durch. Standard ist 3,0 / 1,5 / 0,5 fuer
< 250 Hz / < 2500 Hz / darueber.

Gewertet wird DREIFACH, weil eine Aenderung hier auch schaden kann:
  * Testsignal: Schlagabweichung gegen die bekannten Soll-Zeiten (harte Referenz).
  * echte Musik: groesster Sprung des Versatzes - das ist das Driften.
  * echte Musik mit bekanntem Tempo: Anteil der Zeit auf dem Soll-Tempo.
    Eine starke Tieftongewichtung koennte die Tempoerkennung verderben; das muss
    mitgemessen werden, sonst tauscht man einen Fehler gegen einen anderen.

Aufruf:  python test\\werkzeuge\\odfgewicht.py
"""
import os
import re
import subprocess
import sys

WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.path.join(WURZEL, "build", "bb_offline.exe")
TEST = os.path.join(WURZEL, "test")

# (Datei, Soll-BPM oder None)
LIEDER = [
    ("testbeat.wav", 124),
    ("93BPM_G_Dur_Creep.wav", 93),
    ("120BPM_D_Moll_See You.wav", 120),
    ("80BPM_F_Moll_Egmont.wav", 80),
    ("116BPM_G_Moll_Siver_Cord.wav", 116),
    ("120BPM_G_Moll_Ginger.wav", 120),
]

# (tief, mittel, hoch) - der erste Eintrag ist der heutige Standard
VARIANTEN = [
    (3.0, 1.5, 0.5),
    (4.0, 1.5, 0.4),
    (5.0, 1.2, 0.3),
    (6.0, 1.0, 0.25),
    (8.0, 0.8, 0.2),
]


def messen(datei, soll, gew):
    pfad = os.path.join(TEST, datei)
    if not os.path.exists(pfad):
        return None
    arg = [EXE, pfad, "--odfgew", str(gew[0]), str(gew[1]), str(gew[2])]
    if soll:
        arg += ["--soll", str(soll)]
    aus = subprocess.run(arg, capture_output=True, text=True, errors="replace").stdout
    e = {}
    m = re.search(r"Schlagabweichung:\s+Median\s+([\d.]+) ms, 90 %\s+([\d.]+) ms, Maximum\s+([\d.]+)", aus)
    if m:
        e["median"] = float(m.group(1))
        e["p90"] = float(m.group(2))
        e["max"] = float(m.group(3))
    m = re.search(r"Groesster Sprung zwischen zwei Fenstern: ([\d.]+) ms", aus)
    if m:
        e["sprung"] = float(m.group(1))
    m = re.search(r"sichtbar verschoben \(> 30 ms\): ohne (\d+) %, mit (\d+) %", aus)
    if m:
        e["weitOhne"] = int(m.group(1))
        e["weitMit"] = int(m.group(2))
    # Anteil der Zeit auf dem Soll-Tempo (Zeile mit "Soll" und Prozentwerten)
    m = re.search(r"Soll\s+(\d+) %", aus)
    if m:
        e["aufSoll"] = int(m.group(1))
    return e


def main():
    if not os.path.exists(EXE):
        print("bb_offline.exe fehlt - zuerst build.ps1 laufen lassen")
        return 1
    print("Messreihe Bandgewichtung der Anschlagsfunktion.")
    print("Standard ist 3,0 / 1,5 / 0,5. Der Sprung ist das Driften, 'auf Soll' das Tempo.\n")
    for datei, soll in LIEDER:
        if not os.path.exists(os.path.join(TEST, datei)):
            print("  %s - fehlt" % datei)
            continue
        print("=== %s" % datei)
        print("  %-18s %-28s %-10s %-9s %s"
              % ("Gewichtung", "gegen Soll (Med/90%/Max)", "Sprung", "auf Soll", "verschoben o./m."))
        for g in VARIANTEN:
            e = messen(datei, soll, g)
            if not e:
                continue
            soll_s = "-"
            if "median" in e:
                soll_s = "%5.1f / %5.1f / %6.1f ms" % (e["median"], e["p90"], e["max"])
            spr = "%6.1f ms" % e["sprung"] if "sprung" in e else "-"
            auf = "%3d %%" % e["aufSoll"] if "aufSoll" in e else "-"
            ver = "%d / %d %%" % (e.get("weitOhne", -1), e.get("weitMit", -1)) if "weitOhne" in e else "-"
            kennz = " (Standard)" if g == VARIANTEN[0] else ""
            print("  %-18s %-28s %-10s %-9s %s%s"
                  % ("%.1f/%.1f/%.2f" % g, soll_s, spr, auf, ver, kennz))
        print("")
    print("Lesart: Kleinerer Sprung ist besser (weniger Driften). 'auf Soll' darf dabei")
    print("NICHT fallen - sonst ist ein Fehler gegen einen anderen getauscht.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
