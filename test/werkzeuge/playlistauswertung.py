"""Misst die Tonarterkennung Lied fuer Lied an einem Playlist-Mitschnitt.

Liest das Titelprotokoll von playlistaufnahme.ps1, schneidet den Mitschnitt in die
einzelnen Lieder und schickt jedes durch bb_offline. Vergleicht das Ergebnis mit den
Tonarten, die der Nutzer angegeben hat.

Aufruf: python playlistauswertung.py [<mitschnitt.wav>]
"""
import io
import os
import re
import subprocess
import sys

PROJ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # Projektordner, zwei Ebenen ueber test\werkzeuge
OFFLINE = os.path.join(PROJ, "build", "bb_offline.exe")
SCHNITT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wavschnitt.py")

# Tonarten laut Nutzer (Playlist "BeatVisualizer"). Schluessel = Teil des Spotify-Titels,
# klein geschrieben. Deutsche Schreibweise wie in der Anzeige: Dur gross, Moll klein.
SOLL = [
    ("moving on",        "A-Dur"),
    ("nothing yet",      "A-Dur"),
    ("superstition",     "dis-Moll"),  # Nutzer bestaetigt: es-Moll (Anzeige: dis-Moll)
    ("in the air",       "d-Moll"),
    ("get it on",        "E-Dur"),
    ("here i go again",  "G-Dur"),
    ("ginger",           "g-Moll"),
    ("silver cord",      "g-Moll"),
]

# Grundton, den die exe an den Deluge schickt (Moll als paralleles Dur).
NAMEN = ["C", "Des", "D", "Es", "E", "F", "Fis", "G", "As", "A", "B", "H"]
PC = {"c": 0, "des": 1, "cis": 1, "d": 2, "es": 3, "dis": 3, "e": 4, "f": 5,
      "fis": 6, "ges": 6, "g": 7, "as": 8, "gis": 8, "a": 9, "b": 10, "h": 11}


def sendeton(tonart):
    """Welche Note die exe fuer diese Tonart sendet."""
    m = re.match(r"^(.+)-(Dur|Moll)$", tonart)
    if not m:
        return "?"
    pc = PC.get(m.group(1).lower())
    if pc is None:
        return "?"
    return NAMEN[(pc + 3) % 12] if m.group(2) == "Moll" else NAMEN[pc]


def soll_fuer(titel):
    t = titel.lower()
    for muster, key in SOLL:
        if muster in t:
            return key
    return "?"


def slug(titel):
    s = re.sub(r"[^A-Za-z0-9]+", "_", titel).strip("_")
    return s[:40] if s else "unbekannt"


def lies_protokoll(pfad):
    """Gibt [(start_s, ende_s, titel)] fuer die echten Lieder zurueck."""
    eintraege = []
    with io.open(pfad, encoding="utf-8-sig") as f:
        for z in f:
            z = z.rstrip("\n")
            if not z or z.startswith("#"):
                continue
            teile = z.split("\t")
            if len(teile) < 2:
                continue
            # PowerShell schreibt die Sekunden in deutscher Schreibweise mit Komma
            eintraege.append((float(teile[0].replace(",", ".")), teile[1]))
    lieder = []
    for i, (t, titel) in enumerate(eintraege):
        leer = titel in ("", "<ende>", "Spotify", "Spotify Premium", "Spotify Free")
        if leer:
            continue
        ende = eintraege[i + 1][0] if i + 1 < len(eintraege) else None
        if ende is None:
            continue
        lieder.append((t, ende, titel))
    return lieder


