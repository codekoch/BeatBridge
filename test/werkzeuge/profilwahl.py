"""Vergleicht die beiden Tonartprofile an allen Testliedern.

Profil 0: nach David Temperley, aus europaeischer Kunstmusik gewonnen (Standard).
Profil 1: aus dem Projekt ifeelvoid/keyfinder, dort aus EDM-Annotationen gefittet.
          Herkunft und Lizenz siehe src/dsp/key_detector.cpp - deshalb nicht der Standard.

Zusaetzlich laesst sich das Kadenz-Gewicht mitgeben, um beide Kriterien zusammen zu
messen: python profilwahl.py <kadenzgewicht>

Gemessen wird der GRUNDTON (Paralleltonarten zaehlen als gleichwertig).
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_name

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def messe(wav, profil, kad):
    a = subprocess.run([OFFLINE, wav, "--profil", str(profil), "--kadenz", "%.2f" % kad],
                       capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    tb = txt.split("--- Tonart ---")
    m = re.search(r"^Ergebnis:\s+(\S+)", tb[1] if len(tb) > 1 else txt, re.M)
    return m.group(1) if m else "-"


def main():
    kad = float(sys.argv[1]) if len(sys.argv) > 1 else 0.0
    faelle = [(0, 0.0), (1, 0.0)]
    if kad > 0:
        faelle += [(0, kad), (1, kad)]
    kopf = "%-14s %-9s" % ("Lied", "Soll")
    for p, k in faelle:
        kopf += " %-13s" % ("Profil %d%s" % (p, (" K%.1f" % k) if k else ""))
    print(kopf)
    print("-" * len(kopf))
    treffer = {f: 0 for f in faelle}
    n = 0
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            continue
        n += 1
        sollton = grundton_name(soll)
        z = "%-14s %-9s" % (name, soll)
        for f in faelle:
            t = messe(wav, f[0], f[1])
            ok = (grundton_name(t) == sollton)
            if ok:
                treffer[f] += 1
            z += " %s%-12s" % ("+" if ok else " ", t)
        print(z)
    print("")
    z = "%-24s" % "Grundton richtig:"
    for f in faelle:
        z += " %-13s" % ("%d von %d" % (treffer[f], n))
    print(z)


main()
