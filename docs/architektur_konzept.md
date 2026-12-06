# Architektur- & Umsetzungskonzept: Echtzeit Audio-to-MIDI-Clock, BPM-, Tonart- & Abschnittserkennung mit GPU-Visualizer (Windows)

*Überarbeitete Fassung (Version 2). Grundlage: ursprüngliches Konzept des Nutzers, ergänzt um die Erkenntnisse und Messwerte aus der Browser-Version `web/beat-visualizer.html` (Version 18).*

**Was sich gegenüber Version 1 geändert hat:**
- Umsetzung in **zwei Stufen**: zuerst nur der zeitkritische Teil nativ (`BeatBridge.exe`), die vorhandene WebGL-Grafik wird per lokaler Verbindung angebunden.
- Takterkennung nach dem erprobten **BTrack-Verfahren** (kumulierter Score + Viterbi) statt reiner Autokorrelation mit PI-Regler; konkrete Parameter aus Messungen.
- Neu: **Instrumententrennung** (Kick/Snare/Hi-Hat) und **Abschnittserkennung** (Strophe/Refrain) für die Grafik.
- Tonart: **Obertonunterdrückung, Transienten-Unterdrückung und Bass-Grundton-Bewertung** ergänzt (unterscheidet d-Moll von F-Dur); Ausgabe an den Synthstrom Deluge mit dokumentierter Einschränkung.
- Realistische Latenz- und Jitterangaben, MIDI-Clock-Fixierung, angepasste Bedienelemente.

---

## 1. Umsetzung in zwei Stufen

| | Stufe 1: `BeatBridge.exe` (jetzt) | Stufe 2: Grafik nativ (später, optional) |
| :--- | :--- | :--- |
| Audio, Analyse, MIDI | nativ (C++17, WASAPI, WinMM) | unverändert |
| Grafik | bestehende HTML/WebGL-Seite, von der exe über `localhost` ausgeliefert und per WebSocket gespeist | DirectX 11 / HLSL, ImGui-Overlay |
| Aufwand | mittel | hoch (ca. 70 Szenenfamilien portieren) |
| Nutzen | Systemton ohne Freigabedialog, Clock unabhängig von Grafiklast, Echtzeit-Priorität | weniger Abhängigkeit vom Browser; für die Latenz kaum Gewinn |

Begründung: Die Grafik läuft im Browser bereits auf der GPU. Die Schwachstellen der Browser-Version liegen in der Audioquelle (nur über Bildschirmfreigabe), im fehlenden Echtzeit-Thread und in Stockern des Hauptprogramms. Genau das löst Stufe 1.

---

## 2. Systemarchitektur (Stufe 1: drei entkoppelte Threads + Server)

1. **Audio-DSP-Thread** (MMCSS `"Pro Audio"`):
   * WASAPI-Loopback des Standard-Wiedergabegeräts im Shared Mode.
   * Lock-free: keine Allokationen, keine Mutexe, kein Datei-I/O im Thread.
   * Berechnet Anschlagsfunktion, Takt, Instrumente, Abschnitte, Chroma/Tonart, 64-Band-Spektrum.
   * Schreibt Clock-Steuerdaten in `std::atomic`-Variablen, den Zustand für Grafik/Server in einen Lock-free-Triple-Buffer.
2. **MIDI-Clock-Thread** (MMCSS `"Pro Audio"`):
   * Eigene Zeitschleife auf `QueryPerformanceCounter`, `timeBeginPeriod(1)`, Schlafen + kurzes Warten bis zum Sendezeitpunkt.
   * Erzeugt 24 PPQN über einen eigenen Oszillator, der vom DSP-Thread nur geregelt wird (siehe Abschnitt 4).
   * Sendet `0xF8`, `0xFA`, `0xFC` mit `midiOutShortMsg`; Deluge-Grundton als Note-On/Off.
3. **Server-Thread** (normale Priorität):
   * Kleiner HTTP-Server auf `localhost`, liefert `web/beat-visualizer.html` aus (vermeidet Einschränkungen von `file://`-Seiten).
   * WebSocket: liest den Triple-Buffer 60–120 × pro Sekunde und sendet den Zustand als JSON (Abschnitt 7).
   * Bedienung in Stufe 1 schlicht: Konsolen- oder kleines Statusfenster, Einstellungen in einer JSON/INI-Datei.

In Stufe 2 ersetzt ein Render-Thread (DirectX 11, V-Sync) den Server-Thread und liest denselben Triple-Buffer.

