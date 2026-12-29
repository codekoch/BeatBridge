# Fremde Daten und Bestandteile

Der Code dieses Projekts steht unter der [MIT-Lizenz](LICENSE). **Ausgenommen sind die
folgenden Bestandteile**, für die eigene Bedingungen gelten.

## Tonartprofil 1 – CC BY-SA 4.0

Die beiden Zahlenreihen `kMaj2` und `kMin2` (je zwölf Werte) in
`src/dsp/key_detector.cpp` stammen aus dem Projekt
[ifeelvoid/keyfinder](https://github.com/ifeelvoid/keyfinder), Datei
`Sources/KeyFinderEngine/Sources/KeyFinderEngine/KeyDetector.swift`, Stil „edm". Die Werte
wurden unverändert übernommen.

Laut dessen [CREDITS.txt](https://github.com/ifeelvoid/keyfinder/blob/main/packaging/CREDITS.txt)
sind sie aus diesen Annotationen abgeleitet:

* GiantSteps+ v2 key annotations – <https://zenodo.org/records/4153506>
* GiantSteps-MTG / Beatport EDM Key dataset, Annotatoren Eduard Mas Marín und
  Ángel Faraldo – <https://zenodo.org/records/1101082>

Lizenz dieser Zahlenreihen:
[Creative Commons Attribution-ShareAlike 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
Sie sind auch in den daraus gebauten Fassungen enthalten, also in `BeatBridge.exe` und in
der WebApp (`demo/index.html`), und dort als Standard eingeschaltet.

Wer das Projekt ohne diese Daten verwenden will, löscht beide Zahlenreihen und setzt
`profil_` in `src/dsp/key_detector.h` auf 0. Dann gilt das Profil nach David Temperley.
`[analyse] tonartprofil=0` in `beatbridge.ini` schaltet sie nur ab, entfernt sie aber
nicht aus der Datei.

## Laufzeitumgebung der WebApp

`demo/index.html` enthält ein mit [Emscripten](https://emscripten.org) erzeugtes
WebAssembly-Modul samt Laufzeitcode (Emscripten: MIT / University of Illinois/NCSA;
Systembibliotheken musl: MIT, libc++: Apache 2.0 mit LLVM-Ausnahme).

## Verfahren

Die Takterkennung folgt dem Verfahren **BTrack** von Adam Stark (Queen Mary University of
London). Die Schätzung der Stimmung eines Stücks geht auf eine Idee aus
`ifeelvoid/keyfinder` zurück (Code dort MIT).
