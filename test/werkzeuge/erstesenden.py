"""Misst, wie schnell der erste Grundton an den Deluge geht - und was er kostet.

Vorgabe des Nutzers (1.12.2026): "Es waere gut, wenn der Ton moeglichst schnell gesendet
wird und sich zur Not nochmal aendert." Damit ist nicht mehr der Anteil der Zeit ueber
der Sendeschranke die wichtige Groesse, sondern:

  * wann die ERSTE Note kommt,
  * ob sie richtig ist,
  * wie oft danach korrigiert wird,
  * und ob am Ende der richtige Ton steht.

Variiert werden die Fuehrungsdauer fuer volle Sicherheit (kHoldSec in key_detector.cpp)
und die Sendeschranke ([deluge] mindestsicherheit). Beides laesst sich aus EINEM Lauf je
Lied nachrechnen, weil bb_offline die Fuehrungsdauer selbst protokolliert und diese nicht
von der Zeitkonstante abhaengt.

Die ersten 15 Sekunden bleiben ausgeschlossen: Dort haelt der Reife-Faktor die Sicherheit
ohnehin klein (160 Schritte, ca. 15 s), damit ein neues Lied nicht auf Verdacht sendet.

Aufruf: python erstesenden.py
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_pc

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")
HOLDS = [15.0, 20.0, 30.0, 45.0, 60.0, 120.0]
SCHRANKEN = [80, 70, 60]


def verlauf(wav):
    """[(t, tonart, korrelation, abstandGrundton, fuehrungsdauer)]"""
    a = subprocess.run([OFFLINE, wav], capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    z = re.findall(
        r"^\s*([\d.]+) s: (\S+)\s+\d+ %\s+\d+ %\s*\|\s*([\d.]+)\s+[+-][\d.]+"
        r"\s+([+-][\d.]+)\s+([\d.]+) s",
        txt, re.M)
    return [(float(t), k, float(ko), float(rab), float(ho)) for t, k, ko, rab, ho in z]


def klemm(x):
    return max(0.0, min(1.0, x))


def sicherheit(ko, rab, ho, hold):
    c1 = klemm((ko - 0.4) / 0.3)
    return max(c1 * klemm(rab / 0.15), klemm(ho / hold))


def auswerten(v, sollpc, hold, schranke):
    """(t_erst, erst_richtig, wechsel, ende_richtig) fuer eine Parameterwahl."""
    gesendet = None
    t_erst = None
    erst_ok = None
    wechsel = 0
    letzter_ok = None
    for t, k, ko, rab, ho in v:
        if t < 15.0 or k == "-":
            continue
        if sicherheit(ko, rab, ho, hold) * 100.0 < schranke:
            continue
        pc = grundton_pc(k)
        if pc is None:
            continue
        if gesendet is None:
            t_erst, erst_ok = t, (pc == sollpc)
        elif pc != gesendet:
            wechsel += 1
        gesendet = pc
        letzter_ok = (pc == sollpc)
    return t_erst, erst_ok, wechsel, letzter_ok


def main():
    daten = []
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            continue
        daten.append((name, soll, grundton_pc(soll), verlauf(wav)))

    for schranke in SCHRANKEN:
        print("\n=== Sendeschranke %d %% ===" % schranke)
        kopf = "%-14s" % "Lied"
        for h in HOLDS:
            kopf += " %-13s" % ("Fuehrung %g s" % h)
        print(kopf)
        print("-" * len(kopf))
        for name, soll, sollpc, v in daten:
            z = "%-14s" % name
            for h in HOLDS:
                t, ok, w, eok = auswerten(v, sollpc, h, schranke)
                if t is None:
                    z += " %-13s" % "nichts"
                else:
                    marke = "+" if ok else "-"
                    z += " %-13s" % ("%s%.0fs/%dx%s" % (marke, t, w, "" if eok else "!"))
                z = z
            print(z)
        # Zusammenfassung
        print("")
        for h in HOLDS:
            erst = [auswerten(v, pc, h, schranke) for _, _, pc, v in daten]
            gesendet = [e for e in erst if e[0] is not None]
            if not gesendet:
                continue
            zeiten = sorted(e[0] for e in gesendet)
            print("  Fuehrung %5g s: %d von %d Liedern senden, Median %3.0f s, "
                  "erste Note richtig %d, am Ende richtig %d, Korrekturen %d"
                  % (h, len(gesendet), len(daten), zeiten[len(zeiten) // 2],
                     sum(1 for e in gesendet if e[1]), sum(1 for e in gesendet if e[3]),
                     sum(e[2] for e in gesendet)))
    print("\nLesart: +110s/1x = erste Note nach 110 s, richtig, danach einmal korrigiert.")
    print("Ein ! am Ende heisst: der zuletzt gesendete Ton ist falsch.")


main()