---

## 3. Windows-API-Stack (eine .exe ohne externe DLLs)

| Komponente | API / Bibliothek | Hinweise |
| :--- | :--- | :--- |
| Audio-Loopback | **WASAPI** (`IAudioClient`, `AUDCLNT_STREAMFLAGS_LOOPBACK`) | Kein virtuelles Kabel nötig. Abtastrate des Geräts übernehmen (meist 48 kHz). |
| Thread-Priorität | **MMCSS** (`AvSetMmThreadCharacteristicsW(L"Pro Audio", …)`) | Für DSP- und Clock-Thread. |
| Zeitbasis | `QueryPerformanceCounter`, `timeBeginPeriod(1)` | Hybrid aus Schlafen und kurzem Warten. |
| MIDI | **WinMM** (`midiOutShortMsg`) | Port per Namensteil wählbar (Standard „UM-ONE“). |
| FFT | **KissFFT** oder **pffft** (eingebettet) | BSD-Lizenzen. |
| WebSocket/HTTP | minimale eigene Implementierung (Winsock) oder Header-only-Bibliothek mit freier Lizenz | **Keine GPL/AGPL** (z. B. nicht Essentia, nicht aubio), da die exe weitergegeben werden soll. |
| Build | CMake + MSVC, `/MT`, x64 | Links: `ole32`, `avrt`, `winmm`, `ws2_32`; Stufe 2 zusätzlich `d3d11`, `dxgi`, `d3dcompiler`. |

**Windows-Eigenheiten:**
* **Loopback bei Stille:** Es kommen keine Pakete (`GetNextPacketSize() == 0`). Der DSP-Thread muss die Zeitlücke erkennen und die Analyse mit Nullwerten weiterführen, damit die Zeitachse stimmt. Die Clock läuft unabhängig im Schwungrad-Modus weiter.
* **Exclusive Mode** eines anderen Programms umgeht den Mixer: dann kommt kein Signal. Statusanzeige vorsehen.
* **Gerätewechsel** (z. B. Kopfhörer eingesteckt): Loopback-Stream neu öffnen.

---

## 4. DSP-Pipeline: Tempo, Phase und Schwungrad

### 4.1 Anschlagsfunktion (erprobt)
* Mono-Mix, Hann-Fenster 1024 Samples, Schrittweite 512 (≈ 10,7 ms bei 48 kHz).
* Je Bin `m = log(1 + 100·|X|)`, positiver Zuwachs gegenüber dem **Maximum der drei Nachbar-Bins** des vorigen Frames, nur bis 11 kHz.
* Gewichtung: < 250 Hz ×3, 250 Hz–2,5 kHz ×1,5, darüber ×0,5. Ohne diese Gewichtung rastete die Phase im Test um eine Sechzehntel versetzt auf die Hi-Hats ein.
* Zeitstempel: Frame-Ende minus 8 ms (Frame-Mitte).

### 4.2 Tempo und Phase (nach BTrack, A. Stark, QMUL)
* **Kumulierter Score** über 512 Werte: `CS[n] = 0,1·ODF[n] + 0,9·max_d(w(d)·CS[n−d])`, d ∈ [τ/2, 2τ], `w(d) = exp(−½·(5·ln(d/τ))²)`. Er trägt die Schlagphase durch Passagen ohne Kick.
* **Vorhersage:** Score ohne neue Anschläge τ Schritte fortsetzen, mit Gauß um τ/2 gewichten, Maximum = nächster Schlag. Dadurch sind Schläge **vor** ihrem Eintreffen bekannt.
* **Tempo** bei jedem Schlag: adaptive Schwelle, Autokorrelation, Kammfilter über 4 Vielfache, Vorgewicht log-Gauß um 120 BPM (σ = 0,6 Oktaven), 70–180 BPM in 1-BPM-Schritten, **Viterbi-Glättung** (Übergang `exp(−½((i−j)/2,5)²) + 0,0005`), parabolische Feininterpolation.
* **Einschwingen:** erst nach ≈ 4 s Musik schätzen; einrasten erst, wenn die letzten 4 Schätzungen innerhalb 2 % liegen. Ohne diese Regel rastete die Erkennung im Test anfangs auf 165 statt 124 BPM ein.

