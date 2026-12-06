"""Misst, wie sich das Gewicht des Bass-Grundtons auf die Tonarterkennung auswirkt.

Anlass: ,You Ain't Seen Nothing Yet' (A-Dur) wird als D-Dur erkannt. A-Dur und D-Dur
haben fast denselben Tonvorrat; entschieden wird ueber die Haeufigkeit des Grundtons,
und das Lied spielt seine Subdominante oefter als seine Tonika. Der Bass traegt den
Grundton zuverlaessiger - die Frage ist, mit welchem Gewicht.

Aufruf: python bassgewicht.py [gewicht ...]
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_name

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def messe(wav, gew):
    a = subprocess.run([OFFLINE, wav, "--bassgew", "%.2f" % gew], capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    tb = txt.split("--- Tonart ---")
    kopf = tb[1] if len(tb) > 1 else txt
    m = re.search(r"^Ergebnis:\s+(\S+)", kopf, re.M)
    tonart = m.group(1) if m else "-"
    m = re.search(r"-> Grundton (\S+)", txt)
    return tonart, (m.group(1) if m else "nichts")


def main():
    gewichte = [float(x) for x in sys.argv[1:]] or [1.5, 2.0, 2.5, 3.0]
    kopf = "%-14s %-9s" % ("Lied", "Soll")
    for g in gewichte:
        kopf += " %-14s" % ("Bass %.1f" % g)
    print(kopf)
    print("-" * len(kopf))
    treffer = {g: 0 for g in gewichte}
    tontreffer = {g: 0 for g in gewichte}
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            print("%-14s FEHLT: %s" % (name, wav))
            continue
        z = "%-14s %-9s" % (name, soll)
        sollton = grundton_name(soll)
        for g in gewichte:
            tonart, gesendet = messe(wav, g)
            ok = (tonart == soll)
            # Fuer den Deluge zaehlt der Grundton: Paralleltonarten sind gleichwertig
            tonok = (grundton_name(tonart) == sollton) if tonart != "-" else False
            if ok:
                treffer[g] += 1
            if tonok:
                tontreffer[g] += 1
            marke = "OK" if ok else ("~ " if tonok else "  ")
            z += " %s%-12s" % (marke, tonart)
        print(z)
    print("")
    n = sum(1 for _, w, _ in LIEDER if os.path.exists(w))
    print("%-24s" % "Tonart genau richtig:" + "".join(" %-14s" % ("%d von %d" % (treffer[g], n)) for g in gewichte))
    print("%-24s" % "Grundton richtig:" + "".join(" %-14s" % ("%d von %d" % (tontreffer[g], n)) for g in gewichte))
    print("\n(OK = Tonart genau, ~ = anderer Modus, aber derselbe Grundton fuer den Deluge)")


main()
