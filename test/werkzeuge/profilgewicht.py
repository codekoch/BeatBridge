"""Misst, wie sich Grundton- und Quintgewicht im Tonartprofil auswirken.

Anlass: Fast alle Fehlerkennungen an den Testliedern sind Quintfehler - es gewinnt die
Dominante oder Subdominante statt der Tonika (A-Dur -> D-Dur, D-Dur -> a-Moll,
d-Moll -> a-Moll). Im Temperley-Profil ist die Quinte mit 4,5 fast so stark wie der
Grundton mit 5,0.

Gemessen wird der GRUNDTON, nicht die Tonart: Paralleltonarten senden dieselbe Note und
gelten deshalb als gleichwertig.

Aufruf: python profilgewicht.py
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_name

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")

# (Grundtongewicht, Quintgewicht)
PAARE = [(1.0, 1.0), (1.3, 1.0), (1.6, 1.0), (1.0, 0.8), (1.0, 0.65), (1.3, 0.8)]


def messe(wav, g, q):
    a = subprocess.run([OFFLINE, wav, "--grundgew", "%.2f" % g, "--quintgew", "%.2f" % q],
                       capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    tb = txt.split("--- Tonart ---")
    m = re.search(r"^Ergebnis:\s+(\S+)", tb[1] if len(tb) > 1 else txt, re.M)
    return m.group(1) if m else "-"


def main():
    kopf = "%-14s %-9s" % ("Lied", "Soll")
    for g, q in PAARE:
        kopf += " %-11s" % ("G%.1f Q%.2f" % (g, q))
    print(kopf)
    print("-" * len(kopf))
    treffer = {p: 0 for p in PAARE}
    n = 0
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            continue
        n += 1
        sollton = grundton_name(soll)
        z = "%-14s %-9s" % (name, soll)
        for p in PAARE:
            k = messe(wav, p[0], p[1])
            ok = (grundton_name(k) == sollton)
            if ok:
                treffer[p] += 1
            z += " %s%-9s" % ("+" if ok else " ", k)
        print(z)
    print("")
    z = "%-24s" % "Grundton richtig:"
    for p in PAARE:
        z += " %-11s" % ("%d von %d" % (treffer[p], n))
    print(z)
    print("\n(+ = der Deluge bekaeme die richtige Note; Paralleltonarten zaehlen als richtig)")


main()
