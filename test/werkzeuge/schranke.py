"""Misst die EINGEBAUTE Sicherheitsformel gegen verschiedene Mindestsicherheiten.

Anders als sicherheit_eichen.py rechnet dieses Skript keine Formel nach, sondern liest
die Prozentwerte, die die exe selbst ausgibt. Damit ist es zugleich die Gegenprobe, ob
die Formel in C++ so umgesetzt ist wie beim Eichen gedacht.

Treffer   = Anteil der Schritte mit richtigem Grundton ueber der Schranke
            (Anteil der Zeit, in der ueberhaupt gesendet werden darf)
Fehlalarm = Anteil der Schritte mit falschem Grundton ueber der Schranke
            (jeder davon waere eine falsche Note an den Deluge)

Aufruf: python schranke.py
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_pc

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def verlauf(wav):
    a = subprocess.run([OFFLINE, wav], capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    return re.findall(r"^\s*([\d.]+) s: (\S+)\s+(\d+) %\s+(\d+) %", txt, re.M)


def main():
    punkte = []  # (lied, richtig, grundton_prozent)
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            continue
        sollpc = grundton_pc(soll)
        for t, k, c, rc in verlauf(wav):
            if float(t) < 20.0 or k == "-":
                continue
            punkte.append((name, grundton_pc(k) == sollpc, int(rc)))

    gut = [p for p in punkte if p[1]]
    schlecht = [p for p in punkte if not p[1]]
    print("%d Schritte: %d mit richtigem, %d mit falschem Grundton\n"
          % (len(punkte), len(gut), len(schlecht)))
    print("%-18s %-10s %-10s" % ("Mindestsicherheit", "Treffer", "Fehlalarm"))
    print("-" * 40)
    for s in (90, 80, 70, 60, 50, 40):
        tr = 100.0 * sum(1 for _, _, p in gut if p >= s) / max(1, len(gut))
        fa = 100.0 * sum(1 for _, _, p in schlecht if p >= s) / max(1, len(schlecht))
        print("%14d %%   %6.1f %%   %6.1f %%" % (s, tr, fa))

    print("\nJe Lied bei 80 %: Anteil der Schritte darueber")
    print("(ein Wert in Klammern heisst: der Grundton war dort falsch)\n")
    for name, _, soll in LIEDER:
        teil = [p for p in punkte if p[0] == name]
        if not teil:
            continue
        falsch = sum(1 for p in teil if not p[1]) > len(teil) / 2
        a = 100.0 * sum(1 for _, _, p in teil if p >= 80) / len(teil)
        z = "(%3.0f %%)" % a if falsch else " %3.0f %% " % a
        print("%-14s %-9s %s" % (name, soll, z))


main()