def messe(wav):
    a = subprocess.run([OFFLINE, wav], capture_output=True)
    txt = a.stdout.decode("utf-8", "replace")
    erg = {"tonart": "-", "bpm": "-", "stab": "-", "gesendet": "nichts",
           "konf": "-", "rkonf": "-", "ab": "-", "wechsel": 0}
    tb = txt.split("--- Tonart ---")
    kopf = tb[1] if len(tb) > 1 else txt
    m = re.search(r"^Ergebnis:\s+(\S+)", kopf, re.M)
    if m:
        erg["tonart"] = m.group(1)
    m = re.search(r"^Median:\s+([\d.]+) BPM, davon (\d+) %", txt, re.M)
    if m:
        erg["bpm"], erg["stab"] = m.group(1), m.group(2)
    m = re.search(r"-> Grundton (\S+)", txt)
    if m:
        erg["gesendet"] = m.group(1)
    # letzte Zeile des Sicherheitsverlaufs
    letzte = re.findall(r"^\s*[\d.]+ s: (\S+)\s+(\d+) %\s+(\d+) %", txt, re.M)
    if letzte:
        erg["konf"], erg["rkonf"] = letzte[-1][1], letzte[-1][2]
    # Wechsel der angezeigten Tonart im Abschnitt "--- Tonart ---"
    tb = txt.split("--- Tonart ---")
    if len(tb) > 1:
        kopf = tb[1].split("--- Ausgabe")[0]
        w = re.findall(r"^\s+([\d.]+) s: (\S+)", kopf, re.M)
        erg["wechsel"] = len(w)
        if w:
            erg["ab"] = w[-1][0]
            for t, k in w:
                if k == erg["tonart"]:
                    erg["ab"] = t
                    break
    return erg, txt


def main():
    ziel = os.path.join(os.environ["LOCALAPPDATA"], "BeatBridge", "testmaterial")
    wav = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ziel, "playlist.wav")
    prot = os.path.splitext(wav)[0] + ".titel.txt"
    # Eigener Teilordner je Mitschnitt, damit sich zwei Messreihen nicht ins Gehege kommen
    teilordner = os.path.splitext(wav)[0] + "_teile"
    if not os.path.isdir(teilordner):
        os.makedirs(teilordner)

    lieder = lies_protokoll(prot)
    print("%d Lieder im Protokoll\n" % len(lieder))

    kopf = ("Nr Lied                           Soll      erkannt      ab       W Sich Grund "
            "gesendet  Soll-Ton  BPM     stab")
    print(kopf)
    print("-" * len(kopf))
    treffer = tontreffer = 0
    zeilen = []
    for i, (a, b, titel) in enumerate(lieder, 1):
        # Rand abschneiden: der Titelwechsel wird bis zu 1 s zu spaet bemerkt, und am
        # Ende blendet Spotify ueber.
        va, vb = a + 2.0, max(a + 5.0, b - 2.0)
        teil = os.path.join(teilordner, "%02d_%s.wav" % (i, slug(titel)))
        subprocess.run([sys.executable, "-I", SCHNITT, wav, teil, "%.2f" % va, "%.2f" % vb],
                       capture_output=True)
        erg, txt = messe(teil)
        soll = soll_fuer(titel)
        sollton = sendeton(soll) if soll != "?" else "?"
        ok = "OK" if erg["tonart"] == soll else "  "
        tonok = "OK" if erg["gesendet"] == sollton else "  "
        if erg["tonart"] == soll:
            treffer += 1
        if erg["gesendet"] == sollton:
            tontreffer += 1
        print("%2d %-30s %-9s %s %-10s %-8s %d %4s %5s %-9s %-9s %-7s %3s%%"
              % (i, titel[:30], soll, ok, erg["tonart"], erg["ab"], erg["wechsel"],
                 erg["konf"], erg["rkonf"], erg["gesendet"], tonok + " " + sollton,
                 erg["bpm"], erg["stab"]))
        zeilen.append((titel, soll, erg, txt, teil, va, vb))

    print("\nTonart richtig: %d von %d" % (treffer, len(lieder)))
    print("Grundton (das, was der Deluge bekommt) richtig: %d von %d" % (tontreffer, len(lieder)))
    print("\nSchnipsel in %s" % teilordner)

    # Ausfuehrliche Ausgabe der Fehlschlaege zum Nachsehen
    for titel, soll, erg, txt, teil, va, vb in zeilen:
        if erg["tonart"] != soll and soll != "?":
            print("\n" + "=" * 70)
            print("FALSCH: %s  (Soll %s, erkannt %s)  %s" % (titel, soll, erg["tonart"], teil))
            tb = txt.split("--- Tonart ---")
            if len(tb) > 1:
                print(tb[1].split("--- Sicherheit")[0].rstrip())


main()
