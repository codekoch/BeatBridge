"""Misst das Akkorddauer-Kriterium gegen den verbliebenen Quintfehler.

Gezaehlt wird, wie lange ein Akkord auf dem Grundton einer Tonart steht. Die Tonika wird
laenger gehalten als die Subdominante - das trennt die beiden dort, wo Tonhaeufigkeit und
Akkordfolge versagen.

Gemessen an "You Ain't Seen Nothing Yet" (A-Dur, bisher als D-Dur erkannt):
  Tonhaeufigkeit: D 13,1 % gegen A 11,6 %  -> zeigt falsch
  Akkorddauer:    A 38 %   gegen D 22 %    -> zeigt richtig

Aufruf: python dauergewicht.py [gewicht ...]
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_name

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def messe(wav, w):
    a = subprocess.run([OFFLINE, wav, "--dauer", "%.2f" % w], capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    tb = txt.split("--- Tonart ---")
    m = re.search(r"^Ergebnis:\s+(\S+)", tb[1] if len(tb) > 1 else txt, re.M)
    return m.group(1) if m else "-"


def main():
    gew = [float(x) for x in sys.argv[1:]] or [0.0, 0.5, 1.0, 2.0]
    kopf = "%-14s %-9s" % ("Lied", "Soll")
    for w in gew:
        kopf += " %-12s" % ("Dauer %g" % w)
    print(kopf)
    print("-" * len(kopf))
    treffer = {w: 0 for w in gew}
    n = 0
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            continue
        n += 1
        sollton = grundton_name(soll)
        z = "%-14s %-9s" % (name, soll)
        for w in gew:
            t = messe(wav, w)
            ok = (grundton_name(t) == sollton)
            if ok:
                treffer[w] += 1
            z += " %s%-11s" % ("+" if ok else " ", t)
        print(z)
    print("")
    z = "%-24s" % "Grundton richtig:"
    for w in gew:
        z += " %-12s" % ("%d von %d" % (treffer[w], n))
    print(z)


main()
