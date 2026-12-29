# BeatBridge – Echtzeit-Beat-Tracking, MIDI-Clock, Tonart & Beat-Visualizer (Windows)

## Arbeitsweise in diesem Projekt

- Antworte und kommentiere auf **Deutsch**, sachlich. Code-Kommentare und Oberflächentexte ebenfalls auf Deutsch.
- Wenn Angaben fehlen: **nachfragen statt raten**. Wenn eine Anweisung technisch nicht stimmt oder keinen Sinn ergibt: widersprechen und begründen.
- Bei mathematischen/physikalischen Verfahren (DSP, Regelkreise) am Ende prüfen, ob alles korrekt ist und Sinn ergibt.
- Unsicheres (z. B. Verhalten fremder Hardware) klar als ungeprüft kennzeichnen.
- Jede Änderung an der Analyse **messen** (siehe Abschnitt „Testen“), nicht nur „sieht gut aus“.
- Der Nutzer arbeitet unter Windows 10/11 (x64), hat einen **Roland UM-ONE** (USB-MIDI, 5-Pol) und einen **Synthstrom Deluge** (Community-Firmware).

## Ziel

Eine eigenständige Windows-Anwendung, die den Systemton (WASAPI-Loopback) in Echtzeit analysiert und

1. Tempo und Schlagphase robust erkennt, auch wenn die Kick zeitweise aussetzt,
2. eine stabile **MIDI-Clock** (24 PPQN) mit Start/Stop und Schwungrad-Modus ausgibt,
3. die **Tonart** erkennt und den Grundton per MIDI an den Deluge sendet,
4. einen **Beat-Visualizer** antreibt.

Das vollständige Zielbild steht in `docs/architektur_konzept.md` (überarbeitete Fassung, Version 2; bei Abweichungen gilt das dort Beschriebene, Messwerte und Parameter stehen in beiden Dateien gleich). Diese Datei hier beschreibt den **Weg dorthin** und das bereits erarbeitete Wissen.

## Ausgangslage

`web/beat-visualizer.html` ist eine funktionierende Browser-Version (eine einzige HTML-Datei, Chrome/Edge, Version 18). Sie enthält:

- WebGL-Visualizer mit ca. 70 Szenenfamilien: 2D-Baukasten, 3D-Raymarching-Baukasten, „Evolution“ (Formel-Grammatik mit Mutation/Kreuzung, Pool in localStorage), 26 Epochen-Stile („Zeitreise“), 7 eigene 8-Bit-Spielszenen, Tanzwesen, Spezialszenen.
- Szenenwechsel als Fluss-Morph (optischer Fluss nach Horn–Schunck) über 24 Schläge, ausgelöst bei erkannten Abschnittswechseln (Strophe/Refrain).
- Takterkennung nach BTrack-Verfahren in einem AudioWorklet, MIDI-Clock über Web MIDI, Tonarterkennung, Deluge-Grundton-Ausgabe.
- Audioquelle: Bildschirm-/Tab-Freigabe mit Audio, Mikrofon, Datei oder eingebauter Demo-Beat.

Grenzen der Browser-Version, die der Grund für dieses Projekt sind:
- Systemton nur über die Bildschirmfreigabe (Dialog bei jedem Start, zusätzliche Verzögerung).
- Das Hauptprogramm des Browsers kann beim Übersetzen großer Shader stocken. Die MIDI-Clock überbrückt das nur durch 500 ms Vorausplanung.
- Keine Echtzeit-Thread-Priorität.

## Vorgehen: zwei Stufen

### Stufe 1 (gebaut): `BeatBridge.exe` – der zeitkritische Teil nativ

Native Anwendung (C++17), **ohne** die Grafik neu zu schreiben. Alles Folgende ist
umgesetzt; Aufbau der Quelldateien und Bedienung stehen in `README.md`:

- WASAPI-Loopback-Aufnahme des Standard-Wiedergabegeräts (Shared Mode).
- DSP: Anschlagsfunktion, Takterkennung, Instrumententrennung, Abschnittserkennung, Tonart – **portiert aus der HTML-Version** mit denselben Parametern (siehe unten).
- MIDI-Clock-Thread mit MMCSS „Pro Audio“, QPC-Zeitbasis, `midiOutShortMsg` (WinMM).
- Deluge-Grundton-Ausgabe.
- **Eingebauter kleiner HTTP- und WebSocket-Server auf `localhost`**: liefert `web/beat-visualizer.html` aus (so gibt es keine Probleme mit `file://`-Seiten und lokalen Verbindungen) und schickt den Analysezustand per WebSocket an die Seite.
- **Die Seite steckt in der exe** (eingebettet beim Bauen durch `cmake/embed_file.cmake`, reines CMake ohne Zusatzwerkzeug). `BeatBridge.exe` ist damit eine einzige Datei von rund 650 kB, die sich weitergeben lässt; eine `web\beat-visualizer.html` neben der exe hat Vorrang, damit sich die Seite ohne Neubau bearbeiten lässt. Einstellungen liegen neben der exe (tragbar) oder, wenn der Ordner geschützt ist, in `%APPDATA%\BeatBridge`.
- Die HTML-Seite bekommt eine neue Audioquelle „BeatBridge“: Sie nutzt dann Phase, Tempo, Instrumente, Spektrum und Tonart aus der exe statt der eigenen Analyse. Die eigene MIDI-Ausgabe der Seite wird in diesem Modus abgeschaltet (sonst doppelte Clock).
- Bedienung zunächst schlicht: Konsolenfenster oder kleines Fenster mit Statuszeile, Einstellungen in einer INI/JSON-Datei. Dear ImGui erst in Stufe 2.

### Stufe 2 (später, nur falls nötig): Grafik nativ

Port der Shader nach HLSL/DirectX 11 (oder OpenGL), Triple-Buffer zwischen DSP und Render-Thread, ImGui-Overlay – wie im Konzept beschrieben. Das ist aufwendig (ca. 70 Szenenfamilien) und bringt für die Latenz wenig. Erst angehen, wenn Stufe 1 läuft und der Nutzer es möchte.

## Meilensteine Stufe 1

Nach jedem Meilenstein: kompilieren, testen, dem Nutzer kurz berichten, auf Rückmeldung warten.

1. ✅ **Werkzeugkette prüfen**: `cl.exe`/MSVC (Visual Studio oder Build Tools mit „Desktopentwicklung mit C++“), CMake. Build mit `/MT`, x64. – *Vorhanden: Build Tools 2026 (MSVC 14.51), Windows SDK 10.0.26100; CMake und Ninja bringen die Build Tools mit. Bauen mit `build.ps1`.*
2. ✅ **Loopback-Aufnahme**: Pegelanzeige in der Konsole; Abtastrate und Kanalzahl des Geräts ausgeben; Stille korrekt behandeln. – *Bei Stille werden Nullwerte eingeschoben, damit die Zeitachse weiterläuft.*
3. ✅ **DSP-Port mit Offline-Testprogramm** (`bb_offline`, `bb_gensignal`). – *Messwerte erreichen oder übertreffen die HTML-Version, siehe `docs/stufe1_messwerte.md`.*
4. ✅ **MIDI-Clock-Thread**: Ausgabe an wählbaren MIDI-Port (Standard: Name enthält „UM-ONE“). – *Jitter des Sende-Threads: Mittel +0,05 ms, Maximum 0,14 ms im Leerlauf, unter Last bis 1,3 ms.*
5. ✅ **WebSocket + HTTP-Server + Anpassung der HTML-Seite** (Quelle „BeatBridge“).
6. ✅ **Tonart + Deluge-Ausgabe**. – *Tonart läuft samt Sicherheitsangabe; TRANSPOSE am Deluge vom Nutzer bestätigt (30.11.2026): der Grundton wird gesetzt.*
7. ✅ Feinschliff: Einstellungen in `beatbridge.ini` (auch aus der Seite heraus speicherbar), Autostart über `--autostart ein|aus|status`, Fehlertexte.
8. ✅ **Seite als Bedienoberfläche**: Startbildschirm entfällt, wenn die Seite von der exe kommt; die Regler der Seite steuern die Analyse und die Clock in der exe (Befehlskanal, siehe unten); eigener Regler „Puls-Versatz“ mit Feinschritten.

Der Stand der Umsetzung und alle Messwerte stehen in `docs/stufe1_messwerte.md`, Bauen und Bedienen in `README.md`.

Bibliotheken: KissFFT oder pffft (einbetten, nicht als DLL), für WebSocket etwas Kleines ohne Abhängigkeiten (z. B. eigene minimale Implementierung über Winsock oder eine Header-only-Bibliothek; Lizenz prüfen – keine GPL/AGPL, weil die exe weitergegeben werden soll). Essentia (AGPL) und aubio (GPL) deshalb nicht verwenden.

## Bereits erprobte Verfahren und Parameter (aus der HTML-Version)

Alle Werte wurden mit dem Demo-Beat gemessen. In der exe zunächst **genau so** übernehmen, dann messen, dann verbessern.

> **Stand der exe:** Alles unten ist 1:1 portiert. Wo die exe inzwischen davon abweicht,
> steht es als „**In der exe geändert:**“ direkt dabei – jeweils mit der Messung, die
> den Grund dafür liefert. Die vollständige Gegenüberstellung steht in
> `docs/stufe1_messwerte.md`.

### Anschlagsfunktion (für die Takterkennung)
- Mono-Mix, Fenster 1024 Samples (Hann), Schrittweite 512 Samples.
- Je Bin: `m = log(1 + 100·|X|)`; Zuwachs gegenüber dem **Maximum der drei Nachbar-Bins** des vorherigen Frames (SuperFlux-artig), nur positive Anteile.
- Nur bis 11 kHz. Gewichtung: < 250 Hz ×3, < 2,5 kHz ×1,5, darüber ×0,5 (sonst rastet die Phase auf Hi-Hats ein).
- Zeitstempel eines Werts = Ende des Frames; beim Umrechnen auf Schlagzeit 8 ms abziehen (Frame-Mitte).

### Takterkennung (nach BTrack, Adam Stark, QMUL)
- Puffer: 512 Werte Anschlagsfunktion und kumulierter Score.
- Kumulierter Score: `CS[n] = 0,1·ODF[n] + 0,9·max(w(d)·CS[n−d])`, d ∈ [τ/2, 2τ], `w(d) = exp(−½·(5·ln(d/τ))²)`.
- Vorhersage: CS ohne neue Anschläge τ Schritte in die Zukunft fortsetzen, mit Gauß um τ/2 (σ = τ/2) gewichten, Maximum = nächster Schlag. Nächste Vorhersage einen halben Schlag nach dem vorhergesagten Schlag.
- Tempo (bei jedem Schlag): adaptive Schwelle (gleitender Mittelwert ±7), Autokorrelation (normiert durch N−l), Kammfilter über 4 Vielfache (`Σ acf[round(a·τ+b)]/(2a−1)`, b = 1−a … a−1), Vorgewicht log-Gauß um 120 BPM mit σ = 0,6 Oktaven, Bereich 70–180 BPM in 1-BPM-Schritten, **Viterbi-Glättung** mit Übergang `exp(−½((i−j)/2,5)²) + 0,0005`, parabolische Feininterpolation.
- Aktivität: gleitender Mittelwert der Anschlagsfunktion (α = 0,008) gegen langsam abklingendes Maximum (×0,9997 pro Schritt); aktiv, wenn > 12 % davon. Ohne Aktivität wird das Tempo nicht neu geschätzt.
- **Einschwingen:** erst nach 350 aktiven Schritten (≈ 4 s) Tempo schätzen; einrasten erst, wenn die letzten 4 Schätzungen innerhalb von 2 % liegen und mindestens 6 aktive Vorhersagen vorliegen. (Ohne diese Regel rastete die Erkennung anfangs auf 165 statt 124 BPM ein.)

**In der exe geändert – Kammfilter zählt die halbe Periode mit (1.12.2026):**
`0,3 × max(acf[τ/2], acf[τ/2+1])` zusätzlich zu den Vielfachen. Übernommen aus
Audio2Midi: Das echte Tempo hat auf der halben Schlagdauer eine Spitze (Achtelraster),
ein 4/3-Alias nicht. Löste den Hemiolen-Fehler der Egmont-Ouvertüre (80 BPM wurde als
106,6 erkannt), ohne ein anderes Lied zu verändern. Die Vorgewicht-Kurve ist zugleich von
σ = 0,6 auf **0,75** verbreitert. Messwerte: Abschnitt 16.

**In der exe geändert – bevorzugtes Tempo 110 statt 120 BPM (an echter Musik gemessen):**
Der Kammfilter bevorzugt systematisch das doppelte Tempo, weil dessen zweites Vielfaches
genau auf den Schlag-Peak des halben fällt; das Vorgewicht hält dagegen. Mit dem Zentrum
bei 120 BPM zog es aber zu stark nach oben: Ein Lied mit 88 BPM lief nur in 56 % der Zeit
auf dem richtigen Tempo, eines mit 89 BPM nur in 37 %. Mit 110 BPM sind es 100 % bzw.
68 %, ohne dass ein anderer Fall schlechter wird. Tiefer geht es nicht: Bei 105 BPM
verlor das 124-BPM-Testsignal sein Tempo (es rastete auf 99 BPM ein).
Messwerte und Verfahren: `docs/stufe1_messwerte.md`, Abschnitt 8.

Ebenfalls probiert und **wieder abgeschaltet**: eine Oktav-Korrektur, die das halbe Tempo
bevorzugt, wenn es fast so gut bewertet wird (`BeatTracker::setOctaveFix`, Standard 0).
Sie holte den 72-BPM-Fall von „stabil doppelt“ auf „im Mittel richtig“, aber um den Preis
ständigen Springens zwischen 72 und 145 BPM (Stabilität 73 % → 48 %). Für die MIDI-Clock
ist ein fest doppeltes Tempo besser als ein springendes: Halbieren kann man am Gerät.

### Taktgeber / PLL (für Grafik und MIDI-Clock)
- Tempo: Änderungen < 4 % mit Faktor 0,15 übernehmen; größere erst, wenn 12 Schläge in Folge dasselbe neue Tempo (± 3 %) gemeldet wird.
- Feinabgleich des Tempos: Ausgleichsgerade durch die letzten 16 Schlagzeitpunkte, Übernahme mit 0,3, nur wenn < 3 % Abweichung.
- Phase: Fehler < 12 % der Periode mit Faktor 0,35 ausregeln; größere Abweichungen erst nach 8 Schlägen in Folge (dann mit 0,5).
- Schwungrad: ohne Aktivität im letzten Tempo weiterlaufen; erst nach 60 inaktiven Vorhersagen (≈ 30 s) entrasten.
- Ergebnis HTML-Version (Demo mit Kick-Pausen): BPM-Anzeige 122,9–124,0 (Soll 124); Abweichung der Schläge Median 9–18 ms, Maximum 119 ms. Vorher (nur Kick): 116–132 BPM, Median 75–98 ms, Maximum 241 ms.

**In der exe geändert – Phase (gemessen, deutlich besser):**
Die Regel oben lässt den Taktgeber einem *metrischen Versatz* folgen. In Takten ohne Kick
beherrschen die Hi-Hats die Anschlagsfunktion, die Vorhersage springt um eine Sechzehntel
(P/4 = 121 ms bei 124 BPM), nach 8 Schlägen wird die **Hälfte** übernommen – und weil der
Rest dann unter 12 % liegt, zieht der sanfte Zweig den Taktgeber vollends auf das falsche
Raster. Das BPM bleibt dabei richtig, die Phase nicht.

- Liegt eine große Abweichung auf einer Unterteilung des Schlags (Sechzehntel ≈ P/4 oder
  Achtel ≈ P/2, je ±6 % Toleranz), sind **16 statt 8** Schläge in Folge nötig
  (`kPhaseHoldMetrical` in `src/dsp/beat_tracker.h`).
- Wird eine große Abweichung übernommen, dann **ganz statt zur Hälfte**.
- Preis: Ein echter Phasensprung um eine halbe Schlagdauer wird nach 7,7 s statt 3,9 s
  übernommen (bei 124 BPM).
- Ergebnis exe (gleiches Testsignal): Median 4,7 → **3,6 ms**, 90 % 96,8 → **5,6 ms**,
  Maximum 102,9 → **7,8 ms**. Instrumente, Abschnitte und Tonart unverändert.

**In der exe ergänzt – Zeitbezug zur Grafik** (drei Punkte, siehe `docs/stufe1_messwerte.md`, Abschnitt 7):
der Abstand zum nächsten Schlag wird beim **Senden** berechnet statt beim Analyseschritt;
die Seite gleicht die Uhren über das **Minimum der Laufzeit** der letzten 0,7 s ab statt
über den letzten Wert; der Puls wird aus dem genauen **Rasterzeitpunkt** berechnet statt
aus dem Bildzeitpunkt.

### MIDI-Clock
- 24 × `0xF8` pro Viertel; `0xFA` Start genau auf einem vorhergesagten Schlag (abschaltbar), `0xFC` beim Ausschalten.
- Phasenregelung bei jedem 24. Impuls gegen den vorhergesagten Schlag, Korrektur über die nächsten 24 Impulse verteilt (Faktor 0,5, begrenzt auf ±¼ Periode).
- **Fixieren (Leertaste):** Tempo fest; nur Drift ausgleichen, höchstens 3 ms pro Viertel, Abweichungen > ⅛ Schlag ignorieren; zusätzlich langsamer Tempo-Feinabgleich um höchstens ±1 % vom fixierten Wert. Ein zweiter Druck löst die Fixierung. Kurze Einblendung bei jedem Umschalten.
- Versatz-Regler −100 … +200 ms (positiv = früher).
- Ziel in der exe: Jitter < 0,1 ms durch eigenen Thread (QPC, `timeBeginPeriod(1)`, Schlafen + kurzes Warten bis zum Zeitpunkt).
- **Erreicht:** Abweichung vom geplanten Sendezeitpunkt im Mittel +0,05 ms, größte 0,14 ms
  (bei laufender Visualizer-Szene); unter zusätzlicher Last bis 1,3 ms. Keine
  Vorausplanung mehr wie im Browser, sondern Senden im richtigen Augenblick.
  Zu messen ist der **Abstand zum Plan**, nicht der Abstand zweier Impulse: Letzterer
  enthält auch die gewollte Phasenregelung und sieht dann unnötig schlecht aus.

### Instrumente getrennt (für die Grafik)
- Aus demselben 1024er-Spektrum, aber **lineare** Energie (nicht log, sonst zählt Rauschen): positiver Zuwachs je Band.
- Kick < 150 Hz; Snare/Clap 1,5–5 kHz; Hi-Hat ≥ 6 kHz.
- Adaptive Schwelle: Mittelwert + 2σ über die letzten 90 Werte und mindestens Anteil `rel` am langsam abklingenden Maximum (Kick 0,4; Snare 0,35; Hi-Hat 0,15). Sperrzeit Kick 110 ms, Snare 90 ms, Hi-Hat 55 ms.
- Snare nur, wenn ihr Band > 1,3 × Hi-Hat-Band (sonst ist es eine Hi-Hat).
- Hüllkurven-Abklingzeiten: Kick 150 ms, Snare 170 ms, Hi-Hat 70 ms.
- Ergebnis (Demo): Kick 100 % erkannt / 100 % richtig, Hi-Hat 98 % / 96 %, Snare/Clap 100 % / 62 %.
- **In der exe gemessen** (gleiches Testsignal): Kick 100 % / 100 %, Hi-Hat 99 % / 93 %,
  Snare/Clap 100 % / **94 %** (ursprünglich 57 %).

**In der exe ergänzt – Körperkriterium gegen die Leckage der Kick (3.12.2026):**
Die Snare war mit 57 % der schwächste Wert. Die bis dahin hier notierte Erklärung – das
Band 1,5–5 kHz spreche auf die Hi-Hats an – **war falsch und ungeprüft.** Gemessen lag
keine einzige der 24 Fehlmeldungen auf einer Hi-Hat, 23 dagegen auf einer **Kick**.
Deren Sinus hat bei 1,5–5 kHz keinen Klanginhalt; was dort ankommt, sind die Nebenmaxima
des **Hann-Fensters** der 1024er-FFT, summiert über rund 80 Bins. Erkennbar daran, dass
das Verhältnis Snare/Hi-Hat bei allen Fehlmeldungen konstant 5,8 ist – das ist keine
Klangfarbe, sondern eine Fensterfunktion.

Weil die Leckage proportional zur Tieftonenergie ist, trennt der Zuwachs im **Körperband
150–400 Hz** beide Fälle (`Instruments::setSnareBodyMax`, `[analyse] snarekoerper=300`):
Snare nur, wenn der Körperzuwachs unter dem Dreifachen des Snare-Zuwachses liegt. Diese
Bins lagen bisher im ungenutzten vierten Band des ODF-Kerns.

Die **1,3-fach-Regel** gegen die Hi-Hat ist dagegen gegen diesen Fehler machtlos und
wurde nicht verändert: Das Verhältnis ist bei den Fehlern mit 6,42 höher als bei den
richtigen Snares mit 2,11, ein höherer Faktor trifft also zuerst die richtigen (bei 2,0
fällt die Erkennung auf 66 %, bei 3,0 auf 0 %).

**Der Standard 3,0 wurde an drei Testsignalen bestimmt**, nicht an einem: Die „Clap" des
bisherigen Signals ist blosses Bandpass-Rauschen, also eine **körperlose** Snare – daran
wäre 1,5 optimal gewesen. Mit `bb_gensignal --echt [körper] [klick]` bekommt die Snare
eine Fellresonanz (185/245 Hz) und die Kick einen Beater-Klick; der Klick-Anteil ist so
geeicht, dass die Hi-Hat-Genauigkeit bei den bekannten 93 % bleibt (ab 0,18 verdirbt das
Prüfmaterial sie selbst). Das gemeinsame Plateau aller drei Signale liegt bei 2,5–3,5.

**An echter Musik ist das Kriterium wirkungslos – gemessen, nicht vermutet:** identische
Meldungszahlen mit und ohne (164/164, 165/165, 228/228, 312/312). Dort liegt Körper/Snare
bei 0,3–0,9, weit unter der Schwelle, weil das Band 1,5–5 kHz dauernd Inhalt hat (Becken,
Gitarren, Zischlaute). Das Fehlerbild ist dort ein anderes: Die Erkennung spricht auf den
**Gesamtanschlag** an, nicht auf eine Snare. Ohne Soll-Zeitpunkte für echte Lieder ist das
nicht messbar und damit nicht zu verbessern – deshalb wurde dort nichts geändert.
Abschnitt 18 der Messwerte nennt auch die taktgekoppelte Sperrzeit, die daran scheitert.

