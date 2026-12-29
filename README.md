# BeatBridge

**[→ Demo im Browser ausprobieren](https://codekoch.github.io/BeatBridge/)**
(Chrome oder Edge; Mikrofon, eigene Audiodatei oder eingebauter Demo-Beat)

![Die WebApp mit der Sog-Spirale und der Bedienoberfläche](docs/bilder/bedienung.jpg)

Echtzeit-Takterkennung, MIDI-Clock, Tonarterkennung und ein WebGL-Visualizer mit rund
70 Szenenfamilien – in zwei Ausgabeformen, die **dieselbe Analyse** benutzen:

| Form | Was sie kann |
| :-- | :-- |
| **WebApp** (eine HTML-Datei) | Läuft im Browser, auch per Doppelklick. Analyse als WebAssembly, MIDI über Web MIDI. Tonquelle: Bildschirmfreigabe, Mikrofon, Datei oder Demo-Beat. |
| **`BeatBridge.exe`** (Windows) | Nimmt den **Systemton** per WASAPI-Loopback auf, ohne Dialog. MIDI-Clock in einem eigenen Echtzeit-Thread (MMCSS „Pro Audio", Jitter 0,07 ms im Mittel). Liefert die Seite über `localhost` aus. |

Die Analyse liegt nur einmal vor, in `src/dsp/` (reines C++17 ohne
Plattformabhängigkeiten). Die WebApp übersetzt genau diese Dateien nach WebAssembly –
jede Verbesserung wirkt damit in beiden Formen.

## Was drinsteckt

* **Takterkennung** nach dem BTrack-Verfahren (Adam Stark, QMUL), erweitert um einen
  Kammfilter, der die halbe Periode mitzählt, Viterbi-Glättung und eine Phasenregelung,
  die metrische Versetzungen (Hi-Hats auf der Sechzehntel) erkennt und abwartet.
* **MIDI-Clock** mit 24 PPQN, Start/Stop, Schwungrad und Fixier-Modus.
* **Tonarterkennung** über Chroma mit Obertonunterdrückung, Stimmungskorrektur,
  Akkorddauer-Kriterium und einer Sicherheitsangabe, die sagt, wie verlässlich sie ist.
* **Instrumententrennung** (Kick, Snare, Hi-Hat) und **Abschnittserkennung**
  (Strophe/Refrain, Break, Drop).
* **Visualizer** mit 2D- und 3D-Baukasten, einer Formel-Grammatik mit Mutation und
  Kreuzung („Evolution"), 26 Epochen-Stilen, Retrospiel-Zitaten und
  Wahrnehmungstäuschungen; Szenenwechsel als optischer Fluss-Morph nach Horn–Schunck.
* **Deluge-Anbindung**: sendet den erkannten Grundton als TRANSPOSE-Befehl an einen
  Synthstrom Deluge.

| | |
| :-: | :-: |
| ![Szenenwechsel als Fluss-Morph](docs/bilder/morph.jpg) | ![Doom-Zitat mit Raycasting](docs/bilder/doom.jpg) |
| Szenenwechsel als optischer Fluss-Morph: die weichende Szene fließt über 24 Schläge in die neue | Raycasting-Zitat mit Nukage-Boden, Wandpaneelen und Lichtstufen – wie die Vorlage von 1993 |

Jede Änderung an der Analyse wird gemessen, nicht geschätzt. Die Messwerte und die
Begründung jeder Entscheidung stehen in `docs/stufe1_messwerte.md`; `CLAUDE.md`
beschreibt den Weg und enthält auch die Verfahren, die **verworfen** wurden, samt Zahlen.

## Was in diesem Repository fehlt – und warum

* **`test/*.wav`** – die Testlieder sind Mitschnitte kommerzieller Aufnahmen und werden
  nicht weitergegeben. Ihre Tempi und Tonarten stehen als Messdaten in
  `test/werkzeuge/lieder.py`. Ein eigenes Testsignal mit bekannten Zeitpunkten erzeugt
  `bb_gensignal` (siehe unten) – damit laufen alle Messungen außer denen an echter Musik.
* **`illusionsBilder/`** – gesammelte Wahrnehmungstäuschungen, als Vorlage gedient. Die
  Szenen der Seite sind Nachbauten der Wirkprinzipien, nicht diese Bilder.

## Stufe 1

`BeatBridge.exe` nimmt den Systemton per WASAPI-Loopback auf, erkennt Tempo, Schlagphase,
Instrumente, Abschnittswechsel und Tonart, sendet eine MIDI-Clock (24 PPQN) aus einem
eigenen Echtzeit-Thread und liefert die vorhandene WebGL-Seite `web/beat-visualizer.html`
über `localhost` aus. Die Seite bezieht ihre Werte dann über eine WebSocket-Verbindung
aus der exe und rechnet nur noch die Grafik.

Die Analyse ist aus der Browser-Version (Version 18) portiert – dieselben Verfahren,
dieselben Parameter. Gemessen wird sie mit `bb_offline` (siehe unten).

## Bauen

Voraussetzung: **Visual Studio Build Tools** mit der Arbeitslast „Desktopentwicklung mit C++".
CMake und Ninja bringen die Build Tools mit; sonst wird ein vorhandenes `cmake` benutzt.

```powershell
.\build.ps1
```

Bricht das mit „die Ausführung von Skripts auf diesem System deaktiviert ist“ ab, dann
verbietet die PowerShell-Richtlinie das Skript (Windows liefert `Restricted` aus). Ohne
etwas am System zu ändern geht es so:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

Dauerhaft – gilt nur für das eigene Benutzerkonto, erlaubt örtliche Skripte und blockiert
weiterhin unsignierte aus dem Netz:

```powershell
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
```

Die Zeile „Der Befehl vswhere.exe ist entweder falsch geschrieben …“ beim Bauen ist
harmlos: Sie kommt aus `vcvars64.bat` der Build Tools, nicht aus `build.ps1`. Solange
danach „Fertig“ steht, ist alles gebaut.

Ergebnis in `build\`:

| Datei | Zweck |
| :-- | :-- |
| `BeatBridge.exe` | die Anwendung (x64, statische Laufzeit, keine DLLs nötig) |
| `bb_offline.exe` | Offline-Messung einer WAV-Datei gegen bekannte Zeitpunkte |
| `bb_gensignal.exe` | erzeugt das Testsignal (Demo-Beat der HTML-Version) |

Gebaut wird mit `/MT`, x64, ohne externe Bibliotheken. Gelinkt werden nur
`ole32`, `avrt`, `winmm` und `ws2_32`.

Die Zwischendateien liegen in `%LOCALAPPDATA%\BeatBridge\build`, nicht im Projektordner:
Der wird von OneDrive synchronisiert, was beim Linken die exe sperrt (Fehler LNK1104)
und tausende Objektdateien in die Cloud spiegelt. Nur die fertigen exe-Dateien werden
nach `build\` kopiert.

## Starten

```powershell
.\build\BeatBridge.exe
```

Mehr ist nicht zu tun: Die exe nimmt den Systemton auf, öffnet den Browser auf
`http://127.0.0.1:8750/`, und die Seite verbindet sich selbst mit ihr – ohne
Quellenauswahl, ohne Freigabedialog. Die anderen Quellen der Seite (Freigabe, Mikrofon,
Datei, Demo) bleiben über den Knopf **Quelle** erreichbar; dann rechnet die Seite wieder
selbst und ihre eigenen MIDI-Bedienelemente kommen zurück.

Soll BeatBridge mit Windows starten:

```powershell
.\build\BeatBridge.exe --autostart ein
```

(`--autostart aus` entfernt den Eintrag wieder, `--autostart status` zeigt ihn an. Es
wird nur ein Eintrag unter `HKCU\...\Run` gesetzt, nichts anderes am System geändert.)

### Bedienung in der Seite

Im BeatBridge-Modus ist die Seite die Bedienoberfläche der exe. Unter
**BeatBridge: MIDI-Clock & Tonart → Deluge** stehen Gerät, Abtastrate und MIDI-Ausgang,
dazu die Schalter, die im Betrieb etwas ändern:

| Bedienelement | wirkt auf |
| :-- | :-- |
| **Pulsquelle** (Auswahlfeld) | woher der Puls der Grafik seine Lage nimmt. **Kick-Takt** (Standard): Tempo aus der Takterkennung, Lage aus den erkannten Kicks. **Vorhersage**: nur die Takterkennung. **Nur Kick**: reine Reaktion – in Kick-Pausen kein Puls, und der Puls-Versatz kann dann nur nach hinten schieben. |
| **Puls-Versatz** (Regler, dazu −5/+5 für die Feineinstellung) | nur die Grafik: schiebt den Puls gegen den Ton. Größer = Grafik früher. Gleicht Lautsprecher- und Bildschirmverzögerung aus. |
| Kick-Empfindlichkeit | die Analyse in der exe |
| Empfindlichkeit Musikwechsel | die Abschnittserkennung in der exe |
| MIDI-Clock senden, Clock-Versatz, Fixieren | die MIDI-Clock der exe |
| Grundton senden, Oktave, Jetzt senden, Lernnote | die Deluge-Ausgabe der exe |
| **💾 Als Starteinstellung speichern** | schreibt die jetzigen Werte nach `beatbridge.ini` |
| Regler zurücksetzen | holt die Werte aus `beatbridge.ini` zurück (speichert nicht) |

Die beiden unteren Knöpfe sind leicht zu verwechseln, deshalb der Hinweis: Der obere
**speichert**, der untere **setzt zurück**. Ohne Speichern gelten Änderungen nur bis zum
Beenden. Beim Start übernimmt die Seite die Werte aus der exe – im BeatBridge-Modus ist
die INI die maßgebliche Stelle, nicht der Browser-Speicher.

**Den Puls einstellen:** Musik mit klarem Beat laufen lassen und am Puls-Versatz drehen,
bis das Pulsieren genau auf dem Schlag sitzt. Die beiden kleinen Knöpfe gehen in
5-ms-Schritten; der eingestellte Wert wird eingeblendet. Der Wert ist rein optisch und
beeinflusst die MIDI-Clock nicht – die hat ihren eigenen Versatz.

Genauer geht es mit den beiden Knöpfen darunter:

* **„Puls eichen"** spielt ein eigenes Testsignal und misst, wie weit die Analyse dem Ton
  nachläuft. Während der Eichung darf **kein anderer Ton laufen** – die Musikanwendung
  also erst danach öffnen. Der Vorschlag wird angezeigt, nicht von selbst übernommen.
* **„Ton/Bild abgleichen"** schaltet eine karge Testszene ein, dazu den Prüfklick.
  Die Szene zeigt **fünf Scheiben**, von links nach rechts mit −40 / −20 / 0 / +20 /
  +40 ms Versatz; die weiße in der Mitte ist 0. Welche mit dem Klick zusammenfällt, nennt
  den Versatz in Millisekunden – den trägt man mit **umgekehrtem** Vorzeichen als
  Puls-Versatz ein. **Wechselt** die passende Scheibe von Schlag zu Schlag, ist damit die
  Schwankung beziffert („zwischen der zweiten und der vierten" heißt ±20 ms).
  **Ein zweiter Klick auf den Knopf beendet den Abgleich** und stellt Szenenwechsel,
  Nachleuchten und Prüfklick wieder her.

Das ist die einzige Größe, die sich von innen nicht messen lässt: Wann das Bild wirklich
leuchtet, weiß nur das Auge davor. Gleichzeitigkeit von Ton und Bild beurteilt ein Mensch
auf etwa 20 ms genau – **welche von fünf Marken** passt, kann er dagegen sicher sagen.
Darauf beruhen die fünf Scheiben.

**Wenn die Scheibe wechselt**, liegt es fast immer an der Bildrate: Ein Blitz kann nur in
einem Bild erscheinen, also ist die Unsicherheit etwa eine Bilddauer. In der
Browser-Konsole nennt `__viz.pulsStand().bildrate` Median, 90 % und Maximum der
Bilddauer; die **Spanne** ist die aussagekräftige Zahl. Liegt der Median bei 17 ms und
das Maximum bei 60, ruckelt es – dann hilft der Sparmodus mehr als jeder Regler.

Tasten im Konsolenfenster:

| Taste | Wirkung |
| :-- | :-- |
| Leertaste | MIDI-Clock fixieren / lösen (Tempo fest, nur Drift wird nachgeführt) |
| `m` | MIDI-Clock an / aus |
| `+` / `-` | Versatz um 5 ms verschieben (positiv = Clock früher) |
| `j` | Jitter-Statistik ausgeben und Zähler zurücksetzen |
| `d` | Grundton der Tonart erneut an den Deluge senden |
| `t` | Lernnote an den Deluge (zum Einlernen von TRANSPOSE) |
| `o` | Oktave der Grundton-Note umschalten: 36 / 48 / 60 / 72 (C2…C5), sendet gleich erneut |
| `s` | Einstellungen nach `beatbridge.ini` schreiben |
| `r` | Takterkennung zurücksetzen |
| `w` | Mitschnitt sofort in die Datei nachtragen (nur mit `--record`) |

In der **Seite** wählen die Ziffern `1`–`9` die handgebauten Spezialszenen, die Taste `i`
schaltet der Reihe nach durch alle. Dazu gehören seit dem 1.12.2026 sieben neue:
**Schlangenraeder, Sog-Spirale, Sogtunnel, Doppelwirbel, Cafe-Wand, Ouchi-Beben,
Funkelgitter** – Wahrnehmungstäuschungen und Spiralen, die im Takt pulsieren.
| `h` | Hilfe |
| `q` | Ende (sendet 0xFC) |

Die Leertaste wirkt auch in der Seite: sie schickt den Befehl an die exe.

`BeatBridge.exe --ports` listet die MIDI-Ausgänge auf.

`BeatBridge.exe --record <datei.wav>` schneidet den Systemton nebenher mit. Gedacht für
die Fehlersuche: Ein Lied, das falsch erkannt wird, lässt sich nur untersuchen, wenn es
als Datei vorliegt – Streaming gibt es nicht zum Mitnehmen. Geschrieben wird laufend, es
gibt also keine Längengrenze, und die Datei ist schon während der Aufnahme lesbar. Wird
das Fenster hart geschlossen, bleibt sie trotzdem brauchbar (es fehlen höchstens die
letzten 10 Sekunden im Kopf, die `bb_offline` wieder mitzählt).

## Weitergeben

`BeatBridge.exe` ist **alles, was gebraucht wird** – eine einzige Datei, rund 650 kB:

* Die Seite `beat-visualizer.html` steckt in der exe (beim Bauen eingebettet, siehe
  `cmake/embed_file.cmake`). Liegt eine `web\beat-visualizer.html` neben der exe, hat die
  Vorrang – so lässt sich die Seite weiter bearbeiten, ohne neu zu bauen.
* Gebaut mit `/MT`: **kein Visual-C++-Redistributable** nötig.
* Gelinkt werden nur Windows-eigene Bibliotheken (WASAPI, WinMM, Winsock).
* `beatbridge.ini` legt die exe beim ersten Start selbst an.
* `dist\LIESMICH.txt` ist die Anleitung für Empfänger (Starten, SmartScreen, Tasten,
  MIDI, Deluge). `build.ps1` legt sie mit nach `build\`; sie ist optional, die exe läuft
  auch ohne. Beim Bearbeiten daran denken, dass sie in UTF-8 **mit** Kennung (BOM) und
  mit CRLF gespeichert sein will, damit der Editor eines Empfängers die Umlaute trifft.

Zu erwarten auf einem fremden Rechner:

| Punkt | Was passiert |
| :-- | :-- |
| **SmartScreen beim ersten Start** | Windows zeigt „Der Computer wurde geschützt" – die exe ist nicht signiert. Über „Weitere Informationen → Trotzdem ausführen". Eine Signatur bräuchte ein kostenpflichtiges Zertifikat. |
| **Firewall** | Keine Meldung und keine Freigabe nötig: Der Server hört nur auf `127.0.0.1`. |
| **Audiogerät** | Die exe nimmt das Standard-Wiedergabegerät und dessen Abtastrate, egal welche. |
| **MIDI-Ausgang** | `[midi] ausgang=UM-ONE` ist nur ein Namensteil. Wird nichts Passendes gefunden, nimmt sie den ersten Ausgang und schreibt die Liste in die Konsole. `--ports` listet sie auf. **In der Seite ist der Ausgang im Betrieb wählbar** – nötig, sobald mehrere MIDI-Anschlüsse vorhanden sind. |
| **Windows-Version** | Windows 10 oder 11, x64. |

**Tragbar oder fest installiert:** Die Einstellungen liegen neben der exe – die exe lässt
sich also auf einen Stick legen und wandert mit ihren Einstellungen. Liegt sie in einem
geschützten Ordner (etwa `C:\Programme`), wird stattdessen nach
`%APPDATA%\BeatBridge\beatbridge.ini` gespeichert; gelesen wird weiterhin bevorzugt die
Datei neben der exe. Welcher Pfad gilt, schreibt die exe beim Start in die erste Zeile.

## Einstellungen

`beatbridge.ini` liegt neben der exe und wird beim ersten Start angelegt.
Die Werte sind in der Datei kommentiert. Wichtig:

* `[midi] ausgang=UM-ONE` – Namensteil genügt. Wird nichts gefunden, nimmt die exe den
  ersten Ausgang und schreibt die Liste in die Konsole. **Im Betrieb umschaltbar:** In der
  Seite stehen unter „MIDI-Clock“ und „Deluge“ je ein Auswahlfeld mit allen Ausgängen der
  exe; „💾 Als Starteinstellung speichern“ schreibt die Wahl hierher. Gespeichert wird der
  **Name**, nicht die Nummer – Nummern verschieben sich, wenn ein Gerät an- oder
  abgesteckt wird. Hat die Grundton-Ausgabe keinen eigenen Ausgang, wandert sie mit dem
  der Clock mit; wer dort ausdrücklich „– keiner –“ wählt, schaltet sie ab.
* `[analyse] snarekoerper=300` – trennt die Snare von der Kick: Gemeldet wird nur, wenn
  der Energiezuwachs bei 150–400 Hz unter diesem Vielfachen des Zuwachses im Snare-Band
  1,5–5 kHz liegt (Prozent). Grund: Die Tieftonenergie einer Kick erscheint im Snare-Band
  als Spektralleckage des Analysefensters. Hebt die Snare-Genauigkeit am Testsignal von
  57 % auf 94 %, ohne eine Snare zu verlieren; an echter Musik ohne Wirkung (gemessen).
  `0` schaltet es ab.
* `[midi] versatz=0` – einmalige Kalibrierung gegen die Latenz des Empfängers.
* `[analyse] vorlauf=0` – Puls-Versatz der Grafik in ms (Standard 0, positiv = Grafik früher).
* `[deluge] mindestsicherheit=80` – der Grundton wird erst gesendet, wenn die Tonart zu
  mindestens so viel Prozent sicher ist. „Jetzt senden" und die Taste `d` umgehen das.
  An zehn Liedern gemessen: Bei 80 % wird in 59 % der Zeit gesendet, und in 4,4 % der
  Fälle ist der Grundton dabei falsch. 70 % bringt 63 % Sendezeit bei 6,6 % Fehlern,
  **ab 60 % steigt der Fehleranteil auf 14 %**. Nach oben ist die Kurve flach: 90 %
  kostet nur zwei Prozentpunkte Sendezeit. Mehr dazu in `docs/stufe1_messwerte.md`,
  Abschnitt 11.
* `[deluge] oktave=60` – Lage der gesendeten Note (36 = C2 … 72 = C5). **Wirkt am Gerät
  hörbar** (48 gegen 72 geprüft), ist also einzustellen und nicht beliebig. Umschalten im
  Betrieb: in der Seite unter „Oktave“ oder mit Taste `o`; beide senden den Grundton gleich
  erneut, damit man die Wirkung sofort hört. `s` schreibt den Wert in die INI.
* `[deluge] grundton=1` – sendet den Grundton der erkannten Tonart als Note auf dem
  TRANSPOSE-Kanal (mit `0` abschaltbar). Findet sich kein Ausgang mit „deluge" im Namen
  (der Normalfall, wenn der Deluge am UM-ONE hängt), wird der Clock-Ausgang benutzt.

  **Am Deluge dafür nötig** (Community-Firmware):
  1. `SETTINGS > MIDI > CMD > TRANSPOSE` auswählen, `LEARN` halten und eine Note auf
     dem eingestellten Kanal senden (Taste `t` in der Konsole). Der Deluge lernt dabei
     den **ganzen Kanal**, nicht die einzelne Note.
  2. `SETTINGS > MIDI > TRANSPOSE` auf **CHROMATIC** stellen. Bei `IN-SCALE` werden
     tonleiterfremde Noten ignoriert – ein Grundtonwechsel käme dann oft gar nicht an.
  3. Die erste Verschiebung bewegt den Grundton laut Dokumentation höchstens um eine
     Quinte zur nächstliegenden passenden Note; die Oktave bestimmt die erste Note
     nach dem Laden eines Songs.
* `[server] port=8750`, `browseroeffnen=1`.

## Messen

```powershell
.\build\bb_gensignal.exe test\testbeat.wav 32 48000
.\build\bb_offline.exe  test\testbeat.wav
.\build\bb_offline.exe  test\93BPM_G_Dur_Creep.wav --soll 93
```

`bb_gensignal` erzeugt den Demo-Beat (124 BPM, Strophe/Refrain alle 8 Takte, Kick-Pausen)
als WAV und schreibt alle bekannten Zeitpunkte in eine Begleitdatei `*.truth.txt`.
`bb_offline` schickt die Datei durch dieselbe DSP-Bibliothek, die auch in der exe läuft,
und misst Takt, Instrumente, Abschnitte und Tonart dagegen. Mit einer echten Musikdatei
(ohne Begleitdatei) wird der Verlauf berichtet; `--soll <bpm>` vergleicht zusätzlich gegen
ein bekanntes Tempo.

Gelesen werden **WAV, MP3, M4A, WMA und FLAC** – alles, was Windows selbst dekodieren kann
(Media Foundation). Weitere Schalter: `-v` für die ausführliche Diagnose,
`--prior <bpm> <oktaven>` für das Vorgewicht der Tempo-Schätzung (Standard 110 und 0,6),
`--okt <anteil>` für die abgeschaltete Oktav-Korrektur.

Bei echter Musik sagt der Mittelwert der BPM wenig: Ein Mittel von 90 BPM kann auch
heißen, dass die Erkennung zwischen 72 und 145 pendelt. Aussagekräftig sind die beiden
Zahlen darunter – **Stabilität** (Anteil innerhalb 2 % des Medians) und der Anteil der
Zeit auf dem Soll-Tempo.

Die aktuellen Messwerte stehen in [docs/stufe1_messwerte.md](docs/stufe1_messwerte.md).

## Aufbau

```
src/dsp/        Analyse (identisch in exe und Offline-Test)
   fft, odf_core        Anschlagsfunktion + Bandenergien (1024/512)
   chroma_core          Chromagramm für die Tonart (8192/4096)
   spectrum_analyser    Nachbildung des Web-Audio-AnalyserNode
   beat_tracker         BTrack-Verfahren + Taktgeber (PLL mit Schwungrad)
   instruments          Kick / Snare / Hi-Hat
   sections             Abschnittswechsel
   key_detector         Tonart (Temperley + Bass-Grundton)
   analyzer             setzt alles zusammen, veröffentlicht den Zustand
src/audio/      WASAPI-Loopback, WAV-Dateien, Media Foundation (MP3 & Co., nur bb_offline)
src/midi/       WinMM-Ausgang, Clock-Thread
src/net/        HTTP- und WebSocket-Server (Winsock), SHA-1/Base64
src/app/        main, Einstellungen
src/tools/      Offline-Messung, Testsignal-Generator
web/            die unveränderte Grafik plus die neue Quelle „BeatBridge"
```

Drei Threads: Aufnahme + Analyse (MMCSS „Pro Audio"), MIDI-Clock (MMCSS „Pro Audio",
QPC, `timeBeginPeriod(1)`), Server (normale Priorität). Der Zustand geht über einen
Lock-free-Dreifachpuffer vom Analyse-Thread an die anderen; im Analyse-Thread gibt es
keine Sperren und keine Speicheranforderungen pro Block.

## Bekannte Grenzen

* Belegt ein anderes Programm das Wiedergabegerät exklusiv (Exclusive Mode), liefert der
  Mixer kein Signal. Die exe meldet das beim Start.
* Bei Stille kommen vom Loopback keine Pakete; die exe schiebt Nullwerte ein, damit die
  Zeitachse und damit das Schwungrad weiterlaufen.
* Der Server hört nur auf `127.0.0.1`, ist also nicht aus dem Netz erreichbar.
* Am Deluge bestätigt: TRANSPOSE setzt nach dem Einlernen den Grundton, die Oktave wirkt
  hörbar mit, und die Tempoanzeige stimmt mit der exe überein (verglichen bei fixierter
  Clock). Nicht eigens geprüft ist ein langsamer Drift der Tempoanzeige über mehrere
  Minuten.

## Lizenz

Der Code steht unter MIT – siehe [LICENSE](LICENSE). **Ausnahme:** Das standardmäßig
benutzte Tonartprofil (24 Zahlen in `src/dsp/key_detector.cpp`) stammt aus
[ifeelvoid/keyfinder](https://github.com/ifeelvoid/keyfinder), ist aus den Annotationen
GiantSteps+ und GiantSteps-MTG abgeleitet und steht unter
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). Quellen, Urheber und wie
man es entfernt: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Die Takterkennung folgt dem Verfahren von **BTrack** (Adam Stark, Queen Mary University
of London). Die Idee, die Stimmung des Stücks zu bestimmen, kam von
`ifeelvoid/keyfinder` (Code dort MIT). Die FFT ist selbst geschrieben; die exe bindet nur
Windows-eigene Bibliotheken ein.