### 4.3 Taktgeber (PLL mit Schwungrad)
Statt eines einzelnen PI-Reglers haben sich im Test getrennte, gegen Ausreißer geschützte Regeln bewährt:
* **Tempo:** Abweichungen < 4 % mit Faktor 0,15 nachführen. Größere erst übernehmen, wenn 12 Schläge in Folge dasselbe neue Tempo (± 3 %) melden.
* **Tempo-Feinabgleich:** Ausgleichsgerade durch die letzten 16 Schlagzeitpunkte (Übernahme 0,3, nur bei < 3 % Abweichung).
* **Phase:** Fehler < 12 % der Periode mit 0,35 ausregeln. Größere Abweichungen (Synkopen, Offbeat-Passagen) erst nach 8 Schlägen in Folge mit 0,5.
* **Schwungrad:** Aktivität = gleitender Mittelwert der Anschlagsfunktion gegen ein langsam abklingendes Maximum (aktiv, wenn > 12 %). Ohne Aktivität keine Korrektur, Oszillator läuft weiter; erst nach ≈ 30 s Stille entrasten.

**Messwerte Browser-Version** (synthetischer 124-BPM-Test mit Kick-Pausen):

| | nur Kick (alt) | dieses Verfahren |
| :--- | :--- | :--- |
| BPM-Anzeige | 116–132 | 122,9–124,0 |
| Schlagabweichung Median | 75–98 ms | 9–18 ms |
| Schlagabweichung Maximum | 241 ms | 119 ms |

### 4.4 Instrumententrennung (für die Grafik)
* Aus demselben 1024er-Spektrum, aber mit **linearer** Energie (log-Kompression ließ Rauschen mitzählen).
* Bänder: Kick < 150 Hz, Snare/Clap 1,5–5 kHz, Hi-Hat ≥ 6 kHz. Adaptive Schwelle Mittel + 2σ über 90 Werte, Mindestanteil am Maximum (0,4 / 0,35 / 0,15), Sperrzeiten 110 / 90 / 55 ms.
* Snare nur, wenn ihr Band > 1,3 × Hi-Hat-Band.
* Messwerte: Kick 100 % erkannt / 100 % richtig, Hi-Hat 98 % / 96 %, Snare/Clap 100 % / 62 %.

### 4.5 Abschnittserkennung (Strophe/Refrain, Break, Drop)
* 10 × pro Sekunde: Lautstärke, 6 Bänder, Anschlagsdichte; über 1 s geglättet.
* Vergleich mit Mittel/Streuung der vorangehenden 8 s; Auslösung bei großem Abstand, Mindestabstand 6 s.
* Messwerte: alle Wechsel erkannt, 0,6–1 s nach dem echten Wechsel, keine Fehlauslöser.
* Verwendung: Szenenwechsel der Grafik; optional als MIDI-Ereignis (z. B. Program Change) – mit dem Nutzer abstimmen.

---

## 5. DSP-Pipeline: Tonart

1. **FFT 8192** (Hann), Schrittweite 4096 → 5,4–5,9 Hz Auflösung. Frequenz jeder Spektralspitze **parabolisch interpolieren**, sonst werden tiefe Töne falsch zugeordnet.
2. **Zwei Verteilungen** auf die 12 Halbtöne (A = 440 Hz), Gewicht `sqrt(|X|)`:
   * Töne 55–2000 Hz,
   * **Bass 55–260 Hz** (darunter liegen vor allem Kick-Ausläufer; tiefere Basstöne zählen über ihren 1. Oberton).
3. **Obertonunterdrückung:** Spitzen, die sich als 2.–6. Oberton einer tieferen, mindestens halb so starken Spitze erklären lassen, Gewicht 0,15.
4. **Transienten-Unterdrückung:** Spitzen, die ≈ 90 ms vorher nicht mindestens halb so stark da waren, Gewicht 0,15.
5. **Mittelung ≈ 15 s.** Eine Tonart ergibt sich erst über mehrere Takte; mit 4 s kippte die Erkennung bei jedem Akkord. Nach > 2 s Stille zurücksetzen (neues Lied).
6. **Bewertung aller 24 Tonarten** alle 500 ms:
   `Bewertung = Pearson-Korrelation mit Temperley-Profil + 1,5 × Anteil des Grundtons im Bass`
   Dur `5, 2, 3.5, 2, 4.5, 4, 2, 4.5, 2, 3.5, 1.5, 4` – Moll `5, 2, 3.5, 4.5, 2, 4, 2, 4.5, 3.5, 2, 1.5, 4`.
   Der Bass-Anteil trennt Tonarten mit gleichem Tonvorrat (d-Moll/F-Dur), die die Tonhäufigkeiten allein nicht unterscheiden. Die Quinte im Bass mitzuzählen verschlechterte das Ergebnis.
