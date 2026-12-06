"""Abschlussmessung der Tonarterkennung ueber alle Testlieder.

Zeigt mit den EINGEBAUTEN Standardwerten, was die exe tatsaechlich an den Deluge senden
wuerde und wann. Das ist die Messung, die nach jeder Aenderung an der Tonarterkennung zu
wiederholen ist.

Aufruf: python abschluss.py
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # fuer python -I

from lieder import LIEDER, PROJ, grundton_name

OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")


def messe(wav):
    a = subprocess.run([OFFLINE, wav], capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    tb = txt.split("--- Tonart ---")
    kopf = tb[1] if len(tb) > 1 else txt
    m = re.search(r"^Ergebnis:\s+(\S+)", kopf, re.M)
    tonart = m.group(1) if m else "-"
    # Alle Sendungen, nicht nur die erste: Seit die Fuehrungsdauer auf 20 s steht, wird
    # frueher gesendet und notfalls korrigiert - dann zaehlt auch, was am Ende anliegt.
    alle = re.findall(r"^\s*([\d.]+) s: \S+\s+-> Grundton (\S+)\s+\((\d+) %", txt, re.M)
    if alle:
        gesendet, wann, sicher = alle[0][1], alle[0][0] + " s", alle[0][2] + " %"
        letzter, anzahl = alle[-1][1], len(alle)
    else:
        gesendet, wann, sicher = "nichts", "-", "-"
        letzter, anzahl = "nichts", 0
    # letzte Zeile des Sicherheitsverlaufs: Tonart-% und Grundton-%
    letzte = re.findall(r"^\s*[\d.]+ s: (\S+)\s+(\d+) %\s+(\d+) %", txt, re.M)
    kend, rend = (letzte[-1][1] + " %", letzte[-1][2] + " %") if letzte else ("-", "-")
    return tonart, gesendet, wann, sicher, kend, rend, letzter, anzahl


def main():
    kopf = ("%-14s %-9s %-9s %-4s %-5s %-6s %-8s %-3s %-7s %-7s"
            % ("Lied", "Soll", "erkannt", "", "Soll", "erste", "ab", "n", "letzte", "GrundSi"))
    print(kopf)
    print("-" * len(kopf))
    tonart_ok = ton_ok = gesendet_ok = gesendet_falsch = 0
    erst_falsch = korrekturen = 0
    n = 0
    for name, wav, soll in LIEDER:
        if not os.path.exists(wav):
            print("%-14s FEHLT" % name)
            continue
        n += 1
        tonart, gesendet, wann, sicher, kend, rend, letzter, anzahl = messe(wav)
        sollton = grundton_name(soll)
        marke = "OK" if tonart == soll else ("~" if grundton_name(tonart) == sollton else "XX")
        if tonart == soll:
            tonart_ok += 1
        if grundton_name(tonart) == sollton:
            ton_ok += 1
        if letzter != "nichts":
            if letzter == sollton:
                gesendet_ok += 1
            else:
                gesendet_falsch += 1
            if gesendet != sollton:
                erst_falsch += 1
            korrekturen += anzahl - 1
        marke2 = "OK" if letzter == sollton else ("  " if letzter == "nichts" else "XX")
        print("%-14s %-9s %-9s %-4s %-5s %-6s %-8s %-3d %-4s %-2s %-7s"
              % (name, soll, tonart, marke, sollton, gesendet, wann, anzahl,
                 letzter, marke2, rend))
    print("")
    print("Tonart genau richtig:        %d von %d" % (tonart_ok, n))
    print("Grundton richtig erkannt:    %d von %d" % (ton_ok, n))
    print("Zuletzt gesendet, richtig:   %d von %d" % (gesendet_ok, n))
    print("Zuletzt gesendet, FALSCH:    %d von %d" % (gesendet_falsch, n))
    print("Erste Note schon falsch:     %d von %d" % (erst_falsch, n))
    print("Korrekturen insgesamt:       %d" % korrekturen)
    print("\n(OK = Tonart genau, ~ = andere Tonart, aber derselbe Grundton fuer den Deluge,")
    print(" XX = falsch. TonSi/GrundSi = Sicherheit am Ende des Liedes.)")


main()