### Abschnittserkennung (Strophe/Refrain, Break, Drop)
- 10 × pro Sekunde: Lautstärke, 6 Bänder (20–120–400–1500–4000–10000–16000 Hz), Anschlagsdichte der letzten 2 s; über 1 s geglättet.
- Vergleich aktueller Wert gegen Mittel/Standardabweichung der 8 s davor (Untergrenze der Standardabweichung 0,025); Abstand = Wurzel des mittleren quadrierten z-Werts. Schwelle `2,6 − 1,6·Empfindlichkeit` (Empfindlichkeit 0…1, Standard 0,5) und mindestens 0,035 absoluter Unterschied; Mindestabstand 6 s.
- Ergebnis (Demo): alle Abschnittswechsel erkannt, 0,6–1 s nach dem echten Wechsel, keine Fehlauslöser.
- **In der exe bestätigt, mit einer Eigenschaft zum Kennen:** Nach jeder Erkennung wird die
  Vergleichsbasis auf 1,5 s gekürzt und braucht 8 s, bis sie wieder voll ist – in diesem
  **Blindfenster** kann nichts erkannt werden. Im Testsignal liegen die Strukturwechsel
  nur 3,9 s auseinander, deshalb fällt jeder zweite hinein (5 erkannt, 4 im Blindfenster,
  0 verpasst, 0 Fehlauslöser). Breaks (Kick-Pausen) sind dabei berechtigte Auslöser, nicht
  Fehlalarme. Wenn die Erkennung für echte Musik zu träge wirkt, ist die Erholzeit der
  erste Stellhebel.

### Tonart
- FFT 8192 (Hann), Schrittweite 4096. Spektralspitzen ab 40 Hz suchen; Frequenz jeder Spitze **parabolisch interpolieren** (im Bass liegen Halbtöne enger als die Bins); auf 12 Halbtöne abbilden (A = 440 Hz). Gewicht `sqrt(|X|)`.
- **Obertonunterdrückung:** Spitze als 2.–6. Oberton einer tieferen, mindestens halb so starken Spitze erklärbar → Gewicht ×0,15.
- **Transienten-Unterdrückung:** Spitzen, die im vorigen Schritt (≈ 90 ms) nicht mindestens halb so stark da waren → Gewicht ×0,15.
- Zwei Verteilungen: Töne 55–2000 Hz und **Bass 55–260 Hz**. Unter 55 Hz liegen vor allem Kick-Ausläufer (im Test erzeugte ein 50-Hz-Kick-Ausklang ein falsches G); tiefere Basstöne zählen über ihren 1. Oberton.
- Mittelung ≈ 15 s (α = max(0,006; 1/(n+1))). Nach > 2 s Stille zurücksetzen (neues Lied).

**In der exe geändert – zweistufige Mittelung (aus dem Vorgängerprojekt Audio2Midi):**
Das Vorgängerprojekt Audio2Midi (nicht in diesem Repository), Datei
`realtime_bpm_key_midiclock.py` (Konstante `KEY_EMA_SEC`, Zeilen um 1481) löst genau die
Frage „wird die Tonart über das Lied hinweg sicherer?“ so:

```
Entscheidungsprofil = 50 % schnelle EMA (15 s) + 50 % Gesamtmittel seit Liedbeginn
```

Die EMA reagiert zügig auf gefestigte neue Evidenz, das Gesamtmittel verhindert, dass
einzelne Akkordwechsel die Tonart kippen – und macht die Erkennung mit der Laufzeit
immer stabiler. Beide Stufen werden beim Stille-Reset (> 2 s) zurückgesetzt, sonst zöge
das alte Lied die neue Tonart mit. Dasselbe gilt für das Bass-Profil.

Messung am Testsignal (e-Moll, mit G-Dur identischer Tonvorrat): vorher drei Wechsel
(e-Moll → G-Dur bei 49 s → e-Moll bei 59 s), **jetzt ein einziger Wechsel nach 13,7 s,
danach stabil.** Takt, Instrumente und Abschnitte unverändert.

Weitere bestätigte Übereinstimmungen mit Audio2Midi: Zeitkonstante 15 s für die schnelle
Mittelung, Bass-Grundton als eigenes Kriterium (`BASS_TONIC_WEIGHT`), Hysterese vor dem
Umschalten, Stille-Reset nach 2 s. Nicht übernommen (wäre der nächste Schritt): die
HPSS-Zerlegung, die dort die Drums aus dem Chroma heraushält, und die CQT mit
Obertongewichtung statt FFT-Spitzen.

**In der exe ergänzt – Stimmung des Stücks** (`ChromaCore::setTuningThreshold`, Anregung
aus dem vom Nutzer genannten Projekt `ifeelvoid/keyfinder`, dort aber eigenständig
umgesetzt). Zugeordnet wurde bisher fest gegen a' = 440 Hz. Liegt eine Aufnahme daneben –
ältere Einspielungen, Plattenrips, alles was im Tempo verschoben wurde –, fallen die
Spitzen zwischen zwei Halbtöne. Verfahren: Die Abweichung jeder kräftigen Spitze vom
nächsten Halbton wird als Winkel aufgefasst (ein Umlauf = ein Halbton) und mit ihrer
Stärke gewichtet aufsummiert; die Länge der Vektorsumme sagt, wie einig sich die Spitzen
sind. Nur über 0,5 wird korrigiert, perkussives Material bleibt also wirkungslos.

**Dabei gelernt:** In der ersten Fassung gingen *alle* lokalen Maxima ein. Deren
Abweichungen sind gleichverteilt und löschen die Vektorsumme aus – die Einigkeit lag bei
0,07 bis 0,39 und die Korrektur griff nie. Mit einer Schwelle von 5 % des Frame-Maximums
liegt sie bei 0,5 bis 0,6. **Gemessen an den Testliedern: alle liegen bei −2 bis +1 Cent,
also exakt auf 440 Hz.** Die Korrektur ändert an ihnen nichts und ist reine Absicherung
für fremdes Material; die Fehlerkennungen haben eine andere Ursache (siehe unten).

Lizenzlage zu `ifeelvoid/keyfinder` (berichtigt 29.12.2026): Der Code steht unter MIT.
**Die Tonart-Profile dagegen sind laut `packaging/CREDITS.txt` aus CC-BY-SA-Daten
abgeleitet.** Hier stand lange, sie seien nicht übernommen – das galt nur anfangs. Profil 1
ist seit Abschnitt 13 der Messwerte Standard und damit auch veröffentlicht; gekennzeichnet
ist es in `THIRD-PARTY-NOTICES.md`. Das Projekt nutzt ebenfalls FFT mit Peak-Interpolation
statt CQT, dämpft Transienten ähnlich und entscheidet über Segmente mit Softmax-Abstimmung
statt über eine EMA.
- Alle 500 ms für alle 24 Tonarten: **Bewertung = Pearson-Korrelation mit Temperley-Profil + 1,5 × Anteil des Grundtons im Bass**.
  Dur `5, 2, 3.5, 2, 4.5, 4, 2, 4.5, 2, 3.5, 1.5, 4`, Moll `5, 2, 3.5, 4.5, 2, 4, 2, 4.5, 3.5, 2, 1.5, 4`.
  Gewicht 1,5 per Gittersuche bestimmt; die Quinte im Bass mitzuzählen verschlechterte das Ergebnis.
- Wechsel erst nach 8 Bestätigungen in Folge (≈ 4 s), wenn die neue Bewertung um > 0,08 besser ist; Korrelation mindestens 0,4.
- Anzeige mit deutschen Namen (Dur groß, Moll klein): C, Des, D, Es, E, F, Fis, G, As, A, B, H / c, cis, d, dis, e, f, fis, g, gis, a, b, h.
- Anlass der Bass-Bewertung: Ein Lied in d-Moll wurde als F-Dur erkannt (gleicher Tonvorrat).
- Testlieder (Generator in der Browser-Entwicklung, Akkorde + Bass + Melodie + Kick, 120 BPM):
  natürliches d-Moll (Dm Dm B C | Dm Gm Dm C), harmonisches d-Moll (Dm Gm A Dm), F-Dur (F F B C | F Dm B C).
  Ohne Bass-Bewertung: natürliches d-Moll → B-Dur/g-Moll (falsch). Mit: alle drei richtig nach 10–15 s, stabil, Abstand zur Zweitbesten 0,18–0,20.
  Achtung: nur drei synthetische Lieder – mit echter Musik nachprüfen, Gewicht ggf. anpassen.

**In der exe ergänzt – Sicherheit der Tonart** (0…1, angezeigt in Prozent), berechnet für
die **angezeigte** Tonart, nicht für die gerade beste:

```
Sicherheit = max( Übereinstimmung × Eindeutigkeit , Führungsdauer / 120 s ) × Reife
```

| Teilkriterium | Formel | gemeint ist |
| :-- | :-- | :-- |
| Übereinstimmung | (Korrelation − 0,4) / 0,3 | passt die Tonhäufigkeit zum Profil? |
| Eindeutigkeit | Abstand zur zweitbesten / 0,15 | oder ist eine andere Tonart genauso gut? |
| Führungsdauer | Sekunden ununterbrochen vorn / 120 | oder ist sie es schon lange? |
| Reife | Zahl der Schritte / 160 (≈ 15 s) | ist schon genug gemittelt? |

Alle auf 0..1 begrenzt. Die Skala ist so gewählt, dass die klaren Testlieder oben
(Abstand 0,18–0,20) 100 % erreichen.

**Der Führungs-Zweig kam später dazu, nach einer Messung an zehn Liedern** (Abschnitt 11
in `docs/stufe1_messwerte.md`). Anlass: Der Nutzer berichtete, die Tonart stehe richtig in
der Konsole, „aber die Sicherheit ist viel zu gering" – es wurde nichts gesendet. Gemessen
hatte er recht, und zwar schlimmer als gedacht: Von vier Liedern seiner Playlist wurden
drei richtig erkannt und blieben **dauerhaft** stumm (0 % der Zeit über der Schranke),
während das einzige falsch erkannte Lied sendete.

Der Fehler steckte in der Bedeutung der Korrelation: Sie misst, **wie prototypisch ein
Lied gebaut ist**, nicht **wie sicher seine Tonart erkannt wurde**. „Assez" ist
E-mixolydisch und kommt nie über 0,58, obwohl der Grundton E feststeht. Eine Eigenschaft
des Liedes wurde als Erkennungsgüte verkauft. Die Führungsdauer (`KeyDetector::rootHold`)
misst dagegen das Richtige: wie lange derselbe Grundton ununterbrochen vorn liegt. Ein
Aussetzer kostet die doppelte Zeit, löscht die Dauer aber nicht.

Mit 120 s steigt der Anteil der Zeit, in der gesendet werden darf, von 42 % auf 60 % –
**ohne** mehr Fehlalarme (4,4 % in beiden Fällen). Kürzer wäre verlockend (60 s ergäbe
71 %), kostet aber 15 % Fehlalarm.

Ebenfalls gemessen und **verworfen**: die Teilkriterien anders zu verknüpfen (Mittel,
Minimum – alle innerhalb von sechs Prozentpunkten), die Korrelationsskala zu lockern
(92 % Treffer, aber 31 % Fehlalarm), den Führungs-Zweig ohne Korrelationsfaktor zu nehmen
(25 % Fehlalarm, weil die träge Führung bei einem echten Wechsel nachhinkt), und ein
Korrelationstor vor dem Führungs-Zweig (derselbe Fehlalarm, weniger Treffer). Beginnt ein neues Lied, setzt die Mittelung nach > 2 s Stille zurück und die
Sicherheit fällt sofort auf 0 – genau dafür ist der dritte Faktor da. Wird die angezeigte
Tonart gerade von einer anderen überholt, ist der Abstand negativ und die Anzeige steht
ehrlich auf 0 %, bevor nach 8 Bestätigungen umgeschaltet wird.
Gemessen: Testsignal (e-Moll/G-Dur, gleicher Tonvorrat) 0–18 % – zu Recht, die Erkennung
kippt dort zwischendurch, und auch die Führungsdauer bleibt kurz. Echte Musik mit klarer
Tonart: 100 %. Über alle zehn Testlieder liegt die Sicherheit in 59 % der Zeit über der
Sendeschranke von 80 %, bei 4,4 % Fehlalarm; die vollständige Tabelle samt anderer
Schranken steht in `docs/stufe1_messwerte.md`, Abschnitt 11.

**In der exe ergänzt – Sicherheit des Grundtons** (`KeyDetector::rootConfidence`). Dieselbe
Formel, aber der Abstand zählt nur gegen Tonarten, die einen **anderen** Grundton ergeben
würden. Anlass: Paralleltonarten haben denselben Tonvorrat, ihre Bewertungen liegen dicht
beieinander, und die Tonart-Sicherheit bleibt klein – zu Recht, denn am Tonvorrat ist
nicht zu entscheiden, welche von beiden es ist. Für die Deluge-Ausgabe ist das aber
einerlei: Mit „Moll als paralleles Dur“ senden g-Moll und B-Dur beide ein B. Die
Sendeschranke (`mindestsicherheit`) prüft deshalb diesen Wert, nicht die Tonart-Sicherheit.
Vorher wurde oft gar nichts gesendet, obwohl die Note feststand.

**In der exe ergänzt – Terz-Kriterium** (`KeyDetector::setThirdWeight`, Standard 0,3).
Zur Bewertung kommt `0,3 × (große Terz − kleine Terz) / (große + kleine)`, mit dem
Vorzeichen der Tonart. Begründung: Die Korrelation mittelt über alle zwölf Töne und
behandelt die Terz wie jeden anderen Ton. Musikalisch ist sie aber der **einzige**, der
Dur von Moll trennt, während die Septime frei variiert wird (mixolydisch, dorisch).

**In der exe ergänzt – zweiter Wechselweg: hartnäckig statt deutlich**
(`kLangSchritte = 120` in `key_detector.cpp`). Die bisherige Regel verlangt einen klaren
Vorsprung (0,08 … 0,20). Liegt eine andere Tonart dagegen **eine Minute lang
ununterbrochen** vorn, und sei es nur um 0,005, wird ebenfalls gewechselt; ein Aussetzer
kostet dabei doppelt, damit ständiges Hin und Her nicht durchrutscht. Genau das
unterscheidet den Fall „Assez" (knapp, aber dauerhaft richtig) von „Creep" (im Outro
wechselte die Führung mehrfach).

**In der exe ergänzt – Trägheit mit der Laufzeit.** Der Wechsel der angezeigten Tonart
verlangte fest 8 Bestätigungen und 0,08 Vorsprung. Beides wächst jetzt mit der Zahl der
gemittelten Schritte bis auf 24 Bestätigungen (12 s) und 0,20 Vorsprung (`reife` in
`key_detector.cpp`). Gemessen an „Creep“ (G-Dur): Das Outro betont C so stark, dass die
Erkennung ab 205 s zweimal auf C-Dur umsprang und das Lied als C-Dur endete – mit der
Trägheit bleibt es durchgehend G-Dur. Nach einer Pause von mehr als 2 s beginnt die Reife
wieder bei null, ein neues Lied rastet also unverändert schnell ein. Der Preis: Geht ein
Lied ohne Pause in ein anderes über (DJ-Mix), dauert der Wechsel bis zu 12 s.
Die Seite zeigt den Wert hinter dem Tonartnamen und macht die Zeile blasser, je unsicherer
die Erkennung ist; unter 25 % steht „(noch unsicher)“ dabei.

### Deluge-Ausgabe (am Gerät bestätigt)
- Nach der Dokumentation der Community-Firmware gibt es einen globalen MIDI-Befehl TRANSPOSE (SETTINGS > MIDI > CMD > TRANSPOSE, lernt einen ganzen Kanal). Unter SETTINGS > MIDI > TRANSPOSE wählbar: chromatisch oder skalentreu. Chromatisch: eingehende Noten setzen den Grundton. Den Skalentyp per MIDI zu setzen, ist nicht dokumentiert.
- Daher: Note-On/Off (60 ms) mit dem Grundton auf dem Transpose-Kanal (Standard 16), Oktave wählbar (Standard C4 = 60). Option „Moll als paralleles Dur senden“ (Standard an): für a-Moll wird C gesendet, damit ein auf Dur stehender Song denselben Tonvorrat bekommt.