7. **Hysterese:** Wechsel erst nach ≈ 4 s Bestätigung und > 0,08 Vorsprung.

**Messwerte** (synthetische Testlieder, 120 BPM, Akkorde + Bass + Melodie + Kick):

| Testlied | nur Tonhäufigkeit | mit Bass-Bewertung |
| :--- | :--- | :--- |
| d-Moll natürlich (Dm Dm B C / Dm Gm Dm C) | B-Dur (falsch) | d-Moll nach 15 s, stabil |
| d-Moll harmonisch (Dm Gm A Dm) | d-Moll | d-Moll nach 15 s, stabil |
| F-Dur (F F B C / F Dm B C) | schwankt F-Dur/B-Dur | F-Dur nach 10 s, stabil |

Anlass war ein echtes Lied in d-Moll, das als F-Dur erkannt wurde. Die Gewichte sind an nur drei synthetischen Liedern bestimmt und müssen mit echter Musik überprüft werden.

---

## 6. MIDI-Ausgabe

### 6.1 Clock
* 24 PPQN, Start (`0xFA`) genau auf einem vorhergesagten Schlag, Stop (`0xFC`) beim Ausschalten.
* Phasenregelung bei jedem 24. Impuls, Korrektur auf die folgenden 24 Impulse verteilt.
* **Fixieren** (Taste): Tempo fest, nur Drift ausgleichen (≤ 3 ms pro Viertel, Ausreißer > ⅛ Schlag ignorieren), zusätzlich langsamer Feinabgleich um höchstens ±1 %.
* **Realistische Genauigkeit:** Der Sende-Thread selbst kann unter 0,1 ms Jitter erreichen. Die Übertragung begrenzt aber: Ein Byte dauert auf 5-Pol-MIDI 0,32 ms, USB-MIDI arbeitet in Zeitscheiben von etwa 1 ms. Für den Empfänger ist ±1 ms daher die realistische Größenordnung. Die Browser-Version erreichte mit Zeitstempel-Planung bereits 18,9–21,3 ms Impulsabstand (Soll 20,2 ms).

### 6.2 Tonart an den Synthstrom Deluge (am Gerät bestätigt)
* Die Community-Firmware hat einen globalen MIDI-Befehl **TRANSPOSE** (SETTINGS > MIDI > CMD > TRANSPOSE, lernt einen ganzen Kanal); unter SETTINGS > MIDI > TRANSPOSE ist chromatisch oder skalentreu wählbar. Chromatisch setzen eingehende Noten den Grundton.
* Den **Skalentyp** (Dur/Moll …) per MIDI zu setzen, ist nicht dokumentiert. Daher: Song am Deluge auf eine Dur-Skala stellen und bei Moll-Tonarten den Grundton der **parallelen Dur-Tonart** senden (a-Moll → C). Der Tonvorrat stimmt dann.
* Note-On/Off (60 ms) auf dem Transpose-Kanal (Standard 16), Oktave wählbar (Standard C4 = 60). Nur bei bestätigtem Tonartwechsel senden.
* Am Gerät bestätigt (30.11.2026): TRANSPOSE setzt nach dem Einlernen den Grundton (Modus CHROMATIC), und die Oktave wirkt hörbar mit – sie ist in der Seite einstellbar. Offen: Firmware-Version.

---

## 7. Anbindung der Grafik (Stufe 1)

WebSocket-Nachricht, JSON, 60–120 × pro Sekunde (Vorschlag):

```json
{"bpm":124.0,"locked":true,"active":true,"phase":0.37,"beat":1234,"nextBeatIn":305.2,
 "kick":0.8,"snare":0.0,"hat":0.3,"bands":[/* 64 Werte 0..1 */],"level":0.6,
 "section":false,"key":"G-Dur","keyIndex":7,"midiFixed":false}
```

* Zeitangaben **relativ** (`nextBeatIn` in ms ab Sendezeitpunkt), damit die Seite sie mit ihrer eigenen Uhr verrechnen kann, ohne Uhren abzugleichen.
* Die Seite bekommt eine Audioquelle „BeatBridge“. In diesem Modus nutzt sie die Werte der exe und schaltet ihre eigene MIDI-Ausgabe ab.
* **Bildschirmverzögerung:** Die Seite hat bereits einen „Vorlauf“-Regler (Standard 30 ms). Er gleicht Monitor-Latenz (typisch 8–16 ms plus V-Sync) gegenüber der MIDI-Clock aus.

