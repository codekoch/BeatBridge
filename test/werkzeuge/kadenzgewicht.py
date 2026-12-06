"""Misst das Kadenz-Kriterium gegen den Quintfehler.

Die Tonhaeufigkeit allein kann Tonika und Dominante nicht trennen - ein Stueck in A-Dur,
das viel D spielt, sieht nach D-Dur aus. Welcher Ton die Tonika ist, zeigt die
AKKORDFOLGE: der Schritt von der Dominante zur Tonika (V -> I), der plagale Schluss
(IV -> I) und der zuletzt gehaltene Akkord. Diese Information steckt in der Haeufigkeit
gar nicht.

Gemessen wird der GRUNDTON (Paralleltonarten zaehlen als gleichwertig, sie senden
dieselbe Note an den Deluge).

Aufruf: python kadenzgewicht.py [gewicht ...]
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_name

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def messe(wav, w):
    a = subprocess.run([OFFLINE, wav, "--kadenz", "%.3f" % w], capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    tb = txt.split("--- Tonart ---")
    kopf = tb[1] if len(tb) > 1 else txt
    m = re.search(r"^Ergebnis:\s+(\S+)", kopf, re.M)
    tonart = m.group(1) if m else "-"
    m2 = re.search(r"^Akkorde:\s+(\d+) Wechsel, zuletzt (\S+)", txt, re.M)
    schluss = m2.group(2) if m2 else "-"
    return tonart, schluss


def main():
    gew = [float(x) for x in sys.argv[1:]] or [0.0, 0.25, 0.5, 1.0, 2.0]
    kopf = "%-14s %-9s %-9s" % ("Lied", "Soll", "Schluss")
    for w in gew:
        kopf += " %-11s" % ("Kadenz %g" % w)
    print(kopf)
    print("-" * len(kopf))
    treffer = {w: 0 for w in gew}
    n = 0
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            continue
        n += 1
        sollton = grundton_name(soll)
        zeile = []
        schluss = "-"
        for w in gew:
            k, s = messe(wav, w)
            if w > 0:
                schluss = s
            ok = (grundton_name(k) == sollton)
            if ok:
                treffer[w] += 1
            zeile.append("%s%-9s" % ("+" if ok else " ", k))
        print("%-14s %-9s %-9s %s" % (name, soll, schluss, " ".join(zeile)))
    print("")
    z = "%-35s" % "Grundton richtig:"
    for w in gew:
        z += " %-11s" % ("%d von %d" % (treffer[w], n))
    print(z)
    print("\n(Schluss = zuletzt gehaltener Akkord; + = der Deluge bekaeme die richtige Note)")


main()
