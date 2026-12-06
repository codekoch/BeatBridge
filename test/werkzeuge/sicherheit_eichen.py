"""Eicht die Sicherheitsformel der Tonarterkennung an gemessenen Daten.

Frage: Welche Formel sagt zuverlaessig voraus, ob der GRUNDTON (das, was an den Deluge
geht) richtig ist?

Gemessen wurde bisher:
  * Nicht die Verknuepfung der Teilkriterien ist die Bremse, sondern die Korrelation als
    Rohwert. Sie misst, wie prototypisch ein Lied gebaut ist, nicht wie sicher der
    Grundton erkannt wurde - modale Stuecke erreichen dort nie hohe Werte.
  * Eine neue Groesse hilft: wie lange derselbe Grundton ununterbrochen vorn liegt
    (KeyDetector::rootHold).
  * Ein Lied (,You Ain't Seen Nothing Yet') wird stabil FALSCH erkannt. Dort ist jedes
    Vertrauensmass hoch, zu Recht nach allem was die Erkennung sieht. Eine
    Sicherheitsformel kann einen Erkennungsfehler nicht abfangen - deshalb wird der
    Fehlalarm hier auch je Lied ausgewiesen, nicht nur in Summe.

Aufruf: python sicherheit_eichen.py [--bassgew <w>]
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_pc

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def verlauf(wav, extra):
    a = subprocess.run([OFFLINE, wav] + extra, capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    z = re.findall(
        r"^\s*([\d.]+) s: (\S+)\s+(\d+) %\s+(\d+) %\s*\|\s*([\d.]+)\s+([+-][\d.]+)"
        r"\s+([+-][\d.]+)\s+([\d.]+) s",
        txt, re.M)
    return [(float(t), k, int(c), int(rc), float(ko), float(ab), float(rab), float(ho))
            for t, k, c, rc, ko, ab, rab, ho in z]


def klemm(x):
    return max(0.0, min(1.0, x))


def c1(ko):
    return klemm((ko - 0.4) / 0.3)


VARIANTEN = [
    ("A jetzt", lambda ko, rab, ho: c1(ko) * klemm(rab / 0.15)),
    ("B c1*max(ab,F20)", lambda ko, rab, ho: c1(ko) * max(klemm(rab / 0.15), klemm(ho / 20.0))),
    ("C c1*max(ab,F30)", lambda ko, rab, ho: c1(ko) * max(klemm(rab / 0.15), klemm(ho / 30.0))),
    ("D c1*max(ab,F45)", lambda ko, rab, ho: c1(ko) * max(klemm(rab / 0.15), klemm(ho / 45.0))),
    ("E max(c1*ab,F45)", lambda ko, rab, ho: max(c1(ko) * klemm(rab / 0.15), klemm(ho / 45.0))),
    ("F max(c1*ab,F90)", lambda ko, rab, ho: max(c1(ko) * klemm(rab / 0.15), klemm(ho / 90.0))),
    ("G sqrt(c1)*max(ab,F30)",
     lambda ko, rab, ho: (c1(ko) ** 0.5) * max(klemm(rab / 0.15), klemm(ho / 30.0))),
]


def main():
    extra = []
    if "--bassgew" in sys.argv:
        i = sys.argv.index("--bassgew")
        extra = ["--bassgew", sys.argv[i + 1]]
        print("Bass-Gewicht %s\n" % sys.argv[i + 1])

    daten = []  # (lied, ok, ko, rab, ho)
    print("%-14s %-9s %8s  %s" % ("Lied", "Soll", "Schritte", "Grundton richtig"))
    print("-" * 56)
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            print("%-14s FEHLT" % name)
            continue
        sollpc = grundton_pc(soll)
        v = [z for z in verlauf(wav, extra) if z[0] >= 20.0 and z[1] != "-"]
        if not v:
            print("%-14s keine Daten (zu kurz?)" % name)
            continue
        r = 0
        for t, k, c, rc, ko, ab, rab, ho in v:
            ok = (grundton_pc(k) == sollpc)
            r += 1 if ok else 0
            daten.append((name, ok, ko, rab, ho))
        print("%-14s %-9s %8d  %d (%3.0f %%)" % (name, soll, len(v), r, 100.0 * r / len(v)))

    gut = [d for d in daten if d[1]]
    schlecht = [d for d in daten if not d[1]]
    print("\n%d Datenpunkte: %d richtig, %d falsch" % (len(daten), len(gut), len(schlecht)))

    print("\nSchranke 80 %: Treffer (gesendet, obwohl richtig) und Fehlalarm (gesendet,")
    print("obwohl falsch) - jeweils Anteil der Schritte.\n")
    print("%-24s %-10s %-10s" % ("Variante", "Treffer", "Fehlalarm"))
    for name, f in VARIANTEN:
        tr = 100.0 * sum(1 for _, _, ko, rab, ho in gut if f(ko, rab, ho) >= 0.8) / max(1, len(gut))
        fa = 100.0 * sum(1 for _, _, ko, rab, ho in schlecht if f(ko, rab, ho) >= 0.8) / max(1, len(schlecht))
        print("%-24s %6.1f %%   %6.1f %%" % (name, tr, fa))

    # Je Lied: wie oft wuerde gesendet, und waere es richtig?
    print("\nJe Lied: Anteil der Schritte ueber 80 %. Ein Wert in Klammern bedeutet,")
    print("dass der Grundton dort FALSCH war - das sind die Fehlalarme.\n")
    lieder = []
    for n, _, _ in LIEDER:
        if n not in lieder and any(d[0] == n for d in daten):
            lieder.append(n)
    kopf = "%-14s" % "Lied"
    for name, _ in VARIANTEN:
        kopf += " %-11s" % name.split()[0]
    print(kopf)
    for lied in lieder:
        teil = [d for d in daten if d[0] == lied]
        falsch = sum(1 for d in teil if not d[1]) > len(teil) / 2
        z = "%-14s" % lied
        for name, f in VARIANTEN:
            a = 100.0 * sum(1 for _, _, ko, rab, ho in teil if f(ko, rab, ho) >= 0.8) / len(teil)
            z += (" (%3.0f %%)   " % a) if falsch else ("  %3.0f %%    " % a)
        print(z)


main()
