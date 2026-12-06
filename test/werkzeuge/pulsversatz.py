# -*- coding: utf-8 -*-
"""Legt eine Testdatei neben die Seite, damit der Messlauf sie abrufen kann.

Idee des Nutzers (5.12.2026): Die Puls-Zeitpunkte der Seite gegen die bekannten
Kickzeiten einer Datei halten. Genau das macht __viz.messLauf() - es braucht die WAV und
ihre Begleitdatei aber ueber HTTP, weil eine Seite keine lokale Datei ohne Nutzergeste
oeffnen darf. Die exe liefert alles aus, was neben der Seite liegt; dieses Skript legt
die Dateien dorthin und raeumt sie hinterher wieder weg (die WAV ist 6 MB und hat im
OneDrive-Ordner nichts verloren).

Aufruf:
    python test\\werkzeuge\\pulsversatz.py test\\testbeat.wav      legt sie hin
    python test\\werkzeuge\\pulsversatz.py --aufraeumen            entfernt sie wieder

Danach in der Browser-Konsole der Seite:

    const t = await (await fetch('/testbeat.truth.txt')).text();
    const soll = t.split('\\n').filter(z => z.startsWith('kick '))
                  .map(z => parseFloat(z.slice(5)));
    await __viz.messLauf('/testbeat.wav', 50);     // spielt ab und zeichnet auf
    __viz.messVergleich(soll, 8);                  // Auswertung, erste 8 s ausgelassen

Gemessen wird die Kette Ton -> Analyse -> Vorhersage -> Puls. Die Bildausgabe
(Browser-Compositing, Monitor) steckt NICHT darin - die ist von innen nicht messbar.
"""
import os
import shutil
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
WURZEL = os.path.dirname(os.path.dirname(HIER))
WEB = os.path.join(WURZEL, "web")


def aufraeumen():
    weg = []
    for n in os.listdir(WEB):
        if n.lower().endswith((".wav", ".truth.txt")):
            os.remove(os.path.join(WEB, n))
            weg.append(n)
    print("entfernt: " + (", ".join(weg) if weg else "nichts"))


def hinlegen(wav):
    if not os.path.exists(wav):
        print("fehlt: " + wav)
        return 2
    truth = os.path.splitext(wav)[0] + ".truth.txt"
    shutil.copy2(wav, os.path.join(WEB, os.path.basename(wav)))
    print("kopiert: " + os.path.basename(wav))
    if os.path.exists(truth):
        shutil.copy2(truth, os.path.join(WEB, os.path.basename(truth)))
        print("kopiert: " + os.path.basename(truth))
    else:
        print("Hinweis: keine Begleitdatei " + os.path.basename(truth) +
              " - ohne sie gibt es keine Soll-Kickzeiten zum Vergleichen.")
    print("\nJetzt BeatBridge.exe starten und in der Browser-Konsole:")
    print("  const t=await (await fetch('/%s')).text();" % os.path.basename(truth))
    print("  const soll=t.split('\\n').filter(z=>z.startsWith('kick ')).map(z=>parseFloat(z.slice(5)));")
    print("  await __viz.messLauf('/%s',50);" % os.path.basename(wav))
    print("  __viz.messVergleich(soll,8);")
    print("\nDanach aufraeumen:  python test\\werkzeuge\\pulsversatz.py --aufraeumen")
    return 0


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    if sys.argv[1] == "--aufraeumen":
        aufraeumen()
        return 0
    return hinlegen(sys.argv[1])


sys.exit(main())