**Nachgelesen (delugecommunity.com/features/community_features/, Eintrag zu Issue #837, Marke c1.1) – drei Punkte, die in der ersten Fassung fehlten:**
1. Der Befehl ist *learnable* und muss **eingelernt** werden: `SETTINGS > MIDI > CMD > TRANSPOSE` wählen, `LEARN` halten, Note senden. „It learns the entire channel, not just a single note.“ Ohne diesen Schritt passiert nichts.
2. Im skalentreuen Modus gilt: „Out of scale notes are ignored.“ Ein Grundtonwechsel auf eine tonleiterfremde Note kommt dort also **gar nicht an**. Für diesen Zweck muss **CHROMATIC** eingestellt sein.
3. „The first transpostion will move the root note by at most a fifth, to the closest matching note“, und die Oktave bestimmt die erste Note nach jedem Songladen. Der Deluge setzt die Tonhöhenklasse, sucht sich die Lage aber selbst.

**In der exe daraus gefolgt:**
- Findet sich kein MIDI-Ausgang mit „deluge“ im Namen (der Normalfall, wenn der Deluge am UM-ONE hängt), wird der Clock-Ausgang benutzt – vorher schaltete sich die Ausgabe hier still ab.
- Taste `t` sendet eine **Lernnote** auf dem eingestellten Kanal, Taste `d` den erkannten Grundton erneut. Jede gesendete Note wird mit Note, Kanal und Port protokolliert.
- `--record <datei.wav>` schneidet den Systemton mit. Ohne das lässt sich ein Lied, das
  falsch erkannt wird, nicht untersuchen – Streaming-Material gibt es nicht als Datei.
  Der Mitschnitt wird **laufend in die Datei geschrieben** (`bb::WavWriter`), nicht im
  Speicher gesammelt: Eine Messreihe über eine ganze Playlist dauert eine halbe Stunde,
  als RAM-Puffer wären das mehrere hundert MB. Die vorige Grenze von 15 Minuten ist damit
  weg. Die Längenfelder im WAV-Kopf werden alle 10 s nachgetragen, damit die Datei schon
  während der Aufnahme lesbar ist und ein hart beendetes Programm (Fenster mit X) keine
  unbrauchbare Datei hinterlässt; Taste `w` oder Befehl `rec` trägt sie sofort nach.
  Zusätzlich nimmt `readWav` den Rest der Datei, wenn hinter `data` kein Chunk-Kopf mehr
  steht – sonst fehlte nach einem Abbruch das zuletzt aufgenommene Stück, und das kann
  mitten im untersuchten Lied liegen. Die Datei ist mit Lesefreigabe geöffnet, ein
  anderes Programm darf also während der Aufnahme hineinsehen.
- Taste `o` schaltet die **Oktave** im Betrieb um (36 / 48 / 60 / 72) und sendet den Grundton gleich erneut. Nur so ist am Gerät prüfbar, ob der Deluge die absolute Note auswertet: Die Tonhöhenklasse bleibt dieselbe, nur die Lage wechselt. Ohne das müsste man die INI ändern und neu starten – dann schwingt die Tonarterkennung neu ein und man vergleicht zwei verschiedene Zustände.
- Beim Start wird der nötige Weg am Gerät in die Konsole geschrieben.

- **Wann gesendet wird** (`sendRoot` in `main.cpp`): sobald die Sicherheit des Grundtons
  die `[deluge] mindestsicherheit` erreicht (Standard 80 %) **oder** derselbe Grundton
  20 s ununterbrochen vorn liegt (`kSendHoldSec`). Verglichen wird dabei die **gesendete
  Note**, nicht die Tonart: Ein Wechsel zwischen Paralleltonarten (e-Moll ↔ G-Dur) ergibt
  dieselbe Note und darf sie nicht erneut auslösen, denn ein Grundtonwechsel schneidet am
  Deluge laufende Noten ab. Wird zurückgehalten, holt die exe es nach; „Jetzt senden“ und
  die Taste `d` umgehen beides.

  Der zweite Weg (20 s Führung) geht auf eine Vorgabe des Nutzers zurück (1.12.2026):
  „Es wäre gut, wenn der Ton möglichst schnell gesendet wird und sich zur Not nochmal
  ändert.“ An zehn Liedern gemessen senden damit alle zehn statt acht, die erste Note
  kommt im Mittel nach 35 statt 70 s; der Preis sind zwei Korrekturen. **Nicht** gemacht
  wurde, was zuerst naheliegt – die Führungsdauer einfach in die Sicherheitsformel zu
  ziehen: Dann stünde die Anzeige auch bei stabil falscher Erkennung auf 100 % und die
  Mindestsicherheit wäre als Stellhebel stumpf. Senden und Anzeigen bleiben getrennt
  (Abschnitt 11 der Messwerte).

**Am Gerät bestätigt (Nutzer, 30.11.2026):** TRANSPOSE wirkt nach dem Einlernen, der
Grundton wird gesetzt. Der aus der Dokumentation abgeleitete Weg (einlernen auf dem
ganzen Kanal, Modus CHROMATIC, Note-On/Off auf dem Transpose-Kanal) ist damit in der
Praxis richtig – die Punkte darüber sind keine Annahmen mehr.

**Am Gerät geprüft (30.11.2026): die Oktave wirkt hörbar.** Im Vergleich von 48 (C3) und
72 (C5) war der Unterschied deutlich. Punkt 3 oben („setzt die Tonhöhenklasse, sucht sich
die Lage aber selbst“) beschreibt das Verhalten also nur unvollständig: `[deluge] oktave`
ist ein echter Stellhebel, kein toter Parameter. **Daraus gefolgt:** Die Oktave ist in der
Seite bedienbar (vorher ausgeblendet, weil sie als wirkungslos galt), der Befehl
`oktave <wert>` setzt sie im Betrieb, und die exe sendet den Grundton dabei gleich erneut.

An einem Lied in g-Moll war die Lage beim **ersten** Senden die passende (Standard-Oktave
60, Grundton B als paralleles Dur = Note 70). Ob ein Oktavwechsel innerhalb desselben Songs
schwächer ankommt als die erste Note – die Dokumentation legt das nahe –, ist ungeprüft.

Ebenfalls bestätigt: Der am Deluge eingestellte Tonvorrat passt zur erkannten Tonart –
vorausgesetzt, die Erkennung stimmt. Damit ist die Tonarterkennung selbst der verbleibende
Hebel (HPSS und CQT aus Audio2Midi wären die nächsten Schritte).

**Weiter offen:** die Firmware-Version des Geräts.

## Datenformat zur HTML-Seite (umgesetzt)

WebSocket auf `ws://127.0.0.1:<port>/ws`, JSON, ca. 70 Nachrichten/s. Gebaut in
`buildJson()` in `src/app/main.cpp`, ausgewertet in `bbApply()` in der Seite:

```json
{"bpm":124.0,"period":483.87,"locked":true,"active":true,"nextBeatIn":305.2,"beat":1234,
 "conf":4.7,"level":0.6,"bass":0.8,"mid":0.4,"high":0.3,
 "kAge":120.0,"kAmp":0.9,"sAge":9999,"sAmp":0.0,"hAge":60.0,"hAmp":0.5,
 "secAge":4200,"novelty":1.2,"key":16,"keyCorr":0.59,"keyConf":0.14,"keyMargin":0.073,
 "binHz":23.4375,"midiFixed":false,"midiBpm":124.0,"clock":true,"spec":"<Base64, 1024 Bytes>"}
```

Zwei Entscheidungen, die sich beim Messen als wichtig erwiesen haben:

- **Alle Zeiten relativ** (`nextBeatIn` und die `*Age`-Werte in ms, bezogen auf den
  **Sendezeitpunkt**, nicht auf den Analyseschritt). Die Uhren müssen so nicht abgeglichen
  werden. Wurde der Bezug auf den Analyseschritt gelegt, war er beim Senden 0 bis gut 20 ms
  alt – schwankend – und die Grafik lief sichtbar unruhig.
- **Statt fertiger Bänder das rohe Byte-Spektrum** (`spec`, 1024 Bytes des 2048er-Analysers,
  Base64) plus `binHz`. Damit bleiben Pegel, Spektrumsanzeige und das Klangprofil der
  Evolution in der Seite unverändert; die exe liefert nur das, was sie besser weiß.

Die Bildschirmverzögerung gleicht der Regler **„Puls-Versatz“** der Seite aus (früher
„Vorlauf“, jetzt −200…+300 ms mit zwei Knöpfen für 5-ms-Schritte, **Standard 0 ms** –
die 30 ms der Browser-Version galten für die Bildschirmfreigabe und passen hier nicht
mehr), die Latenz des MIDI-Empfängers der „Clock-Versatz“-Regler bzw. `[midi] versatz`
in der ini. Beide sind getrennt: Der Puls-Versatz wirkt nur optisch und nie auf die Clock.

### Befehlskanal: Seite → exe

Dieselbe WebSocket-Verbindung, Textnachrichten, ein Befehl je Nachricht. Die exe legt
sie in eine Warteschlange und arbeitet sie in der Hauptschleife ab – kein fremder Thread
fasst in die Einstellungen.

| Befehl | Wirkung |
| :-- | :-- |
| `fix` | MIDI-Clock fixieren / lösen |
| `clock 0\|1` | MIDI-Clock aus / an |
| `deluge 0\|1` | Grundton-Ausgabe aus / an |
| `kick <0..100>` | Kick-Empfindlichkeit der Analyse |
| `sec <0..100>` | Empfindlichkeit der Abschnittserkennung |
| `midioff <-100..200>` | Versatz der MIDI-Clock in ms |
| `lead <-300..300>` | Puls-Versatz merken (wirkt in der Grafik) |
| `oktave <0..120>` | Lage der Grundton-Note (36/48/60/72 in der Seite); sendet gleich erneut |
| `midiport <nummer>` | MIDI-Ausgang der Clock, Nummer in der Liste; `-1` = keiner |
| `delugeport <nummer>` | Ausgang für den Grundton; `-1` = aus |
| `ports` | Liste der MIDI-Ausgänge anfordern (die exe fragt sie neu ab) |
| `key 0\|1` | Tonarterkennung aus / an (spart die teuerste Rechnung) |
| `sendroot` | Grundton jetzt senden |
| `learnnote` | Lernnote für TRANSPOSE senden |
| `reset` | Takterkennung zurücksetzen |
| `save` | Einstellungen nach `beatbridge.ini` schreiben |

Rückweg: Die exe schickt ihre Einstellungen in jeder Zustandsnachricht mit
(`kickSens`, `secSens`, `midiOff`, `lead`, `clockOn`, `delugeOn`, `clockPort`,
`dlPort`, `dev`, `port`, `sr`). Die **Liste** der MIDI-Ausgänge geht als eigene
Nachricht (`{"ports":[…],"clockPort":1,"dlPort":1}`), nicht in jeder
Zustandsnachricht: Die geht 70-mal je Sekunde raus, die Liste ändert sich fast nie.
Geschickt wird sie, wenn ein Client dazukommt und auf den Befehl `ports`.
Die Seite übernimmt sie **einmal** beim Verbinden – im BeatBridge-Modus ist die INI die
maßgebliche Stelle, nicht der Browser-Speicher.

## MIDI-Ausgang selbst wählen (3.12.2026)

Bis hierher wurde der Ausgang nur automatisch gewählt: `[midi] ausgang` als Namensteil
(Standard „UM-ONE“), und wenn das nicht passte, der erste Ausgang der Liste. Auf Wunsch
des Nutzers ist er jetzt in **beiden** Ausgabeformen im Betrieb wählbar – nötig, sobald
mehrere MIDI-Anschlüsse vorhanden sind. Die automatische Wahl bleibt als Vorbelegung.

| Ausgabeform | Wie gewählt wird |
| :-- | :-- |
| **Exe mit WebApp** | Die exe schickt ihre Portliste, die beiden Auswahlfelder der Seite bedienen sie über `midiport` / `delugeport`. Gespeichert wird mit „💾 Als Starteinstellung speichern“. |
| **Vollständige WebApp** | Die vorhandenen Web-MIDI-Felder, jetzt schon beim Aufklappen gefüllt. Die Wahl liegt im Browser-Speicher (`SET.midiName`, `SET.dlName`). |

Vorher waren die beiden Felder im BeatBridge-Modus **verborgen** (`BB_HIDDEN`), weil die
exe sendet und nicht der Browser. Jetzt stehen in ihnen die Ausgänge der exe; verborgen
bleibt nur, was die exe beim Start aus der INI liest und im Betrieb nicht umschaltet
(Kanal, „Moll als paralleles Dur“, Start/Stop).

**Gespeichert wird der Name, nicht die Nummer.** Nummern verschieben sich, wenn ein Gerät
an- oder abgesteckt wird; der Name wird beim Start als Teilstring gesucht, und ein
vollständiger Name passt immer auf sich selbst.

### Vier Fehler, die erst beim Durchprobieren auffielen

Alle vier traten nicht beim geradlinigen Umschalten auf, sondern erst bei der Rückkehr
in einen vorherigen Zustand – derselbe Befund wie bei der WebAssembly-Anbindung.

1. **„Wunsch“ und „läuft gerade“ waren eine Variable.** `clockWanted` hieß beides. Wer
   den Ausgang auf „– keiner –“ stellte und dann wieder einen wählte, hatte die Clock
   dauerhaft verloren: Beim Abschalten ging die Variable auf `false`, und der Portwechsel
   startete deshalb nichts mehr. Jetzt steht `clockWish` für den Wunsch des Nutzers
   (Haken, Taste `m`, `[midi] clock`) und `clockWanted` für den Ist-Zustand. Dasselbe
   für die Grundton-Ausgabe (`dlWish`).
2. **Die Grundton-Ausgabe kam nach einem Umweg nicht zurück.** Sie folgt dem Clock-Port,
   wenn kein eigener gewählt ist – abgefragt wurde aber der Ist-Zustand (`dlOut == &midi`),
   und der war nach „– keiner –“ `nullptr`. Jetzt sagt `dlFolgtClock`, ob der Nutzer
   einen eigenen Ausgang gewählt hat. Ein ausdrückliches „– keiner –“ bleibt aus, auch
   nach einem Clock-Wechsel.
3. **Denselben Ausgang zweimal zu öffnen schlägt fehl** (`MMSYSERR_ALLOCATED`, am
   DUO-CAPTURE EX gemessen). Hatte der Deluge einen eigenen Ausgang und legte man die
   Clock auf denselben, blieb die Clock stumm. Jetzt wird der Deluge-Handle zuerst
   losgelassen; danach teilen sich beide den Port der Clock – genau das tut die exe beim
   Start schon, wenn der Deluge am UM-ONE hängt.
4. **Nach einem Quellenwechsel bedienten die Felder weiter die exe.** Wählt man in der
   Seite Mikrofon, Datei oder Demo-Beat, endet der BeatBridge-Modus. Die Handler der
   beiden Felder zeigten aber weiter auf `bbSend('midiport …')`, und in der Liste standen
   die Nummern der exe. Der Rückweg in `attach()` stellt sie jetzt mit zurück.

### Nebenbei behoben: `.\build.ps1` brach ohne Fehler ab

Der Nutzer hatte berichtet, das Bauen gehe nicht. Ursache: `vcvars64.bat` schreibt auf
dieser Installation einen Hinweis auf stderr („Der Befehl vswhere.exe … konnte nicht
gefunden werden“) und läuft **trotzdem erfolgreich durch** (Exit 0). Mit
`$ErrorActionPreference = "Stop"` macht PowerShell aus jeder stderr-Zeile eines nativen
Programms einen `NativeCommandError` und bricht ab. Maßgeblich ist der Rückgabewert, nicht
stderr – derselbe Stolperstein wie bei `emsdk_env.bat` (`EMSDK_QUIET=1`).

### Gemessen

Gemessen in **einer** Instanz unter gleicher Last (Seite mit laufender Szene im Browser,
Demo-Beat als Tonquelle über Loopback), damit die Zahlen vergleichbar sind:

| | Jitter Mittel | Maximum | Threads |
| :-- | --: | --: | --: |
| im Ruhebetrieb, vor den Wechseln (565 Statuszeilen) | +0,061 ms | 0,558 ms | 9 |
| unmittelbar nach 5 Wechseln | +0,061 ms | 0,200 ms | 8 |
| nach weiteren 20 Wechseln im Sekundentakt | +0,204 ms | 0,448 ms | **9** |

Die Threadzahl ist der eigentliche Prüfpunkt: Jeder Wechsel hält den Clock-Thread an und
startet ihn neu. Bliebe einer liegen, würden zwei Threads auf denselben Port senden –
doppelte Impulse, und das Gerät liefe mit doppeltem Tempo. **9 vor und nach 25 Wechseln**
(320 Handles) heißt: `clock.stop()` joint seinen Thread zuverlässig. Die 8 in der Mitte
ist ein Treiber-Thread von WinMM, der beim Portwechsel abgebaut wurde – die Zahl schwankt
um ±1, sie steigt aber nicht mit der Zahl der Wechsel.

Dass das Mittel im dritten Fall höher liegt, ist kein Rückschritt: Die Statistik wird bei
jedem `clock.start()` zurückgesetzt, und 20 Wechsel in sieben Sekunden füllen sie fast nur
mit Anlaufphasen. Zu messen ist der **Abstand zum geplanten Sendezeitpunkt**, nicht der
Abstand zweier Impulse – Letzterer enthält auch die gewollte Phasenregelung.

Die Analyse ist unberührt (nur `main.cpp`, `config.cpp` und die Seite geändert); das
Testsignal bestätigt es: Schlagabweichung Median 3,6 ms, 90 % 5,6 ms, Maximum 7,6 ms;
Kick 100/100, Hi-Hat 99/93, Snare 100/57; Abschnitte 5 erkannt, 0 verpasst, 0 Fehlauslöser.
Szenen-Selbstprüfung (`window.__viz.selftest()`) leer.

## Der Puls der Grafik (4.12.2026)

Der Nutzer berichtete, der Puls sitze bei manchen Szenen auf der Kick und bei anderen
nicht. Der Hinweis **„bei manchen Szenen"** schließt die Analyse aus – sie liefert allen
Szenen dieselben Werte.

**Gefunden: zwei Zeitbasen.** Die Seite bildete ihren Puls als
`max(beat*.8, ENV.k, acc)` – Maximum aus der Hüllkurve des **vorhergesagten Schlags**
und der der **erkannten Kick**. Am synthetischen Testsignal fallen beide zusammen
(Median 7,5 ms, nie über 16 ms), weshalb es nie auffiel. **An echter Musik liegen sie in
10 % der Schläge 47–80 ms auseinander** – bei 120 BPM eine Achtel. Dann gibt es zwei
Pulse je Schlag, und welcher der höhere ist, wechselt von Schlag zu Schlag.

Jetzt gilt: Eine Kick näher als `KICK_RASTER` = 0,18 Periode am vorhergesagten Schlag
ist **derselbe Schlag** und verstärkt den Rasterpuls, statt einen eigenen zu setzen.
Weiter entfernt (eine Sechzehntel ist 0,25 Periode) behält sie ihren eigenen Puls, damit
Synkopen sichtbar bleiben.

**Ebenfalls geändert – Gewichtung in der Evolution.** Dort *ist* die Formel das Bild. Die
Baustein-Kategorie `'beat'` hatte drei gleich gewichtete Quellen: `KB` (auf dem Schlag),
`uBass` (grob auf der Kick) und `uHigh` – und `uHigh` sitzt **auf den Hi-Hats, also auf
den Achteln**. Zwei Drittel der gezogenen Pulsquellen lagen damit nicht auf dem Schlag.
`KB` wiegt jetzt das 2,5-fache: Taktanteil 0,47 → 0,60, Szenen mit Taktbezug in der
Minderheit 22 % → 3 %.

> **Nicht an `EOP` rühren.** Gespeicherte Evolution-Genome halten Indizes in diese
> Bausteinliste (`EOP[n.o]`); eine Einfügung oder Umsortierung deutet den Pool des
> Nutzers um. Gewichte (`opWeights`) zu ändern ist unschädlich, neue Bausteine nur am
> **Ende** anhängen.

**Nebenbei behoben:** Die **Sog-Spirale** hatte als einzigen Taktbezug `+.12*KB` auf die
Flussgeschwindigkeit – eine Geschwindigkeitsänderung von 12 % sieht man nicht. Jetzt
zieht der Schlag die Spirale kurz zusammen (`p*=1.-.11*KB`), was die Sogbewegung erst
sichtbar macht.

**Zwei Messversuche, die nichts taugten** (lehrreich für die nächste Frage dieser Art):
Zu zählen, ob `KB` im Shader *vorkommt*, ergab 100 % für alle Familien – jede Szene hat
irgendwo einen Taktbezug. Das *Verhältnis* der Vorkommen sah nach einer Erklärung aus,
unterscheidet aber nicht zwischen Puls und Klangfarbe: In „Korallen-Labyrinth" oder
„Ferrofluid" treibt `uBeat` den Puls, und `uBass`/`uHigh`/`uLevel` machen Farbe und Form
– richtig gebaut, trotz schlechter Kennzahl. Einzelheiten in Abschnitt 19 der Messwerte.

**Noch ungeprüft:** `__viz.pulsStart()` / `__viz.pulsErgebnis()` misst, was man wirklich
sieht – Bildhelligkeit je Bild, Phasenlage über zirkuläre Statistik. Im Testbrowser lief
die Seite mit 2 fps (gedrosselter Browser-Pane), womit eine Phasenmessung innerhalb
eines 484-ms-Schlags unmöglich ist. Am echten Rechner nachzuholen.

## Der letzte Rest: mein eigener Kick-Versatz rauschte (6.12.2026)

Nach dem Portieren der Phasenkorrektur berichtete der Nutzer: „Es ist jetzt besser. Nur
wenn der Beat mit dem Puls uebereinstimmt, laeuft hin und wieder der Puls dem Beat davon
und wird dann wieder synchron."

„Laeuft davon und wird wieder synchron" ist das Bild einer Regelung, die wegzieht und
zurueckholt. Erstmals wurde deshalb gemessen, **welcher Zweig der Phasenregelung wie oft
greift** – eine Diagnose, die die exe ueber `onPhase` laengst hat (`bb_offline -v` zeigt
sie Schlag fuer Schlag) und der Seite fehlte. Sie steht jetzt in
`__viz.phasenStand()`.

### Die Phasenregelung war es nicht

| über 58 s, 121 Schläge | Wert |
| :-- | --: |
| sanft ausgeregelt (klein) | 106 |
| abgewartet (große Abweichung) | 15 |
| **übernommen (Sprung)** | **0** |
| Fehler Median | 4,3 ms |
| Fehler 90 % | 100,1 ms |

Die Verteilung ist **bimodal**: 103 von 127 Schlägen unter 10 ms, dazu 16 Ausreißer, die
alle **positiv** sind und bei 98,8 bis 115,3 ms liegen – das ist der dokumentierte
Hi-Hat-Versatz (0,217 Perioden). Die neue Sperre verwirft sie korrekt: nie 16 in Folge,
also nie übernommen. Nur 2 % der Schläge liegen im Bereich 0,04–0,12 P, wo sanft
nachgezogen wird. **Die Phase springt also nicht und zieht auch nicht weg.**

### Es war der Kick-Versatz – ausgerechnet am starren Material

Damit blieb ein Freiheitsgrad, der bisher nie über die Zeit beobachtet wurde: Der Puls
ist `oscNext + KPLL.off`, und `off` ist der Median der Kick-Versaetze. Gemessen am
Demo-Beat ueber 35 s:

| | Wert |
| :-- | --: |
| Spanne | **9,1 ms** |
| Verlauf | 7,2 → 9,4 → 10,2 → 10,7 → 9,1 → 8,6 → 4,0 → 1,8 → 1,8 → 4,1 |

Langsam hoch, dann zurueck, dann wieder hoch – genau die beschriebene Bewegung.

**Und der Witz daran:** Beim Demo-Beat liegt die Kick exakt auf dem Raster. Der Versatz
hat dort **nichts zu korrigieren** und traegt nur die Streuung der Kick-Erkennung bei. Er
war an der Stelle, wo er helfen soll (echte Musik mit lueckenhafter Kick), richtig – und
am starren Material schaedlich.

### Behoben mit einer weichen Totzone

```
weich = med > 0 ? max(0, med - 4 ms) : min(0, med + 4 ms)
```

Der Betrag wird um 4 ms verkleinert, **nicht auf null geschaltet**. Eine harte Schwelle
wuerde bei einem Versatz um 4 ms hin und her schalten und neue Unruhe erzeugen; die
weiche Form ist stetig.

Der Wert ist an sechs Liedern gemessen, mit `--kickversatz <N> <Min> <Gain> <Raster>
<Totzone>`:

| Totzone | sichtbar verschoben, Mittel über 6 Lieder |
| --: | --: |
| 0 ms (vorher) | 14,3 % |
| **4 ms** | **14,3 %** |
| 6 ms | 14,5 % |
| 8 ms | 15,7 % |
| 12 ms | 16,3 % |

4 ms kostet also **nichts** an echter Musik. Am Demo-Beat:

| | vorher | nachher |
| :-- | --: | --: |
| Kick-Versatz, Spanne | 9,1 ms | **0,1 ms** |
| Verlauf | 7,2 → 10,7 → 1,8 → 4,1 | 0 / 0 / 0 / 0 … |
| Periode (Soll 483,87 ms) | 484,2 | **483,8** |

### Was dabei zu lernen war

**Eine Korrektur, die an einem Material hilft, kann an einem anderen schaden – und das
sieht man nur, wenn man beide messt.** Der Kick-Versatz wurde an echter Musik entwickelt
und dort gemessen (Abschnitt 20). Am starren Demo-Beat wurde er nie geprueft, weil dort
„ja ohnehin alles stimmt". Genau dort war er der letzte sichtbare Fehler.

Die Totzone ist die allgemeine Antwort darauf: Eine Korrektur, die kleiner ist als das
Rauschen der Groesse, auf der sie beruht, soll nicht wirken.

**Gebaut:** `BeatBridge.exe` 800 kB, `dist\webapp` 379 kB. exe-Analyse unverändert
(Median 3,6 ms, Kick 100/100, Snare 100/94, Hi-Hat 99/93, Abschnitte 5 erkannt);
`selftest()` 0 Fehler, `pulsTest()` 67 Szenen, Median 0,151.

**Offen bleibt** der Hi-Hat-Versatz selbst: In 13 % der Schläge zeigt die Vorhersage der
Seite rund 105 ms daneben. Die Sperre verwirft das richtig, aber in diesen Schlägen
bekommt der Taktgeber **keine** Korrektur – er laeuft frei. Das ist der Grund, warum die
90-%-Marke der Seite bei 11,4 ms liegt und die der exe bei 5,6 ms. Der saubere Weg bleibt,
das WebAssembly-Modul in die exe-Seite einzubetten.

## Gefunden: die Seite hatte die Phasenkorrektur der exe nie bekommen (6.12.2026)

Der Nutzer hat den Fehler in drei Schritten eingegrenzt, und jeder Schritt hat etwas
ausgeschlossen:

1. „Die 3. also die mittlere" – beim Nonius fällt die 0-ms-Scheibe mit dem Prüfklick
   zusammen. **Die Ausgabe stimmt.**
2. „Der neue Klick stimmt ja auch zur Szene. Nur driftet der künstliche Kick zum Beat
   immer wieder mal, obwohl sich der Beat nicht ändert." **Es ist das Raster, nicht die
   Ausgabe.**
3. Auf die Frage, ob es auch beim eingebauten Demo-Beat driftet: **„ja, tut er."** Damit
   ist das menschliche Timing echter Musik ausgeschlossen – der Demo-Beat ist starr.

Schritt 3 war der entscheidende, denn er verschiebt die **Kette**: Beim Demo-Beat endet
der BeatBridge-Modus, die Seite erzeugt den Ton selbst und analysiert ihn selbst. In der
exe-Variante hat die Seite kein WebAssembly-Modul (`build.ps1` lässt es bewusst weg,
„dort rechnet die exe") – also läuft dort die **ältere JavaScript-Analyse**, und die war
nie gemessen worden.

### Die Messung: 125,7 ms Spanne

Der Demo-Beat kennt seine eigenen Kickzeitpunkte (`demoKicks`, in der Audiouhr), und
`klickLog` hält die geplanten Prüfklicks. Damit ist der Vergleich hart, ohne Raten:

| über 38 s, 62 Paare | Wert |
| :-- | --: |
| Mittel | **0,9 ms** |
| Spanne | **125,7 ms** (−72,3 bis +53,4) |

Also **kein fester Versatz, sondern Wandern** – im Mittel liegt das Raster richtig, im
Einzelfall bis zu einem Viertel Schlag daneben. Genau das Bild „mal synchron, mal nicht".

### Die Ursache: eine Verbesserung, die nur in der exe landete

In CLAUDE.md steht sie seit längerem unter „**In der exe geändert – Phase (gemessen,
deutlich besser)**": In Takten ohne Kick beherrschen die Hi-Hats die Anschlagsfunktion,
die Vorhersage springt um eine Sechzehntel, und die alte Regel gab nach 8 Schlägen nach –
dazu nur zur Hälfte, worauf der sanfte Zweig den Rest nachzog. Die exe bekam dafür zwei
Regeln:

1. Liegt die Abweichung auf einer Unterteilung des Schlags (Sechzehntel ≈ P/4 oder
   Achtel ≈ P/2, je ±6 %), braucht es **16 statt 8** Bestätigungen.
2. Wird übernommen, dann **ganz statt zur Hälfte**.

**Die Seite behielt `oscNext += e*.5` nach 8 Schlägen** – den alten Stand. Dass die
Messwerte der exe denselben Fehler nennen (90 % bei 96,8 ms vorher, 5,6 ms danach), war
der Beleg: Meine 125,7 ms sind dieselbe Größenordnung.

### Nach dem Portieren

| | vorher | nachher |
| :-- | --: | --: |
| Spanne | 125,7 ms | **30,4 ms** |
| kleinster / größter Versatz | −72,3 / +53,4 ms | **−18,3 / +12,1 ms** |
| Median (Betrag) | – | 4,8 ms |
| 90 % | – | 11,4 ms |
| Periode (Soll 483,87 ms) | 484,2–485,6 | **483,9** |

Der Verlauf zeigt das Einschwingen: anfangs 12 ms, nach einer halben Minute unter 4 ms.
Dass auch die **Periode** jetzt stimmt, ist Folge davon: Die Tempo-Feinregelung läuft über
eine Ausgleichsgerade durch die letzten 16 Schlagzeitpunkte, und gesprungene Phasen haben
sie verfälscht.

Die restlichen 11,4 ms (90 %) gegen 5,6 ms in der exe sind erklärbar: Die Kette in der
Seite hat zusätzlich die Hop-Quantisierung des Worklets (512 Samples = 11,6 ms bei
44,1 kHz) und die Umrechnung zwischen Audiouhr und Wanduhr.

### Zwei Verbesserungen auf dem Weg, die weniger brachten

Beide sind richtig und bleiben, aber sie waren nicht die Ursache:

* **Parabolische Feininterpolation der Periode in `fitTempo`.** Die Suche läuft dort in
  ganzen Millisekunden; bei 124 BPM liegt die echte Periode bei 483,87 ms und ist nie zu
  treffen. Die exe interpoliert an dieser Stelle längst, der Seite fehlte es. Messbar
  besser (Periodenfehler 1,7 → 0,33 ms), aber **nicht die Erklärung**: Bei einer
  Phasenregelung mit Faktor 0,35 bleibt von 0,33 ms Drift je Schlag weniger als 1 ms
  stationarer Fehler übrig. Das war der Punkt, an dem die Rechnung die eigene Hypothese
  widerlegte.
* **Stabilere Uhrabbildung** (`audioNachWand`). Vorher rechnete `btFeed` mit
  `now - (ac.currentTime - tb)*1000`, also zwei Uhren in einer Formel – `ac.currentTime`
  wird nur zu Taskbeginn fortgeschrieben. Der Versatz beider Uhren ist aber eine
  Konstante und wird jetzt geglaettet geführt (Minimum über die letzten Messungen,
  dieselbe Überlegung wie beim Netzlaufzeit-Abgleich). Brachte 0,2 ms.

### Was daraus zu lernen ist

**Zwei Analysen, die dasselbe tun sollen, driften auseinander, wenn nur eine gemessen
wird.** Genau diese Begründung steht in CLAUDE.md für den Umstieg auf WebAssembly: Die
JavaScript-Analyse war der exe „um das Tonartprofil, das Akkorddauer-Kriterium, die
Führungsdauer in der Sicherheitsformel und drei Takt-Parameter hinterher – **ohne dass es
jemandem auffiel**, weil im BeatBridge-Modus ohnehin die exe rechnet." Hier war es die
Phasenkorrektur, und aufgefallen ist sie erst, als der Nutzer eine andere Quelle wählte.

**Der eigentliche Schluss daraus ist nicht erledigt:** Richtig wäre, das WebAssembly-Modul
auch in die exe-Seite einzubetten, damit bei Demo-Beat, Mikrofon und Datei dieselbe
Analyse läuft wie im BeatBridge-Modus. Dagegen steht die Vorrang-Regel – eine
`web\beat-visualizer.html` neben der exe wird zur Laufzeit bevorzugt, und die hat das
Modul nicht. Der Weg wäre: `build.ps1` erzeugt eine Zwischendatei mit Modul, CMake bettet
die ein, und die Vorrang-Regel greift nur noch, wenn die Datei ausdrücklich gewollt ist
(etwa über einen Schalter). Kosten: rund 91 kB mehr in der exe. **Nicht gemacht**, weil es
den Entwicklungsweg über `web\beat-visualizer.html` berührt – das sollte der Nutzer
entscheiden.

**Gebaut:** `BeatBridge.exe` 798 kB, `dist\webapp` 376 kB. exe-Analyse unverändert
(Median 3,6 ms, Kick 100/100, Snare 100/94, Hi-Hat 99/93, Abschnitte 5 erkannt);
`selftest()` 0 Fehler, `pulsTest()` 67 Szenen, Median 0,158.

## Der Klick driftet gegen die Musik – drei Hypothesen, drei Widerlegungen (6.12.2026)

Der Nutzer hat den Fehler mit zwei Sätzen genau eingegrenzt. Erst: „Die 3. also die
mittlere" – beim Nonius fällt die 0-ms-Scheibe mit dem Prüfklick zusammen. Dann: **„Der
neue Klick stimmt ja auch zur Szene. Nur driftet der künstliche Kick zum Beat immer
wieder mal, obwohl sich der Beat nicht ändert."**

Damit ist die Ausgabe erledigt und die Suche verschoben: Blitz und Klick fallen zusammen
(beide aus demselben Raster), aber das **Raster selbst** sitzt nicht stabil auf der Musik.
Das ist die Phase der Takterkennung – und genau der Befund, mit dem diese Messreihe
angefangen hatte:

| Lied | Kick auf … Schlägen | größter Sprung des Versatzes |
| :-- | --: | --: |
| Silver Cord | 92 % | 11 ms |
| Ginger | 50 % | 29 ms |
| **Creep** | **40 %** | **75 ms** |

Drei naheliegende Stellhebel wurden daraufhin durchgemessen. **Alle drei sind widerlegt –
der heutige Stand ist in allen drei Fällen der beste.**

### Widerlegt: eine stärkere Tieftongewichtung der Anschlagsfunktion

Der Gedanke: Die Phase wird gegen die Anschlagsfunktion geregelt, und die enthält jeden
Transienten. Eine stärkere Gewichtung der tiefen Bins müsste sie näher an der Kick
halten. `--odfgew <tief> <mittel> <hoch>` macht es verstellbar (Standard 3,0 / 1,5 / 0,5),
`test\werkzeuge\odfgewicht.py` fährt die Reihe.

| Gewichtung | testbeat gegen Soll (Median) | Creep: Sprung | Ginger: Sprung |
| :-- | --: | --: | --: |
| **3,0 / 1,5 / 0,5** | **3,6 ms** | **74,8 ms** | 28,6 ms |
| 4,0 / 1,5 / 0,4 | **236,5 ms** | 93,2 ms | 12,1 ms |
| 5,0 / 1,2 / 0,3 | 235,1 ms | 86,2 ms | 92,2 ms |
| 8,0 / 0,8 / 0,2 | 231,7 ms | 92,6 ms | 11,5 ms |

**236 ms sind eine halbe Periode:** Die Erkennung kippt auf den Gegentakt. Die Begründung
im Quelltext („ohne sie rastet die Phase um eine Sechzehntel versetzt auf die Hi-Hats
ein") beschreibt also nur die eine Richtung – nach oben ist der Spielraum genauso eng.
Dass Ginger bei 4,0 besser wird, ist kein Argument: Bei 5,0 ist es dreifach schlechter,
die Reihe ist nicht monoton, und am Testsignal ist jeder Wert außer dem Standard unbrauchbar.

### Widerlegt: ein schnellerer Kick-Versatz

Der Gedanke war rechnerisch gut: Der Versatz mittelt den Median über 16 Kicks; bei Creep
mit Kick auf 40 % der Schläge sind das **26 Sekunden**, während die gemessene Wanderung in
10 Sekunden passiert. `--kickversatz <N> <Min> <Gain> <Raster>` und
`test\werkzeuge\kickversatz.py`:

| Fenster / Min / Gain | Creep: Sprung | Creep: verschoben | Mittel über 6 Lieder |
| :-- | --: | --: | --: |
| **16 / 6 / 0,25 (Stand)** | 71,8 ms | **22 %** | **14,3 %** |
| 8 / 4 / 0,25 | 81,2 ms | 27 % | 15,2 % |
| 6 / 3 / 0,50 | **62,0 ms** | 27 % | 15,8 % |
| 4 / 2 / 0,50 | **56,2 ms** | 26 % | 15,2 % |

Hier zeigt die Messung etwas Lehrreiches: Die schnellen Varianten folgen der Wanderung
**besser** (Sprung 72 → 56 ms), machen den Puls aber **schlechter** (22 → 26 %). Sie erben
die Streuung der Kick-Erkennung, und die ist größer als der Gewinn. Die Trägheit ist also
kein Versehen, sondern der Preis für Ruhe – und der heutige Wert trifft das Optimum.

### Widerlegt (schon vorher): eine trägere Phasenregelung

Siehe Abschnitt 20: Jeder Wert unter 0,35 ist schlechter, in beiden Maßen.

### Dagegen gemessen: in der echten Kette driftet nichts

Bisher wurde offline gemessen. Jetzt derselbe Test durch die **ganze** Kette – exe,
WASAPI-Loopback, WebSocket, Seite – mit dem starren Testsignal, 50 Proben über 30 s:

| | Wert |
| :-- | --: |
| Versatz Kick ↔ Grafikraster, Median | −4,6 ms |
| Spanne | **7,8 ms** (−7,5 bis +0,3) |

**Am starren Testsignal ist das Raster stabil.** Bemerkenswert dabei: Der Browser-Pane
rendert in diesem Lauf mit **1 Bild je Sekunde**, und der Versatz bleibt trotzdem ruhig –
der Beleg, dass die Entkopplung vom Bildtakt (Ursache 5) trägt.

### Was daraus folgt, und was offen ist

Die bekannten Stellhebel sind ausgereizt; am starren Material ist nichts zu sehen. Damit
bleiben drei Möglichkeiten, und **welche es ist, entscheidet eine einzige Frage: Tritt es
auch beim eingebauten Demo-Beat auf?** Der ist starr wie das Testsignal.

1. **Nur bei echter Musik** – dann ist es das menschliche Timing des Materials. Creep ist
   handgespielt; die einzelne Kick liegt dort nicht auf einem starren Raster, und ein
   Taktgeber, der dem Mittel folgt, liegt zwangsläufig mal davor und mal dahinter. Dann
   wäre die Frage nicht „wie korrigiere ich das", sondern „will ich dem Timing folgen" –
   und das hieße, die Grafik an die **Kick** zu hängen statt an das Raster, also die
   Stellung „Nur Kick (Flashlight)".
2. **Auch beim Demo-Beat** – dann ist es ein echter Fehler, und er liegt nicht in der
   Analyse (offline gemessen) und nicht in der Kette bis zur Seite (oben gemessen),
   sondern im Rendering: Compositing-Jitter oder Bildratenschwankung. Dann hilft
   `__viz.pulsStand().bildrate`: Liegt die **Spanne** weit auseinander, ist es das.
3. **Die Ausgabeverzögerung der Musik.** Im exe-Modus greift der Loopback das Signal ab,
   bevor es den Ausgabepuffer durchlaufen hat; die Musik wird also etwas später gehört,
   als die exe sie analysiert. Das wäre ein **konstanter** Versatz und erklärt kein
   Driften – wohl aber, dass der Klick gegen die Musik um einen festen Betrag versetzt
   sein kann, ohne dass die Analyse falsch liegt. Ungeprüft, weil dafür ein zweiter
   Zeitbezug fehlt.

**Neu zum Messen:**

| Werkzeug | Zweck |
| :-- | :-- |
| `bb_offline --odfgew <t> <m> <h>` | Bandgewichtung der Anschlagsfunktion (Standard 3,0/1,5/0,5) |
| `bb_offline --kickversatz <N> <Min> <Gain> <Raster>` | Trägheit des Kick-Versatzes (Standard 16/6/0,25/0,18) |
| `test\werkzeuge\odfgewicht.py` | Messreihe über die Bandgewichtung |
| `test\werkzeuge\kickversatz.py` | Messreihe über den Kick-Versatz |
| Taste `n` im Abgleich | Nonius-Skala: grob (±40) / fein (±20) / sehr fein (±10 ms) |

**Gebaut:** `BeatBridge.exe` 793 kB, `dist\webapp` 372 kB. Analyse unverändert – alle
drei Stellhebel sind nur als Schalter vorhanden, die Standardwerte stehen unverändert
(Median 3,6 ms, Kick 100/100, Snare 100/94, Hi-Hat 99/93, Abschnitte 5 erkannt).

## Der Rest-Jitter: was noch blieb, und das Werkzeug dagegen (6.12.2026)

Der Nutzer nach den acht Korrekturen: „Immer noch manchmal synchron und dann wieder nicht,
obwohl beim gleichen Lied der Beat klar zu hören ist und sich nicht verändert hat."

Diesmal wurden **zwei Hypothesen gemessen und beide widerlegt** – das ist das Ergebnis.
Danach blieb nur eine Erklärung übrig, und die ist von innen nicht messbar. Deshalb gibt
es jetzt ein Werkzeug, mit dem sie der Nutzer beziffern kann.

### Widerlegt 1: Die Phase wandert zwischen Klickplanung und Blitz

Der Verdacht war naheliegend: Der Klick wird 400 ms im Voraus geplant und ist dann von
Web Audio festgenagelt; der Blitz wird in jedem Bild neu aus `oscNext + KPLL.off`
gerechnet, und `bbApply` korrigiert `oscNext` 70-mal je Sekunde. Zwischen beiden liegen
also bis zu 28 Phasenkorrekturen.

**Gemessen** (Rasterzeitpunkt eines bestimmten Schlags, zweimal berechnet mit 300 ms
Abstand, 40 Proben):

| | Wert |
| :-- | --: |
| Median | **0,1 ms** |
| 90 % | 1,1 ms |
| Maximum | 1,7 ms |

Die Phase steht. Das erklärt keinen sichtbaren Versatz.

### Widerlegt 2: Klick und Blitz sitzen auf verschiedenen Rastern

Das war bis dahin eine **Annahme**, keine Messung. Jetzt protokollieren `klickLog` und
`grafikLog` beide Zeitpunkte in der Wanduhr, und `__viz.rasterVergleich()` hält sie
gegeneinander:

| | Wert |
| :-- | --: |
| Median | **0,87 ms** |
| 90 % | 3,66 ms |
| Maximum | 5,47 ms |

Auch das stimmt also. **Die Zeitpunkte sind in Ordnung** – beide Ausgaben beziehen sich
auf denselben Schlag, auf die Millisekunde.

### Was übrig bleibt: der Weg vom Rasterzeitpunkt bis zum Licht

Bleibt die Strecke, die ein Programm von innen nicht sehen kann: GPU, Browser-Compositing,
Monitor. Wäre sie konstant, wäre sie mit dem Puls-Versatz auszugleichen. Der Nutzer sieht
aber eine **Schwankung**, und dafür gibt es zwei Kandidaten, die beide von der Bildrate
abhängen:

* Ein Blitz kann nur in einem Bild erscheinen. Steht ein Bild 17 ms, ist die Unsicherheit
  17 ms; steht es wegen eines Rucklers 50 ms, sind es 50 ms. Das zeitliche Antialiasing
  glättet die **Helligkeit**, aber ein Bild, das 50 ms steht, zeigt den Blitz eben 50 ms.
* Zwischen `gl.drawArrays` und dem Bild auf dem Schirm liegen ein bis zwei Frames, und das
  schwankt – besonders bei dieser Seite mit Fluss-Morph, Framebuffer-Ping-Pong und
  Offscreen-Layern.

### Das Werkzeug: ein Nonius aus fünf Blitzen

Eine einzelne Scheibe sagt nur „zu früh" oder „zu spät" – **nicht um wieviel.** Die
Testszene `Taktpruefung` zeigt deshalb jetzt **fünf** Scheiben mit bekanntem Versatz:

| Scheibe | Versatz | Farbe |
| :-- | --: | :-- |
| links außen | −40 ms | orange |
| links | −20 ms | orange |
| **Mitte** | **0 ms** | **weiß** |
| rechts | +20 ms | blau |
| rechts außen | +40 ms | blau |

Damit sind **zwei** Fragen beantwortbar, die vorher offen waren:

1. **Wie groß ist der Versatz?** Die Scheibe, die mit dem Prüfklick zusammenfällt, nennt
   ihn in Millisekunden. Diesen Wert trägt man als Puls-Versatz ein (mit umgekehrtem
   Vorzeichen).
2. **Wie groß ist die Schwankung?** Wechselt die passende Scheibe von Schlag zu Schlag,
   ist die Spanne damit beziffert – „zwischen der zweiten und der vierten" heißt ±20 ms.

Das ist das Vernier-Prinzip: Der Mensch beurteilt Gleichzeitigkeit nur auf etwa 20 ms
genau, aber **welche von fünf Marken** passt, kann er sicher sagen.

### Dazu: die Bildrate wird angezeigt

`__viz.pulsStand().bildrate` nennt Median, 90 % und Maximum der Bilddauer der letzten
rund zwei Sekunden. **Die Spanne ist die aussagekräftige Zahl**, nicht die mittlere
Bildrate: Wenn der Median bei 17 ms liegt und das Maximum bei 60, dann ruckelt es, und
genau dort wandert der Blitz.

**Dabei ein Fehler, der beim Prüfen auffiel:** Die Statistik nahm zuerst `dt` aus der
Hauptschleife – und das ist dort auf 100 ms geklemmt (`Math.min(.1, ...)`), damit ein
Ruckler die Szenenbewegung nicht springen lässt. Gerade die Ausreißer über 100 ms sind
aber die, die den Blitz verschieben; die Diagnose hätte sie verschwiegen. Jetzt wird der
ungeklemmte Abstand gemessen. Sofort sichtbar geworden: Im Browser-Pane liegt der Median
bei 21 ms, das Maximum aber bei **1807 ms**.

### Nebenbei gefunden: ein hängender Client hielt den Versand an alle auf

Beim Messen zeigte die exe `Grafik 6` (sechs Clients nach mehreren Seitenneuladen), und
eine neu geladene Seite bekam **keine einzige Nachricht** mehr. Ursache: `broadcast()`
läuft sequenziell durch alle Verbindungen, und `::send` blockiert bei vollem Sendepuffer.
Ein Client, dessen Tab weg ist, dessen Socket aber noch offen steht, hält damit alle
anderen auf.

Behoben: Der Zustand ist als **verwerfbar** markiert. Vor dem Senden prüft `select()` mit
Zeitlimit null, ob der Puffer frei ist; wenn nicht, wird die Nachricht übersprungen (ganz,
nie halb – ein Teilframe zerstört den Stream). Bei 70 Nachrichten je Sekunde ist das
richtig: Die nächste kommt in 14 ms. Nach rund zwei Sekunden ohne freien Puffer gilt der
Client als tot. Die Portliste geht weiter garantiert raus.

> **Beim Probieren zu wissen:** Jedes Neuladen der Seite hinterlässt kurzzeitig eine alte
> Verbindung. Vor dieser Korrektur konnte das die Statusnachrichten verzögern – und damit
> genau die Unruhe erzeugen, die man zu messen versuchte.

### Geprüft

`selftest()` 0 Fehler mit dem neuen `uNonius`-Uniform, `pulsTest()` 67 Szenen, Median
0,149. Die Taktpruefung-Szene kommt durch die fünf kleineren Scheiben auf 0,058 statt
0,155 – das ist gewollt, sie bedecken zusammen weniger Fläche. Analyse unverändert
(Median 3,6 ms, Kick 100/100, Snare 100/94, Hi-Hat 99/93, Abschnitte 5 erkannt).

**Gebaut:** `BeatBridge.exe` 792 kB, `dist\webapp` 371 kB.

**Was weiter offen ist:** Ob der Rest-Jitter wirklich aus der Bildausgabe kommt, ist
damit noch nicht bewiesen – nur eingegrenzt. Der Nonius und die Bildraten-Anzeige liefern
die Zahlen, mit denen sich das entscheiden lässt; messen kann sie nur der Nutzer am
echten Rechner. Sollte die Bildrate dort sauber bei 60 fps liegen und die Scheibe
trotzdem wechseln, bleibt als Kandidat das Compositing – dann wäre der nächste Schritt,
die Szene testweise ohne Fluss-Morph und ohne Offscreen-Layer zu zeichnen.

## Warum der Abgleich in der exe am krassesten verschoben war (5.12.2026)

Der Nutzer berichtete nach den fünf Korrekturen: „Kick-Takt ist am besten. Sehr oft auch
synchron, aber immer wieder dann auch nicht synchron und verschoben. **Am krassesten
bemerkt man es beim ‚Ton/Bild abgleichen'.**" Und auf Rückfrage: „Ich rede von der exe."
Dazu der Hinweis: **„Die BPM Zahl bleibt aber bei einem Song konstant."**

Beide Angaben haben die Suche entschieden.

### Was der Hinweis auf das konstante BPM ausschließt

Er ist ein gültiges Argument: Tempo und Phase sind unabhängig. Ein Taktgeber kann
124,0 BPM konstant melden und seine Phase trotzdem um 50 ms verschieben – das sind ein
längerer und ein kürzerer Schlagabstand, im Mittel unverändert. Ein **Tempofehler** ist
damit aber ausgeschlossen.

### Und was „am krassesten beim Abgleich" ausschließt

Beim „Ton/Bild abgleichen" vergleicht man **Blitz gegen Prüfklick**, und beide entstehen
im Browser aus **demselben** Rasterzeitpunkt. Die Analyse kann daran also nicht schuld
sein, und die Phase auch nicht. Übrig bleibt der Weg von diesem Zeitpunkt bis zur
tatsächlichen Ausgabe – zwei verschiedene Wege, einer für Ton, einer für Bild.

Dort lagen drei weitere Fehler, und der erste erklärt, warum es **in der exe** am
schlimmsten war.

### Ursache 6: Der Klick trug die Ausgabeverzögerung, der Blitz nicht

`ac.currentTime` ist nicht der Augenblick, in dem man etwas hört, sondern der Block, der
gerade in den Audiographen geschrieben wird; hörbar wird er erst eine Pufferlänge später.
Die Planung lautete `klickTon(ac.currentTime + (t - jetzt)/1000)` – der Klick kam also um
genau diese Pufferlänge zu spät.

**Gemessen** über `ac.getOutputTimestamp()`, zehn Proben im laufenden exe-Modus:

| | Wert |
| :-- | --: |
| Median | **61,4 ms** |
| Spanne | 58,7 – 64,9 ms |

Bei 124 BPM ist das ein Achtel Schlag.

**Warum nur in der exe:** `leadMs()` zieht `ac.outputLatency` ab, aber nur wenn `viaDest`
gilt – also wenn der Ton aus der Seite selbst kommt. In der WebApp ist das so, und der
Blitz wurde dadurch zufällig um fast denselben Betrag mitverschoben; die beiden fielen
dort halbwegs zusammen. Im BeatBridge-Modus kommt der Ton vom System, `viaDest` ist false
und `leadMs()` liefert 0 – **der Klick trug die Verzögerung, der Blitz nicht.**

Jetzt rechnet `audioZeitFuer(T)` die Wanduhrzeit über `getOutputTimestamp()` in die
Kontextzeit um: `contextTime` ist der Frame, der im Augenblick `performanceTime` das
Ausgabegerät erreicht. Damit ist der Klick **genau auf dem Rasterzeitpunkt zu hören**.
Für Browser, die den Zeitstempel nicht füllen, bleibt `ac.outputLatency` als Rückfall.
Die Vorausplanung wächst von 300 auf 400 ms und das Mindestfenster von 5 auf 90 ms, sonst
fällt bei 70 ms Puffer der erste Klick jedes Schlags weg.

### Ursache 7: Der Blitz begann immer im ersten Bild nach dem Schlag

Ein Blitz kann nur in einem Bild erscheinen. `step(uAge,.045)` schaltete ihn im ersten
Bild ein, dessen Zeitpunkt nach dem Schlag lag – also **0 bis eine ganze Bilddauer zu
spät, und von Schlag zu Schlag anders.** Bei 60 fps sind das 0–17 ms, Mittel 8; bei 30 fps
das Doppelte. Genau dieser Rest ist das „sehr oft synchron, aber immer wieder nicht".

Zwei Maßnahmen:

1. **Halbes Bild vorverlegt.** Der Schlag fällt jetzt dem *nächstgelegenen* Bild zu, nicht
   immer dem ersten danach. Der Fehler wird ± eine halbe Bilddauer statt 0 bis +eine
   ganze – im Mittel also null statt 8 ms.
2. **Zeitliches Antialiasing** (`uFlash`). Statt an/aus bekommt der Blitz den **Anteil**,
   den das Fenster \[0, 45 ms\] am laufenden Bildintervall hat. Summiert man über eine
   Periode, ergibt sich `(45/bild) / (P/bild) = 45/P` – **unabhängig von der Bildrate.**
   Lichtmenge und zeitlicher Schwerpunkt des Blitzes stehen damit fest, wo auch immer die
   Bilder liegen.

Das ist kein Weichzeichnen des Zeitpunkts, sondern das Gegenteil: Die harte Kante bleibt,
nur ihre Lage wird nicht mehr auf das Bildraster gerundet.

### Ursache 8: Die Klickplanung lief im Bildtakt

`klickPlanen()` stand in `frame()`. Bei schwankender Bildrate wurde die Planung
ungleichmäßig, und bei einem Hänger von mehr als 310 ms fiel ein Klick ganz aus – hörbar
als Aussetzer, obwohl der Takt lief. Dasselbe Muster wie bei Ursache 5. Jetzt läuft ein
eigener Timer mit 40 ms, solange der Klick an ist.

> **Merksatz, jetzt zum dritten Mal:** Was an der Zeit hängt, gehört nicht in den
> Bildtakt. Mit 60 fps fällt der Unterschied nie auf.

### Nebenbei behoben: der Abgleich überschrieb die Starteinstellung

Der Knopf rief beim **Start** `saveSet()` – nachdem er Szenenwechsel abgeschaltet und
das Nachleuchten auf 0 gesetzt hatte. Damit wurden die Werkzeug-Werte als
Starteinstellung des Nutzers gespeichert; beim nächsten Laden waren sie die „vorigen"
Werte, und das Beenden stellte nichts mehr her. Gespeichert wird jetzt erst beim Beenden,
mit den echten Werten. Geprüft: Szenenwechsel an, Nachleuchten 65 – im Abgleich aus und
0 – danach wieder an und 65, Prüfklick aus.

### Gemessen in der exe

Mit dem Testsignal über den System-Loopback, Seite aus der exe:

| | Wert |
| :-- | --: |
| Takt | 123,9 BPM (Soll 124), eingerastet |
| Tonart | e-Moll, 100 % |
| Clock-Jitter | +0,07 ms im Mittel, 0,52 ms größte |
| Kick-Versatz | eingerastet, Fenster voll (16 Kicks), Versatz 6,8 ms |
| Grafikschläge | 16 in 8 s gegen 16,5 erwartete |
| Prüfklicks | **20 in 10 s gegen 20,6 erwartete** |
| Vorlauf (`leadMs`) | 0 ms – wie es im exe-Modus sein soll |

Vor der Korrektur lag der Klick 61,4 ms hinter dem Blitz; jetzt kommen beide aus
demselben Rasterzeitpunkt, der Klick zum hörbaren Augenblick, der Blitz mit ± halber
Bilddauer.

**Nicht gemessen:** der visuelle Abgleich selbst. Der Browser-Pane der
Entwicklungsumgebung rendert mit 1,8 bis 25 Bildern je Sekunde statt 60; eine
Phasenaussage innerhalb eines 485-ms-Schlags ist damit nicht möglich. Dass Blitz und
Klick nun zusammenfallen, ist gerechnet und in den Teilgrößen geprüft, **nicht gesehen**.

### Offen: die WebApp

Der Nutzer berichtet, die WebApp laufe „eher noch schlechter". Auf seinen Wunsch wurde
das nicht weiter verfolgt – der Fokus lag auf der exe. Zwei Verdachtsmomente sind
notiert, aber ungeprüft:
* Dort gilt `viaDest`, und `leadMs()` zieht `ac.outputLatency` ab. Nach der Korrektur von
  Ursache 6 trägt der Klick diese Verzögerung nicht mehr, der Blitz aber weiterhin – die
  beiden könnten dort jetzt um `outputLatency` auseinanderliegen. **Zu prüfen, ob
  `leadMs()` den Abzug überhaupt noch braucht, seit der Klick richtig gelegt ist.**
* Die WebAssembly-Analyse läuft im Hauptprogramm und damit hinter dem Rendering
  (Blockalter bis 104 ms gemessen). Ein Worker wäre der saubere Weg, ist aber ein
  eigenes Stück Arbeit.

**Gebaut:** `BeatBridge.exe` 788 kB, `dist\webapp` 367 kB. Regression unverändert
(Median 3,6 ms, Kick 100/100, Snare 100/94, Hi-Hat 99/93, Abschnitte 5 erkannt);
`selftest()` 0 Fehler mit dem neuen Uniform, `pulsTest()` 73 Szenen, `Taktpruefung`
unverändert Takt 0,155 / Band 0 / Anteil 1,0.

## Der Puls lief auseinander – fünf Ursachen, keine war die Vorhersage (5.12.2026)

Der Nutzer berichtete nach dem Einbau der Testszene: „Es ist immer wieder synchron und
dann läuft es auseinander." Sein Schluss: die Vorausplanung des Schlags sei für den
Szenenpuls der falsche Weg, besser eine direkte Reaktion auf die Kick, „wie ein
Flashlight". Dazu: „Bei der WebApp funktioniert es übrigens noch viel schlechter."

**Die Beobachtung war richtig, die Erklärung nicht.** Gemessen wurden fünf Ursachen, und
keine davon ist die Vorhersage. Einzelheiten und alle Zahlen in
`docs/stufe1_messwerte.md`, Abschnitt 20.

### Der Befund vorweg: der Taktgeber wandert wirklich

`bb_offline` weist den Versatz Taktgeber/Kick jetzt in 10-s-Fenstern aus – ein Median
über den ganzen Lauf verdeckt genau das, was stört.

| Lied | Kick auf … Schlägen | größter Sprung |
| :-- | --: | --: |
| Silver Cord | 92 % | 11 ms |
| Ginger | 50 % | 29 ms |
| **Creep** | **40 %** | **75 ms** |

**Je seltener die Kick, desto weiter wandert der Taktgeber.** Wo sie fehlt, regelt die
Phase gegen andere Onsets (Hi-Hats, Gitarren, Gesang).

### Ursache 1, die Hauptursache: `uAge` hing am Bildzeitpunkt

Dass der Puls aus dem genauen Schlagzeitpunkt kommen muss statt aus dem Bildzeitpunkt,
stand längst im Code – **aber nur für `beat`**. Die Uniform `uAge` lief weiter über
`lastBeat`, und das setzt `fireBeat` auf `now`, also auf das Bild, in dem der Schlag
auffiel. `uAge` steuert jeden Ring, jeden Warp-Streifen und **den harten Blitz der
Testszene**.

Gemessen in der laufenden Seite über 184 Schläge bei 60 fps: Der Bildzeitpunkt liegt
**−4,2 bis +24,8 ms** hinter dem Rasterzeitpunkt, Median 7,5 ms – und von Schlag zu
Schlag verschieden. Die Wahrnehmungsschwelle für Ton/Bild-Gleichzeitigkeit liegt bei etwa
20 ms. **Es war also kein Driften, sondern ein Zittern mit der Bildrate.** Bei 30 fps
wäre die Spanne doppelt so groß. `uAge` kommt jetzt aus `gBeatT`.

### Ursache 2: der Puls-Versatz stand in der Zeitbasis und hielt sie an

Die Frame-Schleife lautete `while(now+lead>=oscNext&&g++<4){…fireBeat…}`. `leadMs()`
zieht `ac.outputLatency` ab – **gemessen −56 ms**. Die Schleife feuerte also erst, wenn
`oscNext` 56 ms in der Vergangenheit lag; in der WebApp zog `bbApply` es aber 90-mal je
Sekunde knapp vor diese Schwelle zurück. Gemessen am Demo-Beat: **12 statt 62 Schlägen in
30 s** – nur jeder fünfte Schlag, und damit auch **keine Szenenwechsel**.

Behoben durch Trennung: `oscNext` ist reine Zeitbasis und rückt ohne Vorlauf weiter;
`gTick()` berechnet daraus das Raster **mit** Vorlauf und löst `fireBeat` aus. Es gibt
jetzt nur eine Stelle, die Schläge auslöst, und der Vorlauf wirkt genau einmal.

**Welche Ausgabeform betroffen war:** nur die WebApp. `leadMs()` zieht
`ac.outputLatency` ab, aber nur wenn `viaDest` gilt – also wenn der Ton aus der Seite
selbst kommt. Im BeatBridge-Modus kommt er vom System, `viaDest` ist false und der
Vorlauf blieb 0. Die Trennung ist trotzdem richtig: Sobald in der exe-Variante ein
Puls-Versatz von Hand gesetzt wird, hätte derselbe Mechanismus zugeschlagen – bei
positivem Wert hätten Schläge *doppelt* gefeuert, bei negativem gar nicht.

**Ursache 1 dagegen betraf beide Formen.** `uAge` hängt nicht von der Audioquelle ab,
nur von der Bildrate.

> **Merksatz:** Ein Anzeige-Versatz gehört nie in die Zeitbasis. Er gehört dorthin, wo
> die Anzeige entsteht.

### Ursache 3, die WebApp: der Empfangszeitpunkt war nicht die Audiozeit

`waBlock` nahm `performance.now()` beim Empfang der Worklet-Nachricht als Zeitpunkt des
Blocks. Die WebAssembly-Analyse läuft aber im Hauptprogramm, also hinter dem Rendering:
Blockiert ein Bild den Hauptthread, stauen sich zwei bis drei Blöcke und kommen alle mit
demselben Zeitstempel an. Gemessen: Median 3–9 ms, **Maximum 104,5 ms** – ein Fünftel
Schlag, und über `oscNext += e*0.5` sofort in der Phase.

Das Feed-Worklet schickt jetzt die Audiozeit des Blockendes mit
(`currentTime + (i+1)/sampleRate`); `waBlock` datiert den Zustand damit zurück. Dieselbe
Größe, die die exe über den QPC-Zeitstempel des WASAPI-Pakets herausrechnet – **in der
exe war es von Anfang an richtig, in der WebApp fehlte es.** Das ist die Antwort auf
„bei der WebApp noch viel schlechter".

### Ursache 4: der Prüfklick kam aus einer anderen Zeitbasis

`klickPlanen()` plante aus `oscNext`, der Blitz aus `gBeatT`. Solange es eine Zeitbasis
gab, war das dasselbe; mit dem Grafik-Taktgeber wären beide auseinandergelaufen – und der
Abgleich von Ton und Bild hätte Unsinn gemessen, ohne es zu zeigen. Der Klick kommt jetzt
aus derselben Referenz, aber **ohne** Vorlauf: Der Blitz trägt ihn, und genau diesen
Unterschied stellt der Regler ein.

### Ursache 5, erst beim Prüfen gefunden: der Kick-Versatz hängte an der Bildrate

Die erste Fassung fragte `BANDS[0].last` in `gTick` ab, also **im Bildtakt**. Bei
gedrosselter Bildrate liegen die Meldungen dann ausserhalb des Prüfzeitraums und werden
verworfen. Gemessen im Browser-Pane mit gedrosseltem Rendering (Blockalter bis 496 ms):
**13,6 Sekunden ohne eine einzige gewertete Kick** – der Versatz war damit wirkungslos.
Auf einem schwachen Rechner wäre genau das passiert, und zwar unbemerkt.

Jetzt ruft jede Meldestelle `kpllKick(k)` direkt: `bbApply` für exe und WebAssembly, die
Bandprüfung für die ältere JavaScript-Analyse. Nur das Verfallen des Versatzes bleibt im
Bildtakt, weil es ohnehin zeitabhängig ist. **Nachgemessen im selben gedrosselten Zustand:
Fenster voll (16 Kicks), Versatz aktiv, letzte gewertete Kick 255 ms alt.**

> **Merksatz:** Was an einem Ereignis hängt, darf nicht im Bildtakt abgefragt werden. Mit
> 60 fps fällt der Unterschied nicht auf – genau deshalb fällt er beim Nutzer auf.

Dazu gehört ein Mindestabstand von 60 ms zwischen zwei gewerteten Meldungen: Im
BeatBridge-Modus wird `BANDS[0].last` 70-mal je Sekunde als `now - kAge` neu berechnet und
wandert dabei um ein paar Millisekunden. Ohne diesen Abstand hätte der Median über
16 Messungen **einer** Kick gemittelt statt über 16 verschiedene. 60 ms liegen unter der
Sperrzeit der Kick-Erkennung (110 ms), aber weit über dem Laufzeitzittern.

### Der Kick-Versatz: zwei Formen verworfen, bevor eine trug

**Form 1, freilaufender Kick-Takt** (eigene PLL auf die Kicks) – **verworfen.** Am
Testsignal gegen die bekannten Schlagzeiten: Median 8,6 gegen 3,6 ms, Maximum 152 gegen
8 ms. Wo der Haupttakt gut ist, erbt eine eigene PLL nur die Streuung der
Kick-Erkennung und driftet in den Kick-Pausen weg.

**Form 2, Mittelwert der Kick-Versätze** – **verworfen, und zwar deutlich:** bei Creep
stieg der Anteil sichtbar verschobener Schläge von 26 % auf 84 %, bei See You von 17 %
auf 91 %. Der Grund wurde gemessen, nicht geraten – das Histogramm der Kick-Lagen:

| Lied | Kicks auf dem Viertel | Rest |
| :-- | --: | :-- |
| testbeat | 100 % | – |
| Silver Cord | 91 % | – |
| See You | 42 % | Achtel 17 %, Sechzehntel 15 % |
| Ginger | 35 % | **Achtel 56 %** |
| Creep | 34 % | Achtel 31 %, Sechzehntel 16 % |
| Egmont | 25 % | breit verstreut |

Bei echter Musik liegt nur ein Viertel bis die Hälfte der erkannten Kicks auf dem
Viertel. Ein Mittelwert zieht das Raster zwangsläufig zwischen zwei Lagen.

**Form 3, Median über Kicks nahe am Raster** (höchstens `KICK_RASTER` = 0,18 Perioden
daneben, 16 Werte, Nachführung 0,25) – **übernommen.** Der Median hält auch dann, wenn
ein Drittel der Werte Ausreißer sind. Ergebnis: Median bei See You 10,7 → 3,5 ms, bei
Ginger 11,5 → 3,7 ms; sichtbar verschoben bei Creep 26 → 22 %, bei Egmont 32 → 34 %.
**Ein moderater Gewinn, kein Durchbruch** – die große Wanderung fängt er nicht ein, dafür
ist der Median zu träge. Die Hauptwirkung kommt aus den Ursachen 1 bis 3.

### Negatives Ergebnis: die Phasenregelung ist nicht zu schnell

Der naheliegende Verdacht – Faktor 0,35 je Schlag überträgt jede Schwankung der
Vorhersage auf die Phase – ist **widerlegt**. `--phasen` macht ihn verstellbar,
`test\werkzeuge\phasenregelung.py` fährt die Reihe: Jeder trägere Wert ist schlechter, in
beiden Maßen (testbeat gegen Soll 3,6 → 7,0 ms bei 0,08; Creep sichtbar verschoben
26 % → 45 %). **0,35 bleibt**, der Schalter dient nur dem Messen.

### Die Pulsquelle ist jetzt wählbar

Weil sich nur am Material entscheiden lässt, was richtig ist:

| Stellung | Phase kommt von | wofür |
| :-- | :-- | :-- |
| **Kick-Takt** (Standard) | Haupttaktgeber + Median der Kick-Versätze | der Normalfall |
| Vorhersage | nur Haupttaktgeber (Stand vorher) | Vergleich, Material ohne Kick |
| Nur Kick (Flashlight) | reine Reaktion auf die Kick-Meldung | der Wunsch des Nutzers |

**Zu „Nur Kick" gehört eine Einschränkung:** In Kick-Pausen gibt es keinen Puls, und der
Puls-Versatz kann nur noch nach *hinten* verschieben – man kann nicht blitzen, bevor man
die Kick kennt. Deshalb ist es nicht der Standard. Der Prüfklick folgt der Stellung: Er
wird dort bei der Kick-Meldung sofort gespielt und macht hörbar, wie weit die Reaktion
nachläuft.

**Die MIDI-Clock blieb unberührt**, wie vom Nutzer vorgeschlagen. Das ist auch zwingend:
Sie braucht 24 Impulse je Viertel und damit eine durchgehende Zeitbasis; eine Reaktion
kann die nicht liefern.

### „Ton/Bild abgleichen" ist jetzt ein Umschalter

Zweiter Klick stellt Szenenwechsel, Nachleuchten und Prüfklick wieder her und wechselt
die Szene. **Dabei ein Fehler, der erst im Durchprobieren auffiel:** Gemerkt wurde
`klickStand()`, ein *Objekt* – und ein Objekt ist immer truthy, der Prüfklick blieb
deshalb nach dem Beenden an. Jetzt wird `.an` gemerkt.

### Neu zum Messen

| Werkzeug | Zweck |
| :-- | :-- |
| `bb_offline`, Abschnitt „Kick-Versatz an oder aus" | Grafikpuls mit und ohne Versatz, dazu das Histogramm der Kick-Lagen |
| `bb_offline --phasen <f>` | Stärke der Phasenregelung (Standard 0,35) |
| `test\werkzeuge\phasenregelung.py` | die Messreihe darüber |
| `__viz.pulsStand()` | Pulsquelle, Versatz, Alter der Analyseblöcke, Abstand Bild/Raster |
| `__viz.messVergleich(soll, ab, 'pred')` | misst statt des Grafikpulses den Haupttaktgeber |

**Beim Lesen von `messVergleich` den Vorlauf beachten:** `leadMs()` zieht
`ac.outputLatency` ab, der Puls liegt also absichtlich um diesen Betrag hinter der
Dateizeit – der Ton kommt ja ebenso spät aus dem Lautsprecher. Gegen das *Gehörte* ist
das richtig. Die Auswertung weist `vorlaufMs` und
`versatzOhneAusgabeverzoegerungMs` deshalb mit aus. Am Testsignal gemessen: Versatz
−69,5 ms, davon −56 ms Ausgabeverzögerung, bleiben ~14 ms Nachlauf; **keine Drift**.

**Geprüft – und was nicht:** In der **WebApp** (über `http://127.0.0.1`, weil
AudioWorklet in einer `file:`- oder `data:`-Seite nicht läuft) ist alles im Lauf
gemessen: 60 fps, Analyse `WebAssembly`, 21 Schläge in 10 s gegen 20,7 erwartete,
Kick-Versatz eingerastet, `selftest()` 0 Fehler, `pulsTest()` 73 Szenen Median 0,16.
In der **exe-Variante** liefen Server, Verbindung und Analyse (`analyse: BeatBridge`,
Takt eingerastet, Kick-Versatz aktiv, Versatz −0,1 ms), **der Bildlauf aber nicht**: Der
Browser-Pane der Entwicklungsumgebung meldet seinen Tab als `hidden`, und dann pausiert
`requestAnimationFrame`. Der Code-Pfad ist derselbe wie in der WebApp; dass die Schläge
dort ebenso gleichmäßig laufen, ist **nicht nachgemessen** und am echten Rechner
nachzuholen.

**Gebaut:** `BeatBridge.exe` 782 kB, `dist\webapp` 362 kB. Regression unverändert
(Median 3,6 ms, Kick 100/100, Snare 100/94, Hi-Hat 99/93, Abschnitte 5 erkannt).

## Selbsteichung und die Driftfrage (5.12.2026)

Der Nutzer wies darauf hin, dass alle bisherigen Messungen auf **einem** Rechner
entstanden, und fragte nach einer Eichung vor jedem Start – dazu, ob der Puls mit der
Zeit gegen den Beat **driftet**.

### Driftet der Puls? Nein – und der erste Messversuch log

Die erste Messung lief gegen das Testsignal und meldete **48 ms Drift je Minute**. Das
war ein Artefakt: Das Testsignal hat **Kick-Pausen**, in denen die Phase wegwandert und
danach wieder einrastet. Eine Ausgleichsgerade über diese Schwankung zeigt eine Steigung,
die es gar nicht gibt. Der Verlauf macht es deutlich:

| Zeitfenster | mittlerer Versatz |
| :-- | --: |
| 0–10 s | −6,3 ms |
| 10–20 s | −44,4 ms |
| 20–30 s | −64,5 ms |
| 30–40 s | **−4,6 ms** |
| 40–50 s | **−2,1 ms** |

Der Versatz wandert weg **und kommt zurück**. Genau das soll der Taktgeber tun: Er regelt
bei jedem Schlag nach.

Sauber beantworten lässt sich die Frage nur mit einem Signal **ohne** Pausen – und genau
das ist das Eichsignal:

| Dauer | Impulse | Nachlauf | Streuung |
| --: | --: | --: | --: |
| 14 s | 28 | 2,3 ms | 13,1 ms |
| **70 s** | **140** | **2,2 ms** | **10,2 ms** |

Fünfmal so lang, derselbe Nachlauf, und die Streuung sinkt sogar (mehr Messwerte).
**Keine Drift.** `eichErgebnis()` weist seit dieser Messung zusätzlich die Steigung in ms
je Minute und den Vergleich der beiden Lauf-Hälften aus, damit die Frage künftig ohne
Nachrechnen beantwortet ist.

### Die Eichung

`__viz.eichen(sekunden, bpm)` braucht keine Datei: Die Seite erzeugt selbst ein
Eichsignal – Impulse aus Tiefton-Sweep plus kurzem Rauschklick, in bekanntem Takt – und
schaut nach, wann die **Kick-Erkennung** sie meldet. Die Soll-Zeitpunkte sind bekannt,
weil die Seite sie selbst gesetzt hat. Gewertet wird der Median, nicht der Mittelwert:
Ein einzelner verpasster Impuls soll das Ergebnis nicht kippen.

Reiner Sinus taugt dafür nicht – die Anschlagsfunktion wertet breitbandige Transienten,
und genau die soll sie sehen.

**Was die Eichung misst, und was nicht:**

| | |
| :-- | :-- |
| gemessen | Ton erzeugt → (im exe-Modus: Ausgabe → Lautsprecher → Loopback) → Analyse → Taktgeber → Puls. Genau dieser Teil hängt vom System ab: Puffergrößen, Abtastrate, Treiber, Last. |
| **nicht** gemessen | Die **Bildausgabe** (Browser-Compositing, Monitor). Ein Programm kann von innen nicht wissen, wann sein Bild wirklich leuchtet. |

Deshalb wird der Vorschlag **nicht stillschweigend übernommen**: Der Knopf „Puls eichen"
zeigt Nachlauf, Streuung und einen Vorschlag, übernehmen tut ihn der Nutzer per Klick.
Ein Wert, den man nicht nachvollziehen kann, wäre schlimmer als ein Regler.

### Ton gegen Bild abgleichen – die Größe, die keine Messung liefert

Vorschlag des Nutzers (5.12.2026): eine Testszene mit eindeutigem Leuchten, per Hand
getriggert, „um so zu erfahren, wie der Versatz zwischen ausgelöstem und sichtbarem Puls
ist".

Der Gedanke trifft genau die Lücke – die Bildausgabe ist von innen nicht messbar. Die
**Handauslösung** ist dabei aber der schwächere Teil, und deshalb anders umgesetzt:

* **Taste → Blitz allein ergibt keine Zahl.** Eine selbst ausgelöste Verzögerung unter
  etwa 100 ms kann niemand beziffern, und die Eingabelatenz des Browsers kommt obendrauf.
* **Gleichzeitigkeit von Ton und Bild** beurteilt dasselbe Wahrnehmungssystem dagegen auf
  rund 20 ms genau – darauf beruht jeder Audio-Video-Sync-Test. Dafür braucht es keinen
  Tastendruck, sondern einen festen Takt, auf den man sich einschwingen kann.

Deshalb: **Knopf „Ton/Bild abgleichen"**. Er schaltet in einem Zug die Testszene
`Taktpruefung`, den Prüfklick und das Nachleuchten aus, und hält den Szenenwechsel an.
Blitz und Klick liegen dann auf demselben vorhergesagten Schlag; der Regler
„Puls-Versatz" wird geschoben, bis beides zusammenfällt.

Die Szene ist bewusst karg: schwarzer Grund, eine scharf berandete weiße Scheibe, 45 ms
Blitz **ohne Ausklingen**, dazu ein Zählbalken für die vier Viertel. Ein weicher Puls oder
Nachleuchten würde den Zeitpunkt verwischen, und auf den kommt es hier an. Sie steht in
`NUR_WERKZEUG` und taucht deshalb **nie im Zufallswechsel** auf – sie ist ein Werkzeug,
kein Bild.

**Geprüft** mit `pulsTest` (bildratenunabhängig, feste Uniform-Werte): Taktreaktion
0,155, Bandreaktion **0**, Taktanteil **1,0**. Die Szene reagiert also ausschließlich auf
den Schlag. Die 0,155 sind dabei das Maximum für diese Geometrie – die Scheibe bedeckt
rund 14 % der Bildfläche und schaltet voll von Schwarz auf Weiß.

Im Testbrowser sah die Scheibe **dauernd** weiß aus. Das ist ein Artefakt der 2 Bilder je
Sekunde: Bei 500 ms Bildabstand und 485 ms Schlagdauer ist in jedem Bild ein Schlag
fällig, `uAge` also nahe null. Bei 60 fps ist der Blitz in rund 9 % der Bilder an.

**Damit ist die Werkzeugkette vollständig:**

| Frage | Werkzeug | Wer misst |
| :-- | :-- | :-- |
| Sitzt der erkannte Schlag richtig? | `bb_offline` gegen `*.truth.txt` | Rechner |
| Wie weit läuft die Analyse nach? | Knopf „Puls eichen" | Rechner |
| Pulsiert jede Szene auf dem Schlag? | `__viz.pulsTest()` | Rechner |
| Driftet der Puls? | langer Eichlauf | Rechner |
| **Wann leuchtet das Bild wirklich?** | **Knopf „Ton/Bild abgleichen"** | **Auge und Ohr** |
| Wandert der Takt gegen die Musik? | `bb_offline`, Verlauf in 10-s-Fenstern | Rechner |
| Sitzt der Puls auf dem Raster, nicht auf dem Bild? | `__viz.pulsStand()`, Feld `bildAbstandZumRasterMs` | Rechner |
| **Wie groß ist der Versatz Ton/Bild, und wie stark schwankt er?** | **die fünf Nonius-Scheiben der Taktpruefung** | **Auge und Ohr, mit Skala** |
| Ruckelt die Bildausgabe? | `__viz.pulsStand().bildrate` (Spanne, nicht Mittel) | Rechner |
| Sitzen Prüfklick und Grafikschlag auf demselben Raster? | `__viz.rasterVergleich()` | Rechner |

### Zwei Hinweise des Nutzers, eingearbeitet

> „Natürlich sollte man die eigentliche Audioanwendung erst nach der Eichung öffnen."

Richtig, und zwingend: Während der Eichung darf kein anderer Ton laufen, sonst zählt die
Analyse fremde Anschläge mit. Der Knopf fragt das vorher ab, statt es hinterher zu
erklären.

> „Beim Umschalten der Funktionen (Tonarterkennung etc.) muss wahrscheinlich auch eine
> neue Eichung erfolgen, oder?"

**Gemessen: nein.**

| | Tonart an | Tonart aus |
| :-- | --: | --: |
| Nachlauf | 2,3 ms | 2,3 ms |
| Streuung | 13,1 ms | 13,9 ms |

Der Grund ist auch erklärbar: Die Zeitstempel der Analyse kommen aus der **Samplezahl**
(`fr.endSample / sr_`), nicht aus der Rechenzeit. Mehr oder weniger Last verschiebt sie
nicht – erst wenn die Last so hoch würde, dass Audio-Blöcke verloren gehen, und dann
hätte man ein anderes Problem.

### Beide Ausgabeformen

Die Eichung steckt in der Seite und wirkt deshalb in **beiden** Formen. Ein Unterschied
ist zu kennen:

* **WebApp**: Der Testton geht direkt in den Analyser des eigenen Graphen. Gemessen wird
  die reine Analysekette – auf diesem Rechner 2,2 ms.
* **Exe**: Der Ton muss erst über die Audioausgabe und den WASAPI-Loopback zurück. Die
  Eichung erfasst dort also zusätzlich den Ausgabepuffer – das ist gewollt, denn genau
  diese Strecke liegt zwischen „gehört" und „gesehen".

**Gebaut:** `BeatBridge.exe` 766 kB, `dist\webapp` 346 kB.

## Puls selbst beurteilen, Rechenzeit sparen (5.12.2026)

### Warum die Latenz nicht von aussen zu beurteilen ist

Der Nutzer fragte, ob sich **aus Bild und Musik** beurteilen lasse, wie gut der Puls sitzt
und wieviel Latenz er hat. Das geht auf diesem Weg nicht, und zwar aus drei Gründen:
Screenshots enthalten keinen Ton, es gibt keine gemeinsame Zeitachse zwischen Bild und
Musik, und der Browser-Pane der Entwicklungsumgebung rendert mit rund 2 Bildern je
Sekunde – bei 484 ms Schlagdauer ist ein Bild länger als ein halber Schlag.

Wichtiger ist aber ein Blick auf die Kette selbst:

```
Lautsprecher ← System ← WASAPI-Loopback → Analyse → Vorhersage → WebSocket → Bild
```

**Der Puls kommt aus einer Vorhersage, nicht aus einer Reaktion.** Der Taktgeber sagt den
nächsten Schlag voraus; die Analyse-Latenz verschiebt deshalb nicht den Puls, sondern nur,
wie schnell eine Tempoänderung ankommt. Die exe bildet die Audiozeit zudem über den
**QPC-Zeitstempel des WASAPI-Pakets** auf die Wanduhr ab, der Loopback-Puffer ist also
herausgerechnet, und die Seite gleicht die WebSocket-Laufzeit über das Minimum der letzten
0,7 s ab.

Was bleibt, ist die **Bildausgabe** – Browser-Compositing und Monitor, zusammen typisch
20–50 ms. Die ist von innen prinzipiell nicht messbar: Das Programm weiss nicht, wann sein
Bild wirklich leuchtet. Genau dafür gibt es den Regler „Puls-Versatz". Wer sie wirklich
messen will, braucht eine Kamera, die Bildschirm und Lautsprecher zugleich aufnimmt.

### Prüfklick (Taste `c`)

Statt zu schätzen, macht ein Klick den erkannten Schlag **hörbar**. Er wird auf denselben
vorhergesagten Rasterzeitpunkt gelegt, aus dem auch der Puls der Grafik kommt, und über
die **Web-Audio-Uhr** geplant – nicht per `setTimeout`, das wäre auf 10–20 ms ungenau und
für eine Pulsprüfung unbrauchbar.

Damit sind zwei Fragen zu trennen, die man sonst verwechselt:

| Vergleich | Beantwortet |
| :-- | :-- |
| Klick gegen **Musik** | Stimmt die **Analyse**? Fällt der Klick mit der Kick zusammen, sitzt der erkannte Schlag richtig. |
| Klick gegen **Blitz** | Stimmt der **Puls-Versatz**? Beide entstehen im selben Programm; wandert der Blitz gegen den Klick, ist es die Bildausgabe. |

**Eine Einschränkung, die man kennen muss:** Im BeatBridge-Modus kommt die Musik vom
System, der Klick aus dem Browser. Beide Wege haben verschiedene Ausgabeverzögerungen,
der Klick kann also gegen die Musik versetzt sein, ohne dass die Analyse falsch liegt.
Zum Einstellen des Puls-Versatzes ist trotzdem der Vergleich Klick/Blitz der richtige,
weil beide im Browser entstehen.

Die Taste `c` war mit dem Wechsel zu den 8-Bit-Szenen belegt; der liegt jetzt auf
**Umschalt+C**.

**Zwei Fehler, die erst der Nutzer bemerkte** – beide waren ohne Hören nicht zu sehen:

1. **Im BeatBridge-Modus blieb der Klick stumm.** `useBridge()` ruft `ensureAC()` nicht:
   Dort gibt die Seite nie Ton aus, also wird gar kein AudioContext erzeugt.
   `klickPlanen()` stieg deshalb sofort aus (`ac === null`) – ohne ein Wort zu sagen.
   `ensureAC()` lässt sich dafür nicht einfach aufrufen, es ruft `btInit()` mit und würde
   die eigene Analyse starten, obwohl die exe rechnet. Jetzt gibt es `klickAC()`, das nur
   den Ausgabeweg herstellt und weckt. Dazu Rückmeldungen: Die Einblendung sagt, ob der
   Takt noch fehlt oder der Browser den Ton sperrt.
2. **Jeder Schlag wurde doppelt geplant.** Der Schutz war `t > KLICK.bis` – zu schwach,
   weil die Phasenregelung `oscNext` ständig um ein paar Millisekunden verschiebt und
   derselbe Schlag dann erneut durchkam. Gemessen: 16 Klicks in 5 s statt der erwarteten
   10, zu hören als Flattern. Jetzt ist eine halbe Periode Mindestabstand gefordert.
   Nachgemessen: **2,08 Klicks je Sekunde gegen erwartete 2,06** – genau einer je Schlag.

### Puls gegen bekannte Kickzeiten (Idee des Nutzers)

> „Wäre es nicht eine Idee, die erkannten Kickimpulse als Zeitstempel rauszuschreiben und
> auch dies für den Puls der Szenen zu tun und diese Daten dann zu vergleichen? Die
> Kickzeiten kann man ja auch aus einer bekannten wav ganz genau nehmen."

Genau richtig – und die halbe Arbeit war schon da: `predLog` zeichnet jeden
vorhergesagten Schlag in der Audio-Uhr auf (`ac.currentTime`). Was fehlte, ist der Bezug
zur Position **in der Datei**. Deshalb spielt `__viz.messLauf(url, sekunden)` die Datei
über einen **AudioBufferSourceNode** ab und nicht über ein `<audio>`-Element: Bei einem
Buffer ist die Startzeit auf die Millisekunde bekannt, bei einem Medienelement nur
ungefähr. Von da an gilt `Dateizeit = ac.currentTime − t0`.

`__viz.messVergleich(soll, ab)` hält die Puls-Zeitpunkte gegen die Soll-Kickzeiten aus
der Begleitdatei. Werkzeug zum Bereitstellen der Dateien: `test\werkzeuge\pulsversatz.py`
(die Seite darf keine lokale Datei ohne Nutzergeste öffnen, die exe liefert aber alles
aus, was neben ihr liegt).

**Gemessen** (Testsignal, 50 s, Seite aus der exe – also die ältere JavaScript-Analyse,
nicht die exe selbst und nicht WebAssembly):

| | Wert |
| :-- | --: |
| gewertete Schläge | 35 |
| Schläge ohne Kick (ausgenommen) | 23 |
| **Median der Abweichung** | **7,0 ms** |
| 90 % | 102,5 ms |
| Maximum | 119,9 ms |
| mittlerer Versatz | −29,8 ms (Puls läuft nach) |

**Zwei Fehler der Auswertung, die unterwegs auffielen:**

* Der erste Lauf lieferte **keinen einzigen** Zeitpunkt. `messLauf` benutzte `klickAC()`
  statt `ensureAC()` – ohne `btInit()` startet die eigene Analyse nie, und ohne Takt gibt
  es keine Vorhersage. Im BeatBridge-Modus fällt das nicht auf, weil dort die exe rechnet.
* Der zweite Lauf meldete **90 % bei 1443 ms**. Das Testsignal hat Kick-Pausen; dort läuft
  der Taktgeber weiter (Schwungrad), und die nächste echte Kick ist Sekunden entfernt.
  `bb_offline` filtert solche Schläge seit jeher heraus – `messVergleich` tut es jetzt
  auch (nur Schläge mit einer Kick näher als 120 ms).

**Was die Zahlen sagen und was nicht:** Der Median von 7 ms heißt, dass der Puls im
Normalfall eng am Schlag sitzt. Die 90-%-Marke von 102 ms stammt aus den Passagen um die
Kick-Pausen herum, wo die Phase neu einrasten muss. Der mittlere Versatz von −30 ms ist
ein **systematischer Nachlauf** der JavaScript-Analyse; die exe liegt hier besser
(`bb_offline`: Median 3,6 ms gegen dieselben Soll-Zeiten). Die **Bildausgabe** steckt in
keiner dieser Zahlen – sie ist von innen nicht messbar und bleibt Sache des Reglers
„Puls-Versatz".

**Noch offen:** Derselbe Lauf mit der WebAssembly-Analyse (`dist\webapp`) und ein
Vergleich der drei Wege – exe, WebAssembly, JavaScript – Zahl für Zahl. Damit wäre auch
der alte offene Punkt aus dem Abschnitt „Zwei Ausgabeformen" erledigt.


### Tonarterkennung abschaltbar

Wunsch des Nutzers: Schalter, um MIDI und Tonart zu unterbinden, „um möglichst viel
Performance rauszuholen, wenn man kein Midi Gerät parallel betreiben will".

Von den drei Teilen ist die **Tonart mit Abstand der teuerste**: FFT über 8192 Werte mit
Schrittweite 4096, Spitzensuche mit parabolischer Interpolation, Obertonprüfung,
Chroma-Mittelung und alle 500 ms die Bewertung aller 24 Tonarten samt Akkordverfolgung.
Clock und Grundton-Ausgabe liessen sich schon abschalten; die Jitter-Statistik der Clock
kostet nur ein paar Additionen je Impuls und entfällt mit der Clock ohnehin.

Abgeschaltet wird **vor** der FFT (`Analyzer::setKeyEnabled`), nicht erst bei der
Auswertung – sonst bliebe der teure Teil stehen. Der Zustand meldet dann `key = -1`, die
Anzeige steht auf „–" und die Grundton-Ausgabe an den Deluge schweigt.

| Weg | Wie |
| :-- | :-- |
| Oberfläche | Haken „Tonarterkennung (kostet Rechenzeit)" neben dem Sparmodus |
| exe | `[analyse] tonart=1` in der INI, Befehl `key 0\|1` über den Befehlskanal |
| WebApp | `_bb_set_key_enabled` am WebAssembly-Modul |

Die ältere JavaScript-Analyse der Seite kennt den Schalter nicht; dort bleibt er
wirkungslos. Im BeatBridge-Modus und in der WebApp wirkt er – geprüft: Anzeige wechselt
zwischen „Tonart: –" und dem erkannten Wert.

**Beide Ausgabeformen neu gebaut**: `BeatBridge.exe` 754 kB, `dist\webapp` 333 kB.

## Puls jeder Szene nachgemessen, Wechsel umgebaut (4./5.12.2026)

Der Nutzer bat, **sicherzustellen, dass wirklich bei allen Szenen der Puls im Takt
erfolgt** – und wies darauf hin, dass sich der Schlag aus dem erkannten Tempo vorhersagen
und laufend nachregeln lässt, damit keine Drift entsteht. Dazu kamen vier Wünsche zum
Szenenwechsel.

### Endlich ein taugliches Maß: zweimal zeichnen

Die zwei früheren Versuche (Abschnitt 19) scheiterten: Vorkommen von `KB` zu zählen sagt
nichts über das Gewicht, und die Messung am laufenden Bild braucht eine Bildrate, die der
Testbrowser nicht liefert. `window.__viz.pulsTest()` geht anders vor und **braucht gar
keine Bildrate**:

> Jede Szene wird in einen 48×48-Offscreen-Puffer gezeichnet – einmal mit „kein Schlag"
> (`uBeat=0`, `uKick=0`, `uAge=0,45`), einmal mit „Schlag" (`uBeat=1`, `uKick=1`,
> `uAge=0`). Alle übrigen Größen bleiben gleich, es wirkt also nur der Takt. Gemessen wird
> die mittlere Bilddifferenz. Ein dritter Durchgang hebt stattdessen die Frequenzbänder an;
> der Vergleich sagt, worauf eine Szene wirklich antwortet.

Das deckt **alle** Familien ab: 28 Spezialszenen, 26 Epochen und Stichproben aus
2D-Baukasten, 3D und Evolution.

### Befund: es pulsiert überall, aber zwanzigfach verschieden

**Keine einzige Szene hatte Takt = 0** – die Frage „pulsiert jede Szene?" ist also mit Ja
zu beantworten. Die Stärke schwankte aber zwischen 0,019 und 0,43:

| | vorher | jetzt |
| :-- | --: | --: |
| schwächste Szene | 0,019 | **0,041** |
| Median über alle | 0,091 | **0,13–0,15** |
| Szenen unter 0,06 | 18 | **1–4** |

(Die Spanne kommt daher, dass die Baukasten-Stichproben je Lauf neu gewürfelt werden.)

**Zwei Ursachen, und die erste war eine Lücke in der gemeinsamen Hülle:** `MAIN` hob bei
**Hi-Hat und Snare** an – `c.rgb*(1.+.10*HT+.06*SN)` – aber ausgerechnet **der Takt
fehlte**. Jede Szene, die nicht selbst kräftig auf `KB` reagierte, pulsierte deshalb kaum
auf dem Schlag; neun der 26 Epochen-Stile lagen unter 0,06. Jetzt kommt `+.13*KB` dazu
und ein leichtes Heranholen des Bildes (`p*=1.-.030*KB`). Das wirkt **geometrisch**
gerade dort am stärksten, wo dünne Linien gezeichnet werden.

**Zweitens: Vektorszenen ändern wenige Pixel.** Sechs der sieben schwächsten waren die
neuen Vektorzitate – dünne Linien werden heller, aber das Bild ändert sich kaum. Dort
wirkt die **Linienbreite**, und das ist auch optisch richtig: Auf einem Vektormonitor
wurde ein heller Strahl nicht nur heller, sondern breiter, weil der Leuchtstoff
überstrahlte. Battlezone kam so von 0,020 auf 0,061, Jagdcockpit von 0,037 auf 0,083.

### Zur Drift: der Taktgeber regelt bereits nach

Der Puls kommt nicht aus einem freien Zähler, sondern aus dem vorhergesagten
Rasterzeitpunkt `lastBeatT` des Taktgebers, und der wird bei **jedem** Schlag gegen die
Analyse nachgeregelt (PLL, Abschnitt „Taktgeber"). Dass dabei keine Drift entsteht, ist
gemessen: Die Abweichung der vorhergesagten Schläge von den echten liegt am Testsignal
über 111 Schläge bei **Median 3,6 ms, 90 % 5,6 ms, Maximum 7,6 ms**. Ohne Takterkennung
läuft der Taktgeber im letzten Tempo weiter (Schwungrad) und rastet erst nach 60 inaktiven
Vorhersagen aus.

### Vier Wünsche zum Szenenwechsel

Gemessen wurde zuerst mit `window.__viz.wechselInfo()`, das alle Bedingungen auf einmal
zeigt. Der Mechanismus lief (alle Arten vorbereitet, 28 von 28 Spezialszenen übersetzt) –
der Wechsel hing an den Bedingungen, nicht an einem Fehler.

| Wunsch | Umsetzung |
| :-- | :-- |
| Szenen dürfen länger stehen | `MIN_HOLD` 16 → **48** Schläge; mit den 24 Schlägen Morph sind das 72 Schläge ≈ 35 s Mindestdauer. `MAX_WAIT` 180 → 240 s. |
| Wechsel bei deutlichen Intensitätswechseln | Ein erkannter Abschnittswechsel zählte nur **2,5 s** – fiel er in die Mindeststandzeit, war er verfallen. Jetzt bleibt er bis zu 45 s vorgemerkt und greift, sobald die Szene lange genug stand. |
| Sphärische Szenen zu sphärischen Klängen | Neu: `SZENEN_ART` gibt jeder Spezialszene drei Werte – braucht Bass, braucht Höhen, ruhig bis perkussiv. `szenePasst()` vergleicht sie mit dem laufenden Klangprofil (`profRatios()`, Mittel über ca. 40 s) und gewichtet die Auswahl. |
| Alle Szenen kommen irgendwann dran | Das Gewicht der Spezialszenen stand auf 7 von rund 100 – richtig für 14 Szenen, bei 28 hätte jede nur alle paar Stunden eine Chance gehabt. Jetzt **24**. Die Klangpassung wirkt dabei nur als Gewicht innerhalb der noch nicht gezeigten Szenen (`specLeft`), nie als Ausschluss: Der Satz läuft weiterhin vollständig durch, bevor sich eine wiederholt – auch über Sitzungen hinweg. |

### Nebenbei: Signalfarben der Zitate

`uHue` verschob den Farbton aller Szenen – bei **Battlezone** bis ins Blaue, obwohl das
Spiel ikonisch grün war, und beim **Nukage** der Doom-Halle ebenso. Bei einem Zitat ist
die Signalfarbe Teil der Wiedererkennung; dort wandert der Farbton jetzt nur noch leicht
um den richtigen Wert herum.

### Geprüft

`window.__viz.selftest()` übersetzt alle 28 Spezialszenen plus Baukästen, 3D, Epochen und
Evolution fehlerfrei. `pulsTest()` misst 66–78 Szenen ohne Fehler. Die Analyse ist
unberührt (Testsignal: Schlagabweichung Median 3,6 ms, Kick 100/100, Snare 100/94).
**Beide Ausgabeformen neu gebaut**: `BeatBridge.exe` 748 kB, `dist\webapp` 330 kB.

## Retrospiel-Szenen (4.12.2026)

Der Nutzer wünschte „Retro Weltraumflug mit Warp", nannte als Vorbilder **Wing Commander,
Elite und Privateer**, und bat danach um **Doom-Level** und „weitere bekannte Retrospiele,
die man szenisch zitieren kann". Daraus sind **14 neue Spezialszenen** geworden; `MODES`
wächst damit von 14 auf 28.

| Vorspann | Szenen | Verfahren |
| :-- | :-- | :-- |
| `RAUM_PRE` | Vektorraum, Autopilot, Jagdcockpit, Asteroidenfeld, Drahtplanet | Vektorgrafik: Abstand Punkt–Segment, perspektivische Projektion |
| `DOOM_PRE` | Doom-Korridor, Nukage-Halle, Hoellentor | **Raycasting mit DDA** durch ein Zellengitter, wie die Vorlage |
| `ARC_PRE` | Tempest, Raketenabwehr, Asteroids, Battlezone, Rennstrecke, Lichtspuren | Vektorglut (`aglow`) für den Röhrenmonitor-Look |

Die drei Vorspänne stehen **nicht** im gemeinsamen `HEAD`: Dort würden sie bei allen rund
70 Szenenfamilien mitübersetzt, obwohl nur diese 14 sie brauchen.

### Was jeweils nachgebaut ist

* **Vektorraum** (Elite, 1984) – die Coriolis-Station als Oktaeder mit Docking-Slot,
  Sterne, Radar-Ellipse mit Blips. Sechs Ecken, zwölf Kanten: genau so sparsam war das
  Vorbild auf dem BBC Micro.
* **Autopilot** (Privateer) – Sternenstreifen. Jeder Stern hat eine feste Winkellage und
  läuft in der Tiefe nach vorn; sein Bildradius geht mit 1/z, deshalb wird er nach außen
  schnell und lang. Die Streifenlänge zeigt die Geschwindigkeit.
* **Jagdcockpit** (Wing Commander, 1990) – Rahmen, Fadenkreuz, Zielmarkierung um ein
  Schiff, Instrumentenbalken. Der linke Balken zeigt den Schlag, der rechte den Pegel.
* **Asteroidenfeld** (Privateer) – Brocken mit eingedelltem Rand und Kratern.
* **Drahtplanet** (Elite) – Kugel aus Längen- und Breitenkreisen, **analytisch** gelöst
  (Strahl-Kugel-Schnitt), nicht per Raymarching; Terminator aus dem Skalarprodukt.
* **Doom-Korridor / Nukage-Halle / Hoellentor** (1993) – echtes Raycasting: Für jede
  Bildspalte läuft ein DDA durch das Zellengitter, die Wandhöhe geht mit 1/Entfernung.
  Dazu die Eigenheiten der Vorlage: Wandpaneele mit Nieten, **„fake contrast"**
  (Nord-Süd-Wände dunkler, ganz ohne Lichtrechnung) und **Lichtstufen** statt stufenlosem
  Abdunkeln.
* **Tempest** (1981) – Vektorröhre. Die Querringe sind **Polygonzüge** zwischen den
  Speichen, keine Kreise: Das macht den kantigen Vektorlook aus.
* **Raketenabwehr** (Missile Command, 1980) – Explosionskuppeln. Von allen Arcade-Spielen
  passt dieses am besten zu einer Bassdrum, weil das Aufploppen auf dem Schlag sitzt.
* **Asteroids** (1979), **Battlezone** (1980) – weiße bzw. grüne Vektorpolygone.
* **Rennstrecke** (Outrun, 1986) – Pseudo-3D: keine Geometrie, sondern Querstreifen,
  deren Breite und Versatz **pro Bildzeile** aus einer Kurvenformel kommen.
* **Lichtspuren** (Tron, 1982) – rechtwinklige Spuren auf dem Gitter.

Alle 14 pulsieren über `KB` (= `uBeat*uPunch`), also auf dem vorhergesagten Schlag – die
Lehre aus Abschnitt 19 der Messwerte. Der Taktanteil der Spezialszenen steigt dadurch von
0,54 auf 0,66.

### Fünf Fehler, und zwei davon sind die wichtigeren

1. **Die Szenen landeten in der falschen Liste.** Die Einfügestelle wurde als „letztes
   `];` vor `const specials=`" gesucht – das ist aber das Ende von `SH3` (3D-Shader), nicht
   von `MODES`. SH3-Einträge haben die Felder `{n,s}`, Spezialszenen `{name,src}`. Jetzt
   wird das **erste** `];` **nach** `const MODES=[` genommen, und das Skript prüft
   anschließend nach, dass jeder Name wirklich im MODES-Block steht.
2. **Berechnete Array-Indizes sind in GLSL ES 1.00 verboten** („Index expression can only
   contain const or loop symbols"). `s[a]` mit berechnetem `a` übersetzt nicht; erlaubt
   sind nur Konstanten und Schleifenzähler. Die zwölf Kanten des Oktaeders stehen deshalb
   einzeln da.
3. **Der eingebaute Selbsttest prüfte die Spezialszenen gar nicht.** Er meldete „0 Fehler",
   während „Vektorraum" nicht übersetzte – er deckte Baukästen, 3D-Familien, Epochen und
   Evolution ab, aber nicht `MODES`. **Ein Prüfwerkzeug, das falsche Sicherheit gibt, ist
   schlimmer als keines.** Die Lücke ist geschlossen: `window.__viz.selftest()` übersetzt
   jetzt auch jede Spezialszene.
4. **`showSpecial()` tat stumm nichts**, solange eine Szene noch nicht übersetzt war. Die
   Spezialszenen werden faul übersetzt (ein Hintergrund-Vorbereiter holt sie nach und
   nach); wer gleich nach dem Start eine Zifferntaste drückte, traf auf `prog === undefined`
   und es passierte nichts. Jetzt wird bei Bedarf sofort übersetzt.
5. **Die Rennstrecke rechnete die Kurve falsch.** Die Straßenmitte wurde als Weltkoordinate
   mit 1/z ins Bild projiziert; bei den unteren Bildzeilen ist z klein, 1/z also groß – die
   Mitte wanderte auf Werte bis ±16 und die Straße lag außerhalb des Bildes. Sichtbar blieb
   nur ein Strich am Horizont. Jetzt wird pro Bildzeile gerechnet, wie Outrun es tat.

### Zwei Nachbesserungen nach dem Ansehen

Beide fielen erst im Bild auf, nicht im Code:

* **Asteroidenfeld:** Die Brocken sahen aus wie glatte rosa Murmeln. Die Randeindellung
  betrug nur 8 % (`.82+.20*fbm`, und fbm pendelt um 0,5), und auf der Fläche gab es keine
  Struktur – ohne Krater sieht jede beleuchtete Kugel nach Billard aus. Jetzt 62–114 %
  Eindellung, Krater aus zwei fbm-Lagen, entsättigte Felsfarbe. Beim ersten Anlauf wurden
  sie dabei zu dunkel (`li*li` allein); ein Anteil Streulicht hält die Schattenseite lesbar.
* **Autopilot:** Die Streifen waren so breit, dass das Bild nach Funkenrad aussah. Ursache
  war die weiche Winkelbegrenzung (`exp(-da*da*9)`) zusammen mit starkem Nachleuchten –
  jetzt `*55`, mehr Sektoren, weniger Trail.

### Geprüft

`window.__viz.selftest()` übersetzt alle 28 Spezialszenen fehlerfrei (plus Baukästen, 3D,
Epochen, Evolution). **Im Bild angesehen wurden acht:** Vektorraum, Autopilot, Jagdcockpit,
Asteroidenfeld, Drahtplanet, Doom-Korridor, Tempest, Rennstrecke. Die übrigen sechs
(Nukage-Halle, Hoellentor, Raketenabwehr, Asteroids, Battlezone, Lichtspuren) sind **nur
auf Übersetzbarkeit geprüft** – der Browser-Pane der Entwicklungsumgebung rendert mit rund
2 Bildern je Sekunde, und jeder Szenenwechsel braucht dort über 30 s, bis der Fluss-Morph
durch ist.

## Illusionsszenen und Spiralen (1.12.2026)

Der Nutzer hat 64 Bilder in `illusionsBilder\` gelegt – Wahrnehmungstäuschungen im Stil
von Akiyoshi Kitaoka („Rotating Snakes", Ouchi, Café Wall, Bulge) – und darum gebeten,
sie als **pulsierende** Varianten umzusetzen, dazu „bunte hypnotische Spiralen, die
ansaugen".

**Die Bilder werden nicht eingebettet.** Zwei Gründe, und der zweite ist der wichtigere:

1. Sie sind urheberrechtlich geschützt, und `BeatBridge.exe` wird weitergegeben.
2. Ein fertiges JPEG kann nicht zum Takt pulsieren. Nur ein gerechnetes Muster kann das.

Nachgebaut sind deshalb die **Wirkprinzipien**. Sieben neue Einträge in `MODES`
(`web/beat-visualizer.html`):

| Szene | Prinzip |
| :-- | :-- |
| Schlangenraeder | Peripheral Drift: Ringe aus Segmenten mit der Helligkeitsfolge schwarz–dunkel–weiß–hell. Die **asymmetrische Rampe** erzeugt die Scheinbewegung; benachbarte Ringe spiegeln die Folge und wirken gegenläufig. |
| Sog-Spirale | Logarithmische Spirale: log(r) ist linear, deshalb laufen die Bänder nach innen immer schneller. |
| Sogtunnel | Zentralperspektive über 1/r, Ringe sitzen auf dem Schlag. |
| Doppelwirbel | Zwei gegenläufige Spiralen, deren Moiré stärker zieht als jede einzelne. |
| Cafe-Wand | Versetzte Kachelreihen mit grauer Fuge; exakt waagerecht, wirkt geneigt. |
| Ouchi-Beben | Orthogonale Kachelrichtung in Figur und Grund, die Scheibe löst sich vom Hintergrund. |
| Funkelgitter | Scintillating Grid: helle Scheiben an den Kreuzungen, die peripher schwarz blinken. |

**Zwei Fehler, die beim Bauen auffielen und wichtig sind, falls weitere dazukommen:**

* Die Drehrichtung der Schlangenräder steckt **nicht** in einer Bewegung, sondern in der
  Reihenfolge der Helligkeitsstufen. Der erste Entwurf drehte die Drift um – wirkungslos.
* Die beiden Farbstufen müssen **verschieden hell** sein (im Vorbild Blau dunkel, Gelb
  hell). Mit gleicher Helligkeit bleiben nur Farbkontraste und die Illusion verschwindet.
  Außerdem müssen die Segmente etwa quadratisch sein (Bogenlänge ≈ Ringdicke), sonst wird
  das Rad zum Speichenrad.

Geprüft mit `test\werkzeuge\shaderpruefung.py`: Das Skript zieht HEAD, MAIN und alle
Szenen aus der Seite und übersetzt jeden Shader einzeln im Browser. Zusätzlich meldet
`window.__viz.selftest()` in der Seite alle Übersetzungsfehler – beides war am Ende leer.

**Nebenbei behoben:** Die Ziffern 1–9 wählen die Spezialszenen. Dort stand ein
String-Vergleich `k<=String(MODES.length)`; ab zehn Szenen waren die höheren über die
Tastatur nicht mehr erreichbar. Jetzt schaltet zusätzlich die Taste `i` der Reihe nach
durch alle Spezialszenen.

## Zwei Ausgabeformen (2.12.2026)

Auf Wunsch des Nutzers ist das Projekt in zwei Auslieferungen geteilt. **Beide benutzen
dieselbe Analyse** – die liegt weiterhin nur einmal vor, in `src/dsp/`.

| Ausgabeform | Datei | Analyse | MIDI-Clock |
| :-- | :-- | :-- | :-- |
| **Vollständige WebApp** | `dist\webapp\beat-visualizer.html` (276 kB) | eingebettet als WebAssembly | nur Web MIDI aus dem Browser |
| **Exe mit WebApp** | `build\BeatBridge.exe` (688 kB) | in der exe, über WebSocket an die Seite | eigener Echtzeit-Thread, MMCSS „Pro Audio" |

### Warum WebAssembly und nicht eine zweite Fassung in JavaScript

Die Seite hatte eine eigene, in JavaScript nachgebaute Analyse. Sie war der exe zuletzt um
das Tonartprofil, das Akkorddauer-Kriterium, die Führungsdauer in der Sicherheitsformel
und drei Takt-Parameter hinterher – **ohne dass es jemandem auffiel**, weil im
BeatBridge-Modus ohnehin die exe rechnet. Genau deshalb wurde nicht nachgebaut, sondern
übersetzt: `src/dsp/` ist reines C++17 ohne Plattformabhängigkeit (2343 Zeilen) und
lässt sich unverändert nach WebAssembly übersetzen. Jede künftige Verbesserung wirkt
damit in beiden Formen zugleich.

### Bauen

```powershell
.uild_wasm.ps1     # src\dsp -> build\wasmbdsp.js (90 kB, WASM als Base64 darin)
.uild_webapp.ps1   # setzt das Modul in die Seite -> dist\webapp\ (276 kB)
.uild.ps1          # exe mit der Seite OHNE Modul (dort rechnet die exe)
```

Emscripten wird unter `%LOCALAPPDATA%\emsdk` erwartet:

```powershell
git clone --depth 1 https://github.com/emscripten-core/emsdk.git "$env:LOCALAPPDATA\emsdk"
cd "$env:LOCALAPPDATA\emsdk"; .\emsdk install latest; .\emsdk activate latest
```

### Vier Stolpersteine, die Zeit gekostet haben

1. **`em++`, nicht `emcc`.** `emcc` behandelt den Link-Schritt als C und lässt die
   C++-Standardbibliothek weg; der Linker meldet dann fehlende `operator new`/`delete`,
   `__cxa_throw` und vtables, obwohl jede Datei einzeln fehlerfrei übersetzt.
2. **Export-Listen kommagetrennt**, nicht in der Klammer-Schreibweise der Dokumentation:
   Die Anführungszeichen überleben den Weg durch PowerShell und cmd nicht.
3. **`EMSDK_QUIET=1`**, sonst macht PowerShell aus dem Hinweis von `emsdk_env.bat` auf
   stderr einen Abbruch (NativeCommandError), obwohl nichts fehlgeschlagen ist.
4. **Nicht ins OneDrive-Verzeichnis installieren.** Das SDK ist über ein Gigabyte groß.

### Aufbau der Anbindung

* `src/wasm/bb_wasm.cpp` – schmale C-Schnittstelle: anlegen, Samples einspeisen, Zustand
  als Feld von `double`-Werten abholen, Byte-Spektrum abholen. Kein JSON (70-mal je
  Sekunde unnötig), kein Embind (hält das Modul klein).
* In der Seite reicht ein schlankes Worklet (`bb-feed`) Mono-Blöcke von 512 Samples
  weiter – dieselbe Schrittweite, die die Anschlagsfunktion ohnehin verwendet. Die
  Analyse läuft im Hauptprogramm, weil sie dort keine Echtzeit braucht; der Preis ist ein
  Rückstand von einem Block, rund 11 ms bei 48 kHz.
* Das Ergebnis geht durch `bbApply(st, direkt)` – denselben Weg wie die Daten der exe.
  Mit `direkt` entfällt der Uhrabgleich über die Laufzeit: Im eigenen Prozess gibt es
  keine Netzlaufzeit auszugleichen, der Abgleich würde die Phase nur träge machen.
* **`-fno-exceptions`** ist zulässig, weil die Analyse nichts wirft: Die beiden
  `std::function`-Rückrufe werden in `analyzer.cpp` vor dem Aufruf geprüft.

### Drei Fehler der Anbindung, beim Pruefen gefunden

Alle drei traten erst auf, als die Seite nicht geradlinig bedient wurde – ein Beleg
dafuer, dass ein Durchlauf im Regelfall nicht als Pruefung genuegt.

1. **Ein gescheiterter Anlauf sperrte den besseren Weg dauerhaft aus.** `WA.init` wurde
   gesetzt, bevor der asynchrone Teil begann, und im Fehlerfall nie zurueckgenommen.
   Wer die Bildschirmfreigabe ablehnte und danach das Mikrofon waehlte, bekam still die
   aeltere JavaScript-Analyse. Jetzt sind „laeuft gerade an" (`WA.init`) und „hat nicht
   geklappt" (`WA.aus`) getrennt, und die Abfrage steht in `btInit` **vor** der Pruefung
   auf `BT.init`, damit ein frueh angelaufener alter Pfad den neuen nicht aussperrt.
2. **Ein Quellenwechsel erreichte die WebAssembly-Analyse nicht.** Die Seite verband eine
   neue Quelle nur mit `BT.node`. Sichtbar wurde das daran, dass die Quelle gesetzt war
   und der Modus stimmte, der Takt aber dauerhaft auf „nicht aktiv" stand – die Analyse
   lief ohne Ton. Jetzt wird an beide Knoten verbunden.
3. **Falsche Texte aus dem exe-Modus.** `bbApply` setzte die Quellenanzeige auf
   „BeatBridge.exe (Systemton, Loopback)", obwohl der Demo-Beat lief, und `bbStatus`
   schrieb Geraet, Abtastrate und MIDI-Ausgang der exe („Geraet: – · 0 Hz"). Beides gilt
   jetzt nur noch im echten BeatBridge-Modus.

### Android

Die WebApp laeuft in Chrome auf Android – mit **Mikrofon**, **Audiodatei** oder dem
**Demo-Beat**. WebGL, AudioWorklet und WebAssembly sind dort vorhanden; in der Emulation
(375 x 812, Android-Kennung, Touch) liefen Analyse und Bedienung einwandfrei.

**Was dort nicht geht, ist die Freigabe des Systemtons.** Chrome fuer Android stellt
`getDisplayMedia()` gar nicht bereit (geprueft 2.12.2026: Web Features Explorer und
caniuse fuehren Chrome Android als nicht unterstuetzt). Androids eigene
Bildschirmaufnahme steht nur nativen Apps ueber MediaProjection offen, nicht einer Seite
im Browser. Die Seite faengt das ab und nennt die Alternativen:

> Dieser Browser kann den Audioausgang nicht freigeben. Bitte Chrome oder Edge am PC
> verwenden – oder Mikrofon/Datei waehlen.

Fuer einen Visualizer am Handy ist das **Mikrofon** der brauchbare Weg: Es hoert die
Musik ueber die Lautsprecher mit. Die Analyse ist dieselbe; nur die Phase wird um die
Laufzeit des Schalls verschoben (etwa 3 ms je Meter), was der Regler „Puls-Versatz"
ausgleicht.

### Gemessen

Mit dem eingebauten Demo-Beat (124 BPM):

| | alte JavaScript-Analyse | WebAssembly |
| :-- | :-- | :-- |
| Tempo | erkannt | 124 BPM, eingerastet |
| Tonart | e-Moll · **34 %** | e-Moll · **100 %** |
| Modus | `Worklet` | `WebAssembly` |

Die exe-Form verbindet sich unverändert (`mode: BeatBridge`, kein Modul in der Seite).

**Noch offen:** Ein Messaufbau, der der WebApp dieselben Testlieder vorspielt wie
`bb_offline` der exe, um beide Zahl für Zahl zu vergleichen. Bisher ist nur gezeigt, dass
die WebAssembly-Analyse läuft und plausible Werte liefert – nicht, dass sie **identisch**
rechnet. Da beide denselben Quelltext benutzen, ist eine Abweichung nur noch über die
Anbindung möglich (Blockgröße, Abtastrate des Browsers, Mono-Mischung).

## Testen

- **Offline** (Pflicht vor jedem Zusammenführen): WAV-Dateien durch die DSP-Bibliothek schicken und messen:
  - erkannte BPM (Min/Max/Mittel nach dem Einrasten),
  - Abweichung der vorhergesagten Schläge von den echten (Median, 90 %, Maximum) – getrennt für Passagen mit und ohne Kick,
  - Instrumente: Anteil erkannt / davon richtig (Toleranz 35 ms),
  - Abschnitte und Tonart: Zeitpunkte und Wechsel.
  Testsignale per Generator erzeugen (Zeitpunkte bekannt). Zusätzlich echte Musik des Nutzers, sobald er Beispiele liefert.
- **Echtzeit**: MIDI-Jitter protokollieren; Clock mit dem Deluge (Tempoanzeige) prüfen – *erledigt 30.11.2026: gleiche Anzeige, verglichen bei fixierter Clock, weil der Deluge die Impulsabstände mittelt*; Last erzeugen (z. B. Visualizer mit 3D-Szenen) und zeigen, dass die Clock davon unberührt bleibt.

So wird gemessen (beides in `build\`):

```powershell
.\build\bb_gensignal.exe test\testbeat.wav 32 48000      # vierter Wert: Pegel, z. B. 0.06 für leise
.\build\bb_gensignal.exe echt.wav 32 48000 0.55 --echt   # Snare mit Körper, Kick mit Beater-Klick
.\build\bb_offline.exe  test\testbeat.wav                # -v: ausführliche Diagnose
.\build\bb_offline.exe  test\93BPM_G_Dur_Creep.wav --soll 93
```

`bb_offline` liest seit dieser Fassung **auch MP3, M4A, WMA und FLAC** – über die Media
Foundation von Windows, es kommt also kein fremder Code und keine weitere Lizenz ins
Projekt (gelinkt nur im Messwerkzeug, nicht in `BeatBridge.exe`). Schalter:

| Schalter | Wirkung |
| :-- | :-- |
| `--soll <bpm>` | vergleicht gegen dieses Tempo: wie viel Prozent der Zeit auf dem Soll, dem doppelten, halben, anderthalbfachen liegen |
| `--prior <bpm> <oktaven>` | Vorgewicht der Tempo-Schätzung (Standard 110 und **0,75**) |
| `--halb <gewicht>` | Gewicht der halben Periode im Kammfilter (Standard 0,3) – löst den 4/3-Fehler, siehe Abschnitt 16 |
| `--snarekoerper <f>` | Obergrenze Körper/Snare (Standard 3,0) – trennt die Snare von der Leckage der Kick, siehe Abschnitt 18 |
| `--phasen <f>` | Stärke der Phasenregelung des Taktgebers (Standard 0,35) – jeder trägere Wert ist gemessen schlechter, siehe Abschnitt 20 |
| `--odfgew <t> <m> <h>` | Bandgewichtung der Anschlagsfunktion (Standard 3,0/1,5/0,5) – jede Änderung kippt die Phase, gemessen |
| `--kickversatz <N> <Min> <Gain> <Raster> [Totzone]` | Trägheit und Totzone des Kick-Versatzes (Standard 16/6/0,25/0,18/0,004) |
| `__viz.phasenStand()` | welcher Zweig der Phasenregelung greift: klein / abgewartet / übernommen, dazu die Fehlerverteilung |
| `--snareverh <f>` | Faktor, um den das Snare-Band das Hi-Hat-Band übersteigen muss (Standard 1,3) |
| `--snarediag` | jede Snare-Meldung einzeln mit allen Bandwerten |
| `--maxbpm <bpm>` | obere Grenze des Suchbereichs (Standard 180) – 140 wäre genau eine Oktave, hilft aber nicht |
| `--okt <anteil>` | Oktav-Korrektur zum Ausprobieren (Standard 0 = aus) |
| `--terzgew <w>` | Gewicht des Terz-Kriteriums (Standard 0,3) |
| `--bassgew <w>` | Gewicht des Grundtons im Bass (Standard 1,5) – damit wurde geprüft, ob sich der Quintfehler so beheben lässt: nein |
| `--grundgew <f>` / `--quintgew <f>` | Gewicht von Grundton und Quinte **im Profil** (Standard je 1,0) – ebenfalls gegen den Quintfehler geprüft: jede Änderung verschlechtert |
| `--profil <0\|1>` | Tonartprofil: 1 = aus ifeelvoid/keyfinder (Standard), 0 = Temperley |
| `--dauer <f>` | Gewicht der Akkorddauer (Standard 0,6) – löste den letzten Quintfehler |
| `--kadenz <f>` | Gewicht der Akkordfolge (Standard 0 = aus) – geprüft, bringt mit dem besseren Profil nichts |
| `--stimmung <s>` | Schwelle der Stimmungskorrektur (Standard 0,5; über 1 schaltet sie ab) |
| `-v` | Merkmalswerte der Abschnittserkennung und Phasenregelung Schlag für Schlag |

Der Verlauf der Tonart-Sicherheit (alle 5 s) zeigt neben Korrelation und Abstand auch die
**Führungsdauer** – wie lange der Grundton ununterbrochen vorn liegt. Das war das
Werkzeug, mit dem die Sicherheitsformel neu geeicht wurde.

**Messwerkzeuge für ganze Playlists** liegen in `test\werkzeuge\`:

| Werkzeug | Zweck |
| :-- | :-- |
| `playlistaufnahme.ps1` | schneidet eine Playlist am Stück mit und protokolliert, welcher Titel wo liegt (Zeitstempel = Audioposition im Mitschnitt; Ende am Tonpegel, nicht am Spotify-Fenstertitel – der ist leer, sobald das Fenster verborgen ist) |
| `playlistauswertung.py` | schneidet den Mitschnitt in die Lieder und misst jedes einzeln |
| `abschluss.py` | Tonart-Messung über alle Testlieder mit den eingebauten Standards – **nach jeder Änderung an der Tonarterkennung wiederholen** |
| `schranke.py` | Treffer und Fehlalarm der eingebauten Sicherheitsformel gegen verschiedene Mindestsicherheiten |
| `sicherheit_eichen.py` | probiert Formelvarianten an den Rohwerten durch, ohne die exe neu zu bauen |
| `erstesenden.py` | wann die erste Note kommt, ob sie stimmt, wie oft korrigiert wird |
| `profilgewicht.py` | Messreihe über Grundton- und Quintgewicht im Tonartprofil |
| `shaderpruefung.py` | übersetzt jeden Szenen-Shader einzeln (erzeugt eine Seite, die im Browser läuft) |
| `snare.py` | Messreihe über die beiden Snare-Kriterien (Hi-Hat-Verhältnis, Körpergrenze) |
| `pulsversatz.py` | legt eine Testdatei neben die Seite, damit `__viz.messLauf()` sie abrufen kann |
| `phasenregelung.py` | Messreihe über die Stärke der Phasenregelung (`--phasen`) an allen Testliedern |
| `odfgewicht.py` | Messreihe über die Bandgewichtung der Anschlagsfunktion |
| `kickversatz.py` | Messreihe über die Trägheit des Kick-Versatzes |
| `bassgewicht.py` | Messreihe über das Bass-Gewicht |
| `profilwahl.py` | vergleicht die beiden Tonartprofile, auch zusammen mit der Kadenz |
| `dauergewicht.py` | Messreihe über das Akkorddauer-Kriterium |
| `kadenzgewicht.py` | Messreihe über das Kadenz-Kriterium |
| `tempo.py` | **Tempoerkennung über alle Lieder mit bekanntem Soll** – weist aus, auf welchem Vielfachen die Erkennung läuft (halb, 2/3, Soll, 4/3, 1,5x, doppelt) |
| `lieder.py` | die gemeinsame Liste der Testlieder mit ihren bekannten Tonarten |
| `wavschnitt.py` | schneidet einen Ausschnitt aus einer WAV |

Das Spotify-Fenster muss während einer Aufnahme offen bleiben: Nur der Fenstertitel sagt,
**welches** Lied läuft. Die Bildschirmsteuerung darf Spotify nicht bedienen (Richtlinie),
die Playlist startet also der Nutzer selbst.

**Testlieder** liegen in `test\` mit Tempo und Tonart im Dateinamen
(`93BPM_G_Dur_Creep.wav` usw.); sie gehören dem Nutzer und werden nicht weitergegeben.
Die Mitschnitte aus Spotify liegen unter `%LOCALAPPDATA%\BeatBridge\testmaterial` –
bewusst **außerhalb** des OneDrive-Ordners, damit nichts in die Cloud wandert. Ihre
Tonarten stehen in `test\werkzeuge\lieder.py`.
Die wichtigste Messgröße bei echter Musik ist nicht das mittlere BPM, sondern **wie viel
Prozent der Zeit das Tempo auf dem Soll liegt** und **wie stabil** es ist (Anteil
innerhalb 2 % des Medians): Ein Mittelwert von 90 BPM kann auch heißen, dass die
Erkennung zwischen 72 und 145 pendelt.

`bb_offline` misst gegen die Begleitdatei `*.truth.txt`, die der Generator mitschreibt.
Mit `-v` zeigt es zusätzlich die Merkmalswerte der Abschnittserkennung und die
**Phasenregelung Schlag für Schlag** (Fehler in ms, Zweig klein/abgewartet/übernommen) –
das war das Werkzeug, mit dem der Sechzehntel-Versatz oben gefunden wurde. Im laufenden
Betrieb zeigt die Statuszeile der exe den Jitter des Sende-Threads, Taste `j` die
ausführliche Statistik.

## Offene Fragen an den Nutzer

- Neu (6.12.2026): **Soll das WebAssembly-Modul auch in die exe-Seite?** Gefunden wurde,
  dass bei Demo-Beat, Mikrofon oder Datei in der exe-Variante die ältere
  JavaScript-Analyse läuft – und die hatte die Phasenkorrektur der exe nie bekommen
  (gemessen 125,7 ms Spanne, nach dem Portieren 30,4 ms). Der grundlegende Schluss wäre,
  das Modul einzubetten, damit überall dieselbe Analyse rechnet; das berührt aber die
  Vorrang-Regel für `web\beat-visualizer.html` und kostet 91 kB. **Nicht gemacht –
  Entscheidung des Nutzers.** Abschnitt „Gefunden: die Seite hatte die Phasenkorrektur".
- Erledigt (6.12.2026): **Driftet der Prüfklick auch beim
  eingebauten Demo-Beat gegen den Takt?** Der ist starr wie das Testsignal, an dem
  gemessen nichts driftet (Spanne 7,8 ms über 30 s durch die ganze Kette). Driftet es
  dort auch, ist es ein Fehler im Rendering – dann bitte
  `__viz.pulsStand().bildrate` ablesen. Driftet es nur bei echter Musik, ist es deren
  menschliches Timing, und die Stellung „Nur Kick (Flashlight)" ist die richtige Antwort.
  Drei Stellhebel sind durchgemessen und alle drei widerlegt (Bandgewichtung,
  Kick-Versatz-Trägheit, Phasenregelung) – Abschnitt „Der Klick driftet gegen die Musik".
- Neu (6.12.2026): **Welche der fünf Scheiben fällt mit dem Prüfklick zusammen, und
  wechselt sie?** Das ist die Frage, die den Rest-Jitter beziffert. Zwei Hypothesen sind
  gemessen und widerlegt (die Phase wandert nicht – 0,1 ms über 300 ms; Klick und
  Grafikschlag sitzen auf demselben Raster – Median 0,87 ms). Übrig bleibt die
  Bildausgabe, und die ist von innen nicht messbar. Bitte zusätzlich
  `__viz.pulsStand().bildrate` ablesen: Liegt die **Spanne** weit auseinander, ist es die
  Bildrate; ist sie sauber und die Scheibe wechselt trotzdem, wäre der nächste Schritt,
  die Szene ohne Fluss-Morph und ohne Offscreen-Layer zu zeichnen. Abschnitt „Der
  Rest-Jitter".
- Neu (5.12.2026, zweite Runde): **Sitzt der Abgleich in der exe jetzt?** Der Klick kam
  dort gemessene 61,4 ms zu spät (Ausgabeverzögerung des Audiopuffers, die der Blitz im
  exe-Modus nicht trägt), und der Blitz begann immer im ersten Bild nach dem Schlag
  (0 bis 17 ms Zufall bei 60 fps). Beides ist behoben, **der visuelle Abgleich aber nicht
  nachgemessen** – der Browser-Pane rendert zu langsam dafür. Abschnitt 21 der Messwerte.
- Neu (5.12.2026): **Die WebApp läuft nach Angabe des Nutzers „eher noch schlechter"**;
  auf seinen Wunsch nicht verfolgt. Erster Verdacht: `leadMs()` zieht dort
  `ac.outputLatency` ab, obwohl der Prüfklick die Verzögerung seit der Korrektur nicht
  mehr trägt – zu prüfen, ob der Abzug noch nötig ist. Zweiter: die WebAssembly-Analyse
  läuft im Hauptprogramm, hinter dem Rendering (Blockalter bis 104 ms); ein Worker wäre
  der saubere Weg.
- Neu (5.12.2026): **Sitzt der Puls jetzt?** Fünf Ursachen des Auseinanderlaufens sind
  behoben (Abschnitt 20 der Messwerte); die größte war ein Zittern von bis zu 25 ms,
  weil `uAge` am Bildzeitpunkt hing statt am Schlagzeitpunkt. Zu prüfen bleibt am echten
  Rechner: Fallen Blitz und Prüfklick in der Testszene jetzt stabil zusammen, oder
  wandern sie noch? Und ist die Stellung „Nur Kick (Flashlight)" für manches Material
  vielleicht doch die angenehmere?
- Neu (5.12.2026): Für echte Musik fehlt weiterhin eine **harte Referenz** für den Puls.
  Gemessen wird gegen die erkannten Kicks, und der Kick-Versatz rastet darauf ein – für
  den Abstand ist das wohlwollend. Belastbar sind nur der Verlauf und der Vergleich der
  Varianten untereinander. Von Hand gesetzte Soll-Zeitpunkte für ein echtes Lied wären
  der Ausweg; das deckt sich mit dem offenen Punkt zu den Instrumenten.

- ~~Ist Visual Studio bzw. sind die Build Tools installiert?~~ **Ja:** Build Tools 2026 (MSVC 14.51), Windows SDK 10.0.26100, CMake und Ninja aus den Build Tools.
- Welche Musikquellen (Spotify, DJ-Software, YouTube …)? – *Abtastrate geklärt: Standardgerät ist „OUT (3- DUO-CAPTURE EX)“ mit 44,1 kHz; die exe übernimmt die Rate des Geräts selbst.*
- ~~Hängt der Deluge am UM-ONE (5-Pol) oder direkt per USB?~~ **Am UM-ONE** (MIDI-Ausgänge: Microsoft GS Wavetable Synth, UM-ONE, DUO-CAPTURE EX). Firmware-Version noch offen.
- ~~Soll die exe beim Windows-Start automatisch laufen?~~ **Als Schalter gebaut, nicht gesetzt:** `BeatBridge.exe --autostart ein | aus | status` trägt einen Eintrag unter `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` ein. Von allein wird nichts am System geändert.
- ~~Wirkt TRANSPOSE am Gerät nach dem Einlernen?~~ **Ja** (Nutzer, 30.11.2026): Der Grundton wird gesetzt, und die Oktave wirkt hörbar mit. Offen bleibt die Firmware-Version.
- Neu: **Tempoerkennung, Stand 1.12.2026: im Mittel 82 % der Zeit auf dem Soll** (vorher
  74 %), 7 von 8 Liedern mit bekanntem Tempo überwiegend richtig. Den Ausschlag gab ein
  Hinweis des Nutzers, dass Audio2Midi die Egmont-Ouvertüre besser erkennt: Dessen
  Kammfilter zählt die **halbe Periode** mit (`0,3 × max(acf[τ/2], acf[τ/2+1])`), denn
  „das echte Tempo hat sie, ein 4/3-Alias nicht". Dazu die Vorgewicht-Kurve von σ = 0,6
  auf 0,75 verbreitert. Egmont: 8 % → 74 % der Zeit auf dem Soll. Abschnitt 16 der
  Messwerte; dort auch zwei verworfene Wege (Viterbi-Strafe, Tempo-Obergrenze).
- Neu: Ist das Blindfenster der Abschnittserkennung (8 s) für echte Musik zu träge?
- Neu (3.12.2026): **Soll-Zeitpunkte für Instrumente in echter Musik.** Die Snare ist am
  synthetischen Material jetzt bei 94 % (von 57 %), an dicht produzierter Musik aber nicht
  messbar – die Testlieder haben keine Instrumenten-Sollzeitpunkte. Dort spricht die
  Erkennung auf den Gesamtanschlag an (1,08 Meldungen je Schlag bei Silver Cord), was
  ohne Soll weder als richtig noch als falsch zu belegen ist. Nötig wäre ein von Hand
  gesetztes Soll für ein echtes Lied oder eine Mehrspuraufnahme.
- Neu: Linux-Fassung gewünscht – Aufwand und Weg stehen in `docs/linux_portierung.md`
  (etwa eine Arbeitswoche; die gesamte Analyse ist portabel, zu ersetzen sind Aufnahme,
  MIDI, Echtzeit-Priorität und die Sockets). Noch nicht begonnen.
- Neu (1.12.2026): Von der Playlist „BeatVisualizer" fehlen noch **drei Lieder** –
  Here I Go Again (G), Ginger (gm), Silver Cord (gm). Beim ersten Versuch brach die
  Aufnahme nach fünf Titeln ab (Ursache behoben, siehe `test\werkzeuge\`). Für einen
  zweiten Durchlauf: `playlistaufnahme.ps1` starten, dann die Playlist abspielen und das
  Spotify-Fenster offen lassen.
- Neu: **Tonarterkennung, Stand 1.12.2026: 12 von 12 Testliedern richtig** (vorher 8),
  keine falsche Note mehr. Zwei Verfahren haben das getragen: das Tonartprofil aus
  `ifeelvoid/keyfinder` (`[analyse] tonartprofil=1`) und das **Akkorddauer-Kriterium**
  (`[analyse] akkorddauer=60`): Die Tonika wird länger gehalten als die Subdominante –
  gebucht auf den Grundton des Akkords, nicht auf den genauen Dreiklang, weil bei
  bluesiger Begleitung Dur und Moll nicht zu trennen sind. Bei „You Ain't Seen Nothing
  Yet" steht die Tonhäufigkeit 13,1 % (D) gegen 11,6 % (A) und zeigt falsch, die
  Akkorddauer 38 % (A) gegen 22 % (D) und zeigt richtig. **Achtung: Das ist eine
  Trainings-, keine Testleistung** – alle Parameter wurden an genau diesen zwölf Liedern
  bestimmt. Einzelheiten in Abschnitt 14 der Messwerte.
  Den Sprung brachte das Tonartprofil aus `ifeelvoid/keyfinder` (`[analyse]
  tonartprofil=1`, jetzt Standard) – nicht das ebenfalls gebaute Kadenz-Kriterium, das
  damit wirkungslos bleibt und auf `[analyse] kadenz=0` steht. Zugleich kommt die erste
  Note viel früher: nach 11 bis 33 s statt 30 bis 210 s, weil das bessere Profil höhere
  Korrelationen und damit früher Sicherheit liefert. Einzelheiten in Abschnitt 13 der
  Messwerte.

  Von den beiden verbliebenen Abweichungen ist **nur eine ein Erkennungsfehler**:
  - **„See You": erledigt.** Die Soll-Angabe im Dateinamen (D-Dur) war falsch, die
    Erkennung richtig: `c` kommt mit 12,0 % doppelt so oft vor wie `cis` mit 5,1 %
    – D-Dur bräuchte `cis` als Leitton –, und B-Dur ist einer der Akkorde des Stücks, in
    D-Dur tonartfremd. Der Nutzer hat d-Moll bestätigt, die Datei heißt jetzt
    `120BPM_D_Moll_See You.wav`.

    **Merksatz daraus:** Wenn die Erkennung einem Soll widerspricht und dabei eine hohe
    Sicherheit meldet (hier 94 %), lohnt es sich, zuerst das Soll zu prüfen – die
    Tonhäufigkeiten und die Akkordfolge sind dafür das Mittel.
  - **„You Ain't Seen Nothing Yet": erledigt** durch das Akkorddauer-Kriterium. Die
    Akkordfolge (D, A, E,
    h-Moll, fis-Moll – **kein G-Dur**) weist eindeutig auf A-Dur, die Tonhäufigkeit auf
    D-Dur, weil das Riff auf der Subdominante liegt. Auch das Kadenz-Kriterium hilft
    nicht: `A → D` ist in A-Dur ein Gang zur Subdominante, in D-Dur ein Schluss V → I –
    **dieselbe Bewegung**. Zu trennen wären sie nur über **Dauer und metrische Lage** der
    Akkorde. Die Akkordverfolgung mit dem Takt zu koppeln wäre der nächste Schritt; die
    Bausteine dafür liegen alle vor.