**Verwendung in der Grafik** (in der Browser-Version umgesetzt):
* Puls auf jedem vorhergesagten Schlag (aus Tempo und Phase, auch ohne Kick), echte Kick verstärkt ihn.
* Wiegen im Takt über je zwei Schläge, Grundbewegung proportional zum Tempo.
* Snare: kleiner Dreh-Ruck und Aufhellen; Hi-Hat: feines Zittern und Farbflirren.
* Szenenwechsel als Fluss-Morph über 24 Schläge, ausgelöst durch Abschnittswechsel.

---

## 8. Latenzbudget (Schätzung, in Stufe 1 zu messen)

| Abschnitt | Browser-Version | Stufe 1 (Ziel) |
| :--- | :--- | :--- |
| Audioaufnahme | Bildschirmfreigabe: unbekannt, geschätzt 20–50 ms | WASAPI-Loopback: ≈ 10–20 ms |
| Analysefenster | ≈ 11–20 ms | gleich |
| Clock-Ausgabe | Zeitstempel-Planung, 500 ms Vorausplanung als Puffer | eigener Echtzeit-Thread |
| Übertragung MIDI | USB/5-Pol ≈ 1 ms | gleich |

Weil Schläge **vorhergesagt** werden, wirkt sich die Aufnahmeverzögerung nicht als Verspätung aus, solange sie konstant ist: Sie wird einmalig über den MIDI-Versatz kalibriert.

---

## 9. Bedienelemente

* **MIDI-Versatz** −100 … +200 ms (positiv = früher); einmalige Kalibrierung.
* **Grafik-Vorlauf** −100 … +150 ms.
* **Clock fixieren / lösen** (Taste, mit kurzer Einblendung).
* **Downbeat setzen („1“):** Phase auf den nächsten Schlag setzen, Tempo behalten. *Hinweis: Eine automatische Erkennung der „1“ im Takt gibt es bisher nicht; Start/Stop richtet sich daher am Schlag, nicht am Taktanfang aus.*
* **Phase anschieben** ±2 ms (wie DJ-Pitch-Bend).
* **Halbes / doppeltes Tempo** (÷2 / ×2) für Lieder außerhalb 70–180 BPM.
* **Start/Stop senden** an/aus; Ausgang wählen.
* **Tonart → Deluge** an/aus, Kanal, Oktave, „Moll als paralleles Dur“.
* **Empfindlichkeiten:** Kick, Abschnittswechsel.
* Einstellungen werden gespeichert; Knopf „Starteinstellungen“.

Starteinstellungen der Browser-Version (vom Nutzer festgelegt): Kick-Empfindlichkeit 22, Kick-Wucht 45, Vorlauf 30 ms, Blitz-Intensität 50, Nachleuchten 65, Szenenwechsel nur bei Musikwechsel an, Empfindlichkeit Musikwechsel 50, MIDI-Clock an (UM-ONE), Start/Stop an, Versatz 0 ms.

---

## 10. Testen

* **Offline mit WAV-Dateien** (Pflicht vor jeder Änderung an der Analyse): BPM nach dem Einrasten, Schlagabweichung (Median/90 %/Maximum, getrennt mit und ohne Kick), Instrumente (erkannt/richtig, Toleranz 35 ms), Abschnitts- und Tonartwechsel. Testsignale per Generator mit bekannten Zeitpunkten, zusätzlich echte Musik.
* **Echtzeit:** Zeitstempel jedes gesendeten MIDI-Bytes protokollieren (Jitter); Clock am Deluge prüfen (erledigt 30.11.2026: gleiche Tempoanzeige bei fixierter Clock); Clock unter hoher Grafiklast prüfen.
* **Zielwerte Stufe 1:** mindestens so gut wie die Browser-Version (Abschnitt 4.3), Impulsabstand-Jitter < 0,5 ms am Sende-Thread.

---

## 11. Offene Punkte

* Erkennung der Taktposition (die „1“), z. B. über Abschnittsanfänge und Akzentmuster.
* Tonart mit echter Musik prüfen und Gewichte nachjustieren; Kadenzen (z. B. Leitton → Grundton) als weiteres Merkmal.
* ~~Verhalten des Deluge bei der Transpose-Ausgabe am Gerät prüfen.~~ Erledigt (30.11.2026): Grundton wird gesetzt, Oktave wirkt hörbar mit.
* Entscheidung über Stufe 2 nach Erfahrungen mit Stufe 1.
