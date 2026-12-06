# Messwerte Stufe 1 (BeatBridge.exe)

Stand: 30.11.2026. Alle Werte mit dem Testsignal aus `bb_gensignal` (Demo-Beat der
HTML-Version: 124 BPM, 32 Takte, Strophe/Refrain alle 8 Takte, Kick-Pausen), 48 kHz.
Reproduzierbar mit:

```powershell
.\build\bb_gensignal.exe test\testbeat.wav 32 48000
.\build\bb_offline.exe  test\testbeat.wav
```

## 1. Takt

| | Browser-Version 18 | exe, Regel übernommen | **exe, Regel gegen metrischen Versatz** |
| :-- | :-- | :-- | :-- |
| BPM-Anzeige nach dem Einrasten (Soll 124) | 122,9 – 124,0 | 124,0 – 124,4 | **124,0 – 124,4** |
| Schlagabweichung Median | 9 – 18 ms | 4,7 ms | **3,6 ms** |
| Schlagabweichung 90 % | – | 96,8 ms | **5,6 ms** |
| Schlagabweichung Maximum | 119 ms | 102,9 ms | **7,8 ms** |
| mit Kick (Median / Maximum) | – | 5,0 / 102,9 ms | **3,7 / 7,8 ms** |
| ohne Kick (Median / Maximum) | – | 3,3 / 28,8 ms | **3,4 / 7,3 ms** |
| Einrasten nach | ca. 6 s | 6,31 s | **6,31 s** |

### Warum die Phase vorher abwanderte

Mit der unveränderten Regel der Browser-Version lagen die Ausreißer in den Takten 9–11
und 25–27. Die Diagnoseausgabe der Phasenregelung zeigt die Ursache genau:

```
  14.64 s:  +101.7 ms  abgewartet      <- Vorhersage springt um eine Sechzehntel
  15.14 s:  +119.1 ms  abgewartet         (P/4 = 121 ms bei 124 BPM)
  ...
  18.04 s:  +119.9 ms  ÜBERNOMMEN      <- nach 8 Schlägen, mit Faktor 0,5
  18.52 s:   +56.8 ms  klein           <- Rest liegt unter 12 % und wird
  19.01 s:   +44.5 ms  klein              vom sanften Zweig vollends nachgezogen
```

In den Takten ohne Kick wird die Anschlagsfunktion von den Hi-Hats auf jeder Achtel
beherrscht; der kumulierte Score bevorzugt dann ein Raster, das um eine Sechzehntel
versetzt ist. Die 8-Schlag-Sperre gab nach, und weil nur die Hälfte übernommen wurde,
zog der sanfte Zweig den Rest hinterher – der Taktgeber landete vollständig auf dem
falschen Raster und brauchte denselben Weg wieder zurück.

**Neue Regel** (nur hier, nicht in der HTML-Version):
* Liegt die Abweichung auf einer Unterteilung des Schlags (Sechzehntel ≈ P/4 oder
  Achtel ≈ P/2, jeweils ±6 % Toleranz), sind **16** statt 8 Schläge in Folge nötig.
* Wird eine große Abweichung übernommen, dann **ganz** statt zur Hälfte. Eine halbe
  Korrektur hinterlässt sonst genau den Rest, den der sanfte Zweig danach nachzieht.

Preis: Ein echter Phasensprung um eine halbe Schlagdauer wird nach 16 statt 8 Schlägen
übernommen (bei 124 BPM also nach 7,7 s statt 3,9 s). Bemerkenswert: **ohne** Kick ist
die Phase jetzt genauso stabil wie mit – der kumulierte Score trägt sie sauber durch
die Pausen.

## 2. Instrumente (Toleranz 35 ms)

| | Browser-Version 18 | BeatBridge.exe |
| :-- | :-- | :-- |
| Kick | 100 % erkannt / 100 % richtig | **100 % / 100 %** |
| Hi-Hat | 98 % / 96 % | **99 % / 93 %** |
| Snare/Clap | 100 % / 62 % | **100 % / 94 %** (ursprünglich 57 %) |

Die Snare-Genauigkeit war mit 57 % der schwächste Wert. Die hier ursprünglich notierte
Erklärung – das Band 1,5–5 kHz spreche auf die Hi-Hats des Refrains an – **war falsch
und ungeprüft.** Gemessen lag keine einzige Fehlmeldung auf einer Hi-Hat, 23 von 24 aber
auf einer Kick: Deren Tieftonenergie erscheint im Snare-Band als Spektralleckage des
Hann-Fensters. Behoben über das Körperband 150–400 Hz (`[analyse] snarekoerper=300`),
Ergebnis 94 %. Einzelheiten und die Messreihen in Abschnitt 18.

## 3. Abschnitte

10 Strukturwechsel im Testsignal: 4 Abschnittsgrenzen (alle 8 Takte) und
6 Beginn/Ende von Kick-Pausen (Break bzw. Drop). Letztere sind berechtigte Auslöser –
genau darauf ist das Verfahren ausgelegt.

| Ergebnis | |
| :-- | :-- |
| erkannt | 5 (Verzögerung +0,17 bis +1,26 s) |
| im Blindfenster | 4 |
| verpasst | 0 |
| Fehlauslöser | **0** |

**Blindfenster:** Nach jeder Erkennung wird die Vergleichsbasis auf 1,5 s gekürzt und
braucht 8 s, bis sie wieder voll ist. Im Testsignal liegen die Strukturwechsel nur
3,9 s auseinander, deshalb fällt jeder zweite in dieses Fenster. Das ist Verhalten der
Browser-Version, 1:1 übernommen. Für die Grafik stört es wenig (ein Szenenwechsel
dauert ohnehin 24 Schläge), für echte Musik mit dichter Struktur wäre eine kürzere
Erholzeit zu prüfen.

## 4. Tonart

Testsignal: Tonvorrat E G A B D, Bass E E G D – also e-Moll.

| | Mittelung nur über 15 s | **mit Gesamtmittel (Audio2Midi-Verfahren)** |
| :-- | :-- | :-- |
| Ergebnis | e-Moll (richtig) | **e-Moll (richtig)** |
| erstmals erkannt nach | 13,7 s | **13,7 s** |
| weitere Wechsel | 49,1 s → G-Dur, 59,3 s → e-Moll | **keine** |
| Korrelation / Bass-Anteil des Grundtons | 0,59 / 0,14 | 0,59 / 0,14 |

G-Dur ist die Paralleltonart mit identischem Tonvorrat; der Bass-Bonus entscheidet.

### Zweistufige Mittelung (übernommen aus Audio2Midi)

Die Frage „wird die Tonart über ein Lied hinweg sicherer?“ war mit der ersten Fassung
mit Nein zu beantworten: Das Chroma lief auf einem gleitenden Mittel über ca. 15 s, die
Erkennung folgte also nur dem letzten Abschnitt. Das Vorgängerprojekt Audio2Midi
(`realtime_bpm_key_midiclock.py`, Konstante `KEY_EMA_SEC`, Zeilen um 1481) löst das so:

```
Entscheidungsprofil = 50 % schnelle EMA (15 s) + 50 % Gesamtmittel seit Liedbeginn
```

Die EMA reagiert zügig auf gefestigte neue Evidenz, das Gesamtmittel verhindert, dass
einzelne Akkordwechsel die Tonart kippen. Beide Stufen werden beim Stille-Reset (> 2 s)
zurückgesetzt, sonst zöge das alte Lied die neue Tonart mit. Dasselbe gilt für das
Bassprofil.

Wirkung in der Messung: Der falsche Ausflug nach G-Dur bei 49 s verschwindet; es bleibt
ein einziger Wechsel nach 13,7 s. Takt, Instrumente und Abschnitte sind unverändert.

Vier Werte decken sich unabhängig zwischen beiden Projekten und bestätigen den Port:
Zeitkonstante 15 s, Bass-Grundton als eigenes Kriterium (dort `BASS_TONIC_WEIGHT`),
Hysterese vor dem Umschalten, Stille-Reset nach 2 s. **Nicht übernommen** (die nächsten
Kandidaten, falls die Tonart mit echter Musik zu oft danebenliegt): die HPSS-Zerlegung,
die dort die Drums aus dem Chroma heraushält, und eine CQT mit Obertongewichtung statt
der FFT-Spitzensuche.

### Verlauf der Sicherheit im Testsignal (alle 5 s)

```
   15 s  e-Moll   9 %      35 s  e-Moll  20 %      50 s  e-Moll   0 %
   20 s  e-Moll   3 %      40 s  e-Moll   0 %      55 s  e-Moll   0 %
   25 s  e-Moll   0 %      45 s  e-Moll   2 %      60 s  e-Moll   8 %
   30 s  e-Moll   0 %
```

Dass die Sicherheit hier niedrig bleibt, ist richtig: e-Moll und G-Dur haben in diesem
Signal denselben Tonvorrat, und der Bass wechselt zwischen E, G und D – der Abstand zur
zweitbesten Tonart pendelt um null. Bei echter Musik mit klarer Tonart wurden im
Dauerbetrieb 100 % erreicht. Die Anzeige sagt damit genau das, was sie soll: *hier bin
ich mir nicht sicher*.

### Mindestsicherheit für die Deluge-Ausgabe

`[deluge] mindestsicherheit` (Standard 80 %) hält den Grundton zurück, solange die
Tonart unsicherer ist. Grund: Ein Grundtonwechsel schneidet am Deluge laufende Noten ab
(„a new transpose event will cut off currently playing notes“), den will man nicht auf
Verdacht auslösen. Wird zurückgehalten, holt die exe es nach, sobald die Sicherheit
reicht; „Jetzt senden“ und die Taste `d` umgehen die Schranke. Die Seite schreibt im
Klartext, woran es liegt: *„hält zurück: Tonart erst 5 % sicher (nötig 80 %)“*.

### Sicherheit der Tonart

Angezeigt wird seit dieser Fassung eine Sicherheit in Prozent. Sie ist das Produkt aus
drei auf 0..1 begrenzten Teilkriterien **für die gerade angezeigte Tonart** (nicht für
die gerade beste):

| Teilkriterium | Formel | gemeint ist |
| :-- | :-- | :-- |
| Übereinstimmung | (Korrelation − 0,4) / 0,3 | passt die Tonhäufigkeit zum Profil? |
| Eindeutigkeit | Abstand zur zweitbesten / 0,15 | oder ist eine andere Tonart genauso gut? |
| Reife | Zahl der Schritte / 160 (≈ 15 s) | ist schon genug gemittelt? |

Der dritte Faktor sorgt dafür, dass die Anzeige bei einem neuen Lied sofort einbricht:
Nach mehr als 2 s Stille wird die Mittelung zurückgesetzt, und die Sicherheit beginnt
wieder bei 0. Der zweite Faktor wird negativ, wenn die angezeigte Tonart gerade nicht
mehr die beste ist – dann steht die Erkennung ehrlich auf 0 %, bevor sie nach 8
Bestätigungen umschaltet.

Verlauf im Testsignal (alle 5 s): e-Moll mit 0–29 %. Das ist richtig so – e-Moll und
G-Dur haben hier denselben Tonvorrat, und der Bass wechselt zwischen E, G und D. Bei
echter Musik mit klarer Tonart wurden im Dauerbetrieb 100 % erreicht.

In der Seite steht die Sicherheit hinter dem Tonartnamen; zusätzlich wird die Zeile
blasser, je unsicherer die Erkennung ist. Unter 25 % steht „(noch unsicher)“ dabei.

## 5. MIDI-Clock in Echtzeit

Gemessen mit laufender Wiedergabe über das Standardgerät (44,1 kHz) und gleichzeitig
geöffneter Visualizer-Seite (WebGL-Szene lief):

| | Ziel laut Konzept | gemessen |
| :-- | :-- | :-- |
| Abweichung vom geplanten Sendezeitpunkt, Mittel | – | **+0,051 ms** |
| größte Abweichung | < 0,5 ms | **0,144 ms** |
| Impulsabstand (Soll 20,2 ms bei 124 BPM) | – | 20,196 ms |

Der Jitter des Sende-Threads liegt damit unter 0,15 ms. Die Browser-Version erreichte
mit Zeitstempel-Planung 18,9–21,3 ms Impulsabstand.

*Die Übertragung begrenzt weiterhin: ein Byte dauert auf 5-Pol-MIDI 0,32 ms, USB-MIDI
arbeitet in Zeitscheiben von etwa 1 ms. Für den Empfänger bleibt ±1 ms die realistische
Größenordnung.*

**Am Gerät bestätigt (Nutzer, 30.11.2026):** die Grundton-Ausgabe über TRANSPOSE. Nach
dem Einlernen (`SETTINGS > MIDI > CMD > TRANSPOSE`, Modus CHROMATIC) setzt der Deluge den
Grundton, und der Tonvorrat passt zur erkannten Tonart – solange die Erkennung stimmt.

Die **Oktave** (`[deluge] oktave`) wirkt dabei hörbar: 48 (C3) gegen 72 (C5) ergab einen
deutlichen Unterschied. Die Dokumentation legte das Gegenteil nahe („at most a fifth, to
the closest matching note“), deshalb war die Einstellung in der Seite zunächst
ausgeblendet. Sie ist jetzt dort bedienbar; der Befehl `oktave <wert>` sendet den Grundton
gleich erneut, damit die Wirkung sofort zu hören ist.

An einem Lied in **g-Moll** berichtet der Nutzer, dass die Lage beim **ersten** Senden die
passende war – mit der Standard-Oktave 60 stimmte die Konsolenzeile (g-Moll → Grundton B
als paralleles Dur, Note 70 = B4) mit dem Gehörten überein. Das bestätigt nebenbei die
Option `mollalsdur`. Nicht geprüft ist, ob ein Oktavwechsel **innerhalb** desselben Songs
schwächer ankommt als die erste gesendete Note; die Community-Dokumentation legt das nahe
(„the octave determines the first note after each song load“), gemessen ist es nicht.

**Am Gerät bestätigt (Nutzer, 30.11.2026):** auch die Clock. Der Synthstrom Deluge
(über das UM-ONE, 5-Pol) zeigt dasselbe Tempo wie die exe. Verglichen wurde bei
**fixierter Clock** (Leertaste) – ohne Fixieren regelt die exe bei jedem Viertel die
Phase nach und der Deluge mittelt die Impulsabstände, dann vergleicht man eine
schwankende Zahl mit einer trägen.

**Nicht eigens beobachtet:** ein langsamer Drift der Anzeige über mehrere Minuten und
das Verhalten der Anzeige unter hoher Grafiklast. Am Sende-Thread ist beides vermessen
(oben, +0,051 ms im Mittel), am Gerät noch nicht.

## 6. Abweichungen vom Original, bewusst

1. **Lückenfüllung in der Takterkennung.** Die Browser-Version füllte beim Auffüllen
   einer Zeitlücke nur die letzten zwei Schritte mit Nullwerten (die Rekursion brach
   vorher ab). Beim Loopback entstehen durch Stille echte Lücken, deshalb wird hier die
   ganze Lücke gefüllt (bis 200 Schritte).
2. **Analyse-Takt.** Die Seite liest ihren Analyser einmal pro Bild (ca. 60 Hz, je nach
   Bildrate schwankend), die exe genau alle `Abtastrate/60` Samples. Das ist
   gleichmäßiger und von der Grafiklast unabhängig.
3. **Zeitbasis.** Statt `performance.now()` gilt die QPC-Uhr. Der Versatz zwischen
   Audiozeit und QPC wird aus dem Zeitstempel jedes WASAPI-Pakets laufend nachgeführt
   (Faktor 0,05; bei Sprüngen über 100 ms sofort neu ausgerichtet).
4. **Spektrum für Abschnitte und Pegel.** Der Web-Audio-AnalyserNode ist nachgebildet
   (Blackman-Fenster, Glättung 0,55, −90…−15 dB), weil die Schwellen der
   Abschnittserkennung in genau diesen Einheiten gemessen wurden.
5. **MIDI-Clock.** Keine 500-ms-Vorausplanung mehr, sondern Senden im richtigen
   Augenblick aus einem eigenen Thread.
6. **Phasenregelung.** Große Abweichungen, die auf einer Unterteilung des Schlags
   liegen, brauchen 16 statt 8 Bestätigungen und werden dann ganz statt zur Hälfte
   übernommen (Begründung und Messung oben in Abschnitt 1).

## 7. Zeitbezug zwischen exe und Grafik

Drei Punkte, die den Puls der Grafik ruhig auf dem Schlag halten:

1. **Bezugszeit der Nachricht.** Der Abstand zum nächsten Schlag (`nextBeatIn`) wird im
   Augenblick des Sendens berechnet, nicht beim Analyseschritt. Vorher war die
   Momentaufnahme beim Senden 0 bis gut 20 ms alt – und zwar schwankend. Dieser
   Fehler ging unmittelbar in die Phase der Grafik.
2. **Uhrabgleich mit Minimum-Filter.** Jede Nachricht ist um ihre Laufzeit zu spät,
   nie zu früh. Die Seite rechnet deshalb nicht mit dem zuletzt empfangenen Wert,
   sondern mit dem **Minimum der letzten 0,7 s** – also der Nachricht mit dem
   kürzesten Weg – und zieht die Phase mit Faktor 0,25 nach. Ein hängendes
   Hauptprogramm verschiebt den Takt damit nicht mehr.
3. **Puls aus der genauen Schlagzeit.** Die Pulsstärke wird aus dem Rasterzeitpunkt
   des Schlags berechnet, nicht aus dem Zeitpunkt des Bildes. Ein Bild dauert 17 ms,
   und der Schlag fällt fast nie genau darauf; vorher begann der Puls deshalb immer
   bei voller Stärke am nächsten Bild, also bis zu ein Bild zu spät.

## 8. Messungen an echter Musik

Bis hierher war alles am erzeugten Testsignal gemessen (124 BPM, e-Moll, bekannte
Zeitpunkte). Der Nutzer hat vier eigene Lieder beigesteuert, Tempo und Tonart stehen im
Dateinamen. Sie liegen in `test\` und werden nicht weitergegeben.

`bb_offline` liest sie über die **Media Foundation von Windows** und kann damit auch MP3,
M4A, WMA und FLAC. Das ist Teil des Betriebssystems – es kommt kein fremder Code und keine
weitere Lizenz ins Projekt, und gelinkt wird es nur im Messwerkzeug, nicht in
`BeatBridge.exe`.

### Was dabei die richtige Messgröße ist

Der Mittelwert der BPM-Anzeige führt in die Irre: Ein Mittel von 90 BPM kann heißen, dass
die Erkennung ruhig auf 90 liegt – oder dass sie zwischen 72 und 145 pendelt. `bb_offline`
gibt deshalb jetzt zwei Zahlen aus:

* **Stabilität** – Anteil der Schläge innerhalb 2 % des Medians,
* **Treffer gegen `--soll`** – Anteil der Zeit auf dem Soll-Tempo, dem doppelten, halben
  oder anderthalbfachen.

Für die MIDI-Clock ist die Stabilität wichtiger als die richtige Oktave: Ein fest doppeltes
Tempo lässt sich am Gerät halbieren, ein springendes nicht.

### Tempo: bevorzugtes Tempo von 120 auf 110 BPM

| Lied | Soll | auf dem Soll, Zentrum 120 | auf dem Soll, **Zentrum 110** | Stabilität |
| :-- | --: | --: | --: | --: |
| Testsignal | 124 | 100 % | **100 %** | 100 % |
| Creep | 93 | 86 % | **86 %** | 91 % |
| Piano Man | 89 | 37 % | **68 %** | 64 % |
| (Lied in d-Moll) | 72 | 0 %, dafür 98 % auf dem Doppelten | 0 %, dafür 73 % auf dem Doppelten | 73 % |
| (Lied in E-Dur) | 88 | 56 % | **100 %** | 100 % |

Der Kammfilter bevorzugt systematisch das doppelte Tempo: Für 144 BPM fällt das zweite
Vielfache genau auf den Schlag-Peak von 72 BPM, während bei 72 BPM die Vielfachen auf der
Taktebene liegen, wo seltener etwas steht. Das Vorgewicht hält dagegen – mit dem Zentrum
bei 120 BPM aber zu kräftig nach oben. Mit 110 BPM wird kein Fall schlechter und zwei
deutlich besser. **Tiefer geht es nicht:** Bei 105 BPM verlor das 124-BPM-Testsignal sein
Tempo und rastete auf 99 BPM ein.

Das Lied mit 72 BPM bleibt auf dem Doppelten. Eine **Oktav-Korrektur** (halbes Tempo
bevorzugen, wenn es fast so gut bewertet wird) ist eingebaut, aber abgeschaltet
(`BeatTracker::setOctaveFix`, Standard 0, in `bb_offline` mit `--okt` zu messen): Sie holte
das Lied im Mittel auf 90 BPM, aber die Stabilität fiel von 73 % auf 48 % – es sprang
zwischen 72 und 145. Ein Lauffehler beim ersten Versuch sei hier festgehalten, weil er
lehrreich ist: Zunächst lief die Korrektur über alle Stützstellen. Nach dem Abziehen des
Minimums liegen dort viele Werte bei null, und „die Hälfte ist fast so gut" ist bei null
immer erfüllt – es wurde also nur Rauschen verschoben, und das Testsignal rastete auf
82,8 statt 124 BPM ein. Jetzt greift sie nur am Maximum.

### Tonart und Ausgabe an den Deluge

| Lied | Soll | erkannt | an den Deluge gesendet |
| :-- | :-- | :-- | :-- |
| Creep | G-Dur | G-Dur ✓ | G nach 14,9 s (82 % sicher) |
| Piano Man | C-Dur | C-Dur ✓ | C nach 26,9 s (89 % sicher) |
| (Lied in d-Moll) | d-Moll | a-Moll ✗ | F nach 67,1 s (100 % sicher) |
| (Lied in E-Dur) | E-Dur | E-Dur ✓ | E nach 11,3 s (82 % sicher) |
| Testsignal | e-Moll | e-Moll ✓ | nichts (Sicherheit blieb unter 80 %) |

Drei von vier Tonarten stimmen. Beim vierten Lied war die Erkennung zwischenzeitlich
F-Dur – die Paralleltonart zu d-Moll, also derselbe Tonvorrat und derselbe gesendete
Grundton. Gesendet wurde deshalb **F, und das ist richtig**; der spätere Rutsch auf a-Moll
blieb unter der Mindestsicherheit und kam nie beim Deluge an. Beim Testsignal wird nichts
gesendet: Dort liegt die Korrelation bei 0,59, bei echter Musik zwischen 0,72 und 0,87.

Zwei Änderungen stecken hinter diesen Zahlen:

1. **Sicherheit des Grundtons statt der Tonart** für die Sendeschranke. Paralleltonarten
   (g-Moll / B-Dur) haben denselben Tonvorrat, liegen in der Bewertung also dicht
   beieinander – die Tonart-Sicherheit bleibt klein, und vorher wurde deshalb oft gar
   nichts gesendet, obwohl der zu sendende Grundton feststand. `rootConfidence()` zählt
   den Abstand nur gegen Tonarten, die einen anderen Grundton ergeben würden.
2. **Trägheit mit der Laufzeit.** „Creep" endete vorher als C-Dur: Das Outro betont C so
   stark, dass die Erkennung ab 205 s zweimal umsprang (Vorsprung 0,12 bis 0,15). Der
   nötige Vorsprung wächst jetzt mit der Zahl der gemittelten Schritte von 0,08 auf 0,20
   und die nötigen Bestätigungen von 8 auf 24 (12 s). Damit bleibt das Lied durchgehend
   G-Dur. Nach einer Pause von mehr als 2 s beginnt die Reife wieder bei null, ein neues
   Lied rastet also unverändert schnell ein; geht ein Lied ohne Pause in ein anderes über,
   dauert der Wechsel bis zu 12 s länger.

### Was am Testsignal unverändert blieb

Alle früheren Messwerte sind nach diesen Änderungen nachgemessen und identisch:
Schlagabweichung Median 3,6 ms / 90 % 5,6 ms / Maximum 7,8 ms, Kick 100 % / 100 %,
Hi-Hat 99 % / 93 %, Snare 100 % / 57 %, Abschnitte 5 erkannt, 4 im Blindfenster,
0 verpasst, 0 Fehlauslöser.

### Was echte Musik zusätzlich gezeigt hat

* **Piano Man** (3/4-Takt) ist der schwierigste Fall: 64 % Stabilität, 68 % auf dem Soll.
  Dreiertakte verleiten jeden Schlagzähler zur punktierten Ebene. Hier liegt der nächste
  Verbesserungspunkt, falls es stört.
* Die **Abschnittserkennung** meldet bei echter Musik deutlich mehr Wechsel als die vier
  Liedteile (Creep 18, Piano Man 27 in 3,5 bis 4 Minuten). Das sind keine Fehlauslöser im
  engen Sinn – Strophe, Refrain, Break, Instrumental wechseln dort wirklich oft –, aber für
  den Szenenwechsel des Visualizers ist es womöglich zu viel. Der Regler
  „Empfindlichkeit Musikwechsel" ist dafür da.

## 9. Ein Lied, das falsch erkannt wurde: „Assez"

Der Nutzer meldete am 1. Dezember 2026, dass „Assez" (Gobi Desert Collective, **E-Dur**)
durchgehend als **e-Moll** mit 0 % Sicherheit angezeigt wird. Das ist der erste Fehler,
der an echter Musik gemeldet und bis zur Ursache verfolgt wurde.

### Material beschaffen

Streaming-Material gibt es nicht als Datei. Dafür hat die exe jetzt
`--record <datei.wav>`: Sie schneidet den Loopback mit. Erst damit ließ sich das Lied
beliebig oft durch `bb_offline` schicken. Geschrieben wird laufend (`bb::WavWriter`),
nicht erst am Ende aus einem Speicherpuffer – deshalb gibt es keine Längengrenze mehr
(vorher 15 Minuten) und die Datei bleibt auch nach einem harten Abbruch brauchbar. Der Mitschnitt liegt unter `%LOCALAPPDATA%\BeatBridge\testmaterial` – bewusst
außerhalb des OneDrive-Ordners, damit nichts in die Cloud wandert.

### Erster Verdacht: falsch

Die Obertonunterdrückung dämpft Spitzen, die als 2. bis 6. Oberton erklärbar sind, auf
15 %. Der **5. Oberton ist zwei Oktaven plus große Terz** – also ausgerechnet der Ton, der
Dur von Moll trennt. Bei kräftigem E im Bass müsste das `gis` also kleingerechnet werden.

Gemessen (`--terz` setzt das Gewicht für genau diesen Fall):

| Gewicht für den 5. Oberton | Anteil `gis` | Ergebnis |
| :-- | --: | :-- |
| 0,15 (bisher) | 8,1 % | e-Moll |
| 0,50 | 8,2 % | e-Moll |
| 1,00 (keine Dämpfung) | 8,5 % | e-Moll |

**Hypothese widerlegt.** Der Schalter bleibt im Code (Standard unverändert 0,15), die
Messung steht hier, damit niemand denselben Verdacht noch einmal verfolgt.

### Die wirkliche Ursache

Die Diagnose zeigt die Tonhäufigkeiten und die Bewertungen aller 24 Tonarten:

```
    C  Cis    D   Es    E    F  Fis    G   As    A    B    H
  5.5  3.8  8.0  5.9 18.3  7.6  7.5  6.2  8.1  7.8  6.3 15.0

  E-Dur      1.023      <- die beste Bewertung
  e-Moll     0.985      <- aber das wurde angezeigt
```

E-Dur war am Ende **besser bewertet** und wurde trotzdem nicht angezeigt. Im Verlauf:
Bis 35 s lag e-Moll vorn (dünnes Intro), die Erkennung rastete nach 10 s darauf ein – und
**von Sekunde 40 bis zum Ende, 225 Sekunden lang, lag E-Dur durchgehend vorn**, aber nur
um 0,01 bis 0,11. Die Wechselregel verlangte 0,08 bis 0,20. Sie schaut auf die **Höhe**
des Vorsprungs, nicht auf seine **Dauer** – das war der Fehler.

Nebenbei zeigt die Tabelle, warum es so knapp ist: Der Tonvorrat von e-Moll wiegt in Summe
sogar etwas schwerer (68,3 gegen 66,4), weil das Stück ein `d` statt `dis` benutzt
(E-mixolydisch, ein D-Dur-Akkord über E). Nur die Terz spricht für Dur: `gis` 8,1 % gegen
`g` 6,2 %. **Mehr Material hilft hier nicht** – der Abstand wird mit der Spielzeit nicht
größer, er pendelt um 0,03. Mehr Töne verkleinern das Zittern, nicht die Mehrdeutigkeit.

### Zwei Änderungen, beide gemessen

1. **Terz-Kriterium** (Standard 0,3): `0,3 × (große − kleine Terz) / (große + kleine)`,
   mit dem Vorzeichen der Tonart. Die Terz ist der einzige Ton, der Dur von Moll trennt;
   die Korrelation mittelt sie unter elf anderen weg.
2. **Zweiter Wechselweg nach Dauer** (`kLangSchritte = 120`): Wer eine Minute lang
   ununterbrochen besser bewertet wird, bekommt die Anzeige – auch knapp. Ein Aussetzer
   kostet doppelt.

### Ergebnis an allen sechs Liedern

| Lied | Soll | vorher | jetzt | an den Deluge |
| :-- | :-- | :-- | :-- | :-- |
| Assez | E-Dur | e-Moll ✗ | **E-Dur ab 114 s** ✓ | nichts (zu Recht: 0 % sicher) |
| Creep | G-Dur | G-Dur ✓ | G-Dur ✓ | G |
| Piano Man | C-Dur | C-Dur ✓ | C-Dur ✓ | C |
| Lied in d-Moll | d-Moll | a-Moll ✗ | a-Moll ✗ | F (richtig) |
| Lied in E-Dur | E-Dur | E-Dur ✓ | E-Dur ✓ | E |
| Testsignal | e-Moll | e-Moll ✓ | e-Moll ✓ | nichts |

Fünf von sechs richtig, kein Fall verschlechtert. Dass bei Assez weiterhin **nichts** an
den Deluge geht, ist richtig: Bei 0 % Sicherheit wäre der Grundton geraten, und E gegen G
ist ein hörbarer Unterschied.

### Was dabei über Messgrößen zu lernen war

Die Sicherheit stand die ganze Zeit ehrlich auf 0 %. Die Anzeige hat also nicht gelogen,
sie hat nur die falsche von zwei fast gleichwertigen Tonarten gezeigt. Wer nur auf den
Namen schaut, hält das für einen groben Fehler; wer die Prozentzahl mitliest, sieht die
Mehrdeutigkeit. Beides gehört zusammen.

## 10. Messreihe an einer Playlist bekannter Tonarten

Anlass: Der Nutzer berichtete, die Tonart stehe richtig in der Konsole, „aber die
Sicherheit ist viel zu gering" – es wird dann nichts an den Deluge gesendet, weil die
Mindestsicherheit von 80 % nie erreicht wird. Dazu stellte er eine Playlist mit acht
Liedern bereit, deren Tonarten er selbst kennt.

### Wie gemessen wurde

Eine ganze Playlist wird am Stück mitgeschnitten, ein Protokoll hält fest, welcher Titel
wo liegt, anschließend wird der Mitschnitt in die einzelnen Lieder geschnitten und jedes
durch `bb_offline` geschickt. Die Werkzeuge liegen in `test\werkzeuge\`.

Zwei Entscheidungen daran waren nötig, weil die erste Fassung scheiterte:

1. **Der Zeitstempel im Protokoll ist die Audioposition im Mitschnitt**, aus der
   Dateigröße gerechnet – nicht die Wanduhrzeit. Über eine halbe Stunde laufen beide
   sonst auseinander, und die Lieder werden falsch zugeordnet.
2. **Das Ende der Aufnahme wird am Tonpegel des Mitschnitts erkannt**, nicht am
   Spotify-Fenstertitel. Der Titel ist leer, sobald das Fenster geschlossen oder in den
   Infobereich minimiert wird; Spotify spielt dann weiter. Die erste Fassung hielt das
   für eine Pause und brach nach fünf von acht Liedern ab. Geprüft: Spitzenpegel 0,32
   bei Musik gegen 0,0000 bei Stille.

Dafür musste der Mitschnitt überhaupt erst länger als 15 Minuten können, siehe
Abschnitt „Material beschaffen": Er wird jetzt laufend in die Datei geschrieben.

### Ergebnis je Lied

Fünf Lieder kamen zustande, vier davon vollständig (das fünfte war nach 26 s
abgeschnitten und damit zu kurz für die Tonart).

| Lied | Soll | erkannt | Sicherheit | an den Deluge |
| :-- | :-- | :-- | --: | :-- |
| Gary Moore – Moving On | A-Dur | **A-Dur** ✓ | 41 % | nichts |
| BTO – You Ain't Seen Nothing Yet | A-Dur | **D-Dur** ✗ | 84 % | **D** (falsch) |
| Superstition (Throb Mix) | es-Moll | Fis-Dur ≈ | 6 % | nichts |
| Phil Collins – In the Air Tonight | d-Moll | **d-Moll** ✓ | 49 % | nichts |

„≈" heißt: andere Tonart, aber derselbe Grundton. Fis-Dur und es-Moll sind
Paralleltonarten; mit „Moll als paralleles Dur" sendet die exe in beiden Fällen Fis. Für
den Deluge ist das richtig, nur die Anzeige ist ungenau.

**Daraus wurden zwei verschiedene Probleme:**

* **Die Sicherheit ist zu streng.** Drei von vier Liedern werden richtig erkannt und
  bleiben trotzdem stumm.
* **Ein Lied wird selbstbewusst falsch erkannt.** „You Ain't Seen Nothing Yet" läuft 43
  Schritte lang auf D-Dur, mit Korrelation 0,72 und gutem Abstand – und sendet deshalb
  ein falsches D. Das ist kein Fehler der Sicherheitsbewertung: Eine falsche Tonart, die
  stabil und deutlich führt, muss ein Vertrauensmaß hoch bewerten. **Die jetzige Formel
  erzeugt an echter Musik also schon Fehlalarme (4,4 % der Schritte)** – sie hätte auch
  dann geändert werden müssen, wenn niemand die zu niedrigen Prozente bemerkt hätte.

### Warum das Lied falsch erkannt wird

Die Tonhäufigkeiten am Ende (Prozent):

```
    C  Cis    D   Es    E    F  Fis    G   As    A    B    H
  8.2  9.3 13.1  5.4 10.4  5.5  8.0  6.3  6.4 11.6  6.5  9.2
```

A-Dur und D-Dur benutzen fast denselben Tonvorrat – der Unterschied ist `gis` (6,4)
gegen `g` (6,3), also praktisch nichts. Entschieden wird dann allein über die Häufigkeit
des Grundtons, und das Lied spielt seine Subdominante D (13,1 %) häufiger als seine
Tonika A (11,6 %). Ergebnis: D-Dur 1,024 gegen A-Dur 0,959.

### Geprüft und verworfen: das Bass-Gewicht

Naheliegende Idee: Der Bass trägt den Grundton verlässlicher als die Gesamthäufigkeit.
Sein Anteil ging bisher mit festem Gewicht 1,5 in die Bewertung ein; dafür gibt es jetzt
`KeyDetector::setBassWeight` und den Schalter `--bassgew`. Gemessen an allen zehn
Liedern:

| Lied | Bass 1,5 | 2,0 | 2,5 | 3,0 |
| :-- | :-- | :-- | :-- | :-- |
| You Ain't Seen Nothing Yet (A-Dur) | D-Dur | D-Dur | D-Dur | D-Dur |
| Superstition (es-Moll) | Fis-Dur ≈ | Fis-Dur ≈ | **dis-Moll** ✓ | **dis-Moll** ✓ |
| Tonart genau richtig | 7/10 | 7/10 | 8/10 | 8/10 |
| **Grundton richtig** | **8/10** | **8/10** | **8/10** | **8/10** |

**Die Hypothese ist widerlegt:** Bei „You Ain't Seen Nothing Yet" betont auch der Bass
das D, kein Gewicht ändert daran etwas. Der einzige Effekt liegt bei Superstition, wo der
Grundton schon vorher stimmte. Für den Zweck der exe – die richtige Note an den Deluge –
bringt eine Erhöhung nichts, deshalb bleibt das Gewicht bei 1,5. Der Schalter bleibt, um
die Frage später mit mehr Liedern erneut zu stellen.

Damit ist das Tonika-gegen-Subdominante-Problem eine **bekannte Grenze** des Verfahrens,
nicht ein offener Fehler. Es anzugehen hieße, über die Tonhäufigkeit hinauszugehen: die
Akkordfolge auswerten (Kadenzen, Schlussakkord) oder die betonten Taktpositionen stärker
wiegen. Das ist ein eigenes Vorhaben, kein Parameter.

## 11. Die Sicherheit der Tonart neu geeicht

Die Sicherheit war das **Produkt** aus Übereinstimmung (Korrelation), Eindeutigkeit
(Abstand zur zweitbesten) und Reife. Gemessen an zehn Liedern war sie zu streng: Lieder,
deren Grundton stabil und richtig erkannt wurde, blieben dauerhaft unter der Sendeschranke
von 80 %.

### Wie gemessen wurde

Jeder Bewertungsschritt eines Liedes ist ein Datenpunkt, bei dem bekannt ist, ob der
Grundton **richtig** war (Soll aus dem Dateinamen bzw. der Angabe des Nutzers; Paralleltonarten
gelten als gleichwertig, weil sie dieselbe Note senden). Für jede Formel ergibt sich damit:

* **Treffer** – Anteil der Schritte mit richtigem Grundton, die über die Schranke kommen.
  Das ist der Anteil der Zeit, in der überhaupt gesendet werden darf.
* **Fehlalarm** – Anteil der Schritte mit falschem Grundton, die über die Schranke kommen.
  Jeder davon wäre eine falsche Note an den Deluge.

441 Datenpunkte aus zehn Liedern, davon 350 mit richtigem und 91 mit falschem Grundton.
Werkzeug: `test\werkzeuge\sicherheit_eichen.py`. Die Schritte der ersten 20 Sekunden
bleiben außen vor, damit der Reife-Faktor die Messung nicht überdeckt.

### Zwei verworfene Erklärungen

1. **Nicht die Verknüpfung ist die Bremse.** Produkt, arithmetisches und geometrisches
   Mittel, Minimum – alle liegen innerhalb von sechs Prozentpunkten. Bei Assez hebt das
   Mittel die Sicherheit von 0 % auf 6 %. Die Rohwerte selbst sind niedrig.
2. **Die Korrelationsskala zu lockern hilft nicht.** Von 0,4…0,7 auf 0,42…0,55 gestellt,
   steigen die Treffer auf 92 %, aber der Fehlalarm auf 31 %. Die Korrelation ist also ein
   wirksamer Schutz und bleibt als Faktor erhalten.

### Was die Korrelation wirklich misst

Der Denkfehler steckte in der Bedeutung: Die Korrelation sagt, **wie prototypisch ein Lied
gebaut ist**, nicht **wie sicher seine Tonart erkannt wurde**. „Assez" ist E-mixolydisch
und kommt deshalb über 0,58 nie hinaus, obwohl der Grundton E feststeht; das Testsignal
liegt bei 0,45–0,52. Eine Eigenschaft des Liedes wurde als Erkennungsgüte verkauft.

### Die neue Größe: Führungsdauer

`KeyDetector::rootHold()` zählt, wie viele Sekunden der Grundton der angezeigten Tonart
**ununterbrochen vorn liegt**. Ein Aussetzer kostet die doppelte Zeit, löscht die Dauer
aber nicht – sonst macht ein einzelner Schritt mit knapp negativem Abstand 20 Sekunden
Beharrlichkeit zunichte (am Testsignal dreimal beobachtet).

Daraus die Formel:

```
Sicherheit = max( Übereinstimmung × Abstand , Führungsdauer / 120 s ) × Reife
```

Entweder die Entscheidung ist **jetzt** deutlich, oder sie ist es **über die Zeit**.

### Die Zeitkonstante

| Führungsdauer für volle Sicherheit | Treffer | Fehlalarm |
| :-- | --: | --: |
| – (alte Formel) | 42,3 % | 4,4 % |
| 45 s | 76,6 % | 16,5 % |
| 60 s | 71,4 % | 15,4 % |
| 90 s | 64,3 % | 6,6 % |
| **120 s** | **59,7 %** | **4,4 %** |

Gewählt für die **Anzeige**: 120 s – der größte Wert, bei dem der Fehlalarm nicht über
dem der alten Formel liegt. Die Sendezeit steigt damit von 42 % auf 60 %, das Risiko
bleibt gleich.

### Senden und Anzeigen sind zwei verschiedene Fragen

Nach dieser Messung gab der Nutzer eine andere Richtung vor: „Es wäre gut, wenn der Ton
möglichst schnell gesendet wird und sich zur Not nochmal ändert." Damit zählt nicht mehr
der Anteil der Zeit über der Schranke, sondern **wann die erste Note kommt, ob sie stimmt
und wie oft korrigiert wird**. Nach dieser Messgröße ist 20 s in jeder Hinsicht besser:

| Führungsdauer | senden überhaupt | Median bis zur 1. Note | 1. Note richtig | am Ende richtig | Korrekturen |
| --: | --: | --: | --: | --: | --: |
| 15 s | 10/10 | 30 s | 7 | 8 | 3 |
| **20 s** | **10/10** | **35 s** | **8** | **8** | **2** |
| 30 s | 10/10 | 40 s | 8 | 8 | 2 |
| 60 s | 9/10 | 65 s | 8 | 7 | 1 |
| 120 s | 8/10 | 70 s | 7 | 7 | 0 |

Bei 120 s senden zwei Lieder **gar nicht**; deshalb ist dort sogar „am Ende richtig"
schlechter. 15 s wäre schneller, trifft aber seltener gleich richtig.

**Der erste Versuch war, dafür einfach `kHoldSec` auf 20 s zu setzen. Das war falsch:**
Dann stand die Sicherheit auch bei stabil falscher Erkennung auf 100 % („You Ain't Seen
Nothing Yet": 42 % vorher, 100 % danach), der Fehlalarm stieg von 4,4 % auf 28,6 %, und
die Mindestsicherheit war als Stellhebel stumpf (90 % → 25 % Fehlalarm, 40 % → 45 %).
Die Anzeige hätte gelogen, um das Senden zu beschleunigen.

Richtig ist die Trennung, und so steht es jetzt im Code:

* **Anzeige** (`KeyDetector::confidence`, `rootConfidence`): Führungsdauer 120 s, also
  streng – die Prozentzahl bleibt ein Gütemaß.
* **Senden** (`sendRoot` in `main.cpp`): geht raus, sobald die Sicherheit die
  Mindestsicherheit erreicht **oder** der Grundton 20 s ununterbrochen vorn liegt
  (`kSendHoldSec`).

Zwei weitere Varianten wurden geprüft und **verworfen**:

* `max(Übereinstimmung × Abstand, Führung)` **ohne** den Korrelationsfaktor im zweiten
  Zweig – bei 45 s zwar 88 % Treffer, aber 25 % Fehlalarm. Eine träge Führungsdauer hinkt
  bei einem echten Tonartwechsel nach, und ohne Bremse wird in dieser Übergangszeit
  gesendet.
* Ein **Korrelationstor** (Führungszweig erst ab Korrelation 0,50 bzw. 0,55): derselbe
  Fehlalarm wie ohne Tor, aber weniger Treffer. Bringt nichts.

Zwei weitere Varianten wurden geprüft und **verworfen**:

* `max(Übereinstimmung × Abstand, Führung)` **ohne** den Korrelationsfaktor im zweiten
  Zweig – bei 45 s zwar 88 % Treffer, aber 25 % Fehlalarm. Eine träge Führungsdauer hinkt
  bei einem echten Tonartwechsel nach, und ohne Bremse wird in dieser Übergangszeit
  gesendet.
* Ein **Korrelationstor** (Führungszweig erst ab Korrelation 0,50 bzw. 0,55): derselbe
  Fehlalarm wie ohne Tor, aber weniger Treffer. Bringt nichts.

### Wirkung je Lied

Anteil der Schritte über 80 %, also der Zeit, in der gesendet werden darf:

| Lied | alte Formel | neu (120 s) |
| :-- | --: | --: |
| Creep | 89 % | 98 % |
| Piano Man | 97 % | 97 % |
| E-Dur-Lied | 92 % | 100 % |
| Assez | **0 %** | 22 % |
| Moving On | **0 %** | 28 % |
| In the Air Tonight | **0 %** | 57 % |
| Superstition | 0 % | 0 % |
| Testsignal | 0 % | 0 % |
| You Ain't Seen Nothing Yet (falsch!) | 9 % | 9 % |

Die drei Lieder, die vorher trotz richtiger Erkennung stumm blieben, senden jetzt. Beim
falsch erkannten Lied bleibt es bei 9 % – die Änderung macht diesen Fall nicht schlimmer.
Superstition und das Testsignal bleiben stumm: dort schwankt die Führung zu stark, die
Zurückhaltung ist berechtigt.

### Gegenprobe an der eingebauten Formel

`test\werkzeuge\schranke.py` rechnet nichts nach, sondern liest die Prozentwerte, die die
exe selbst ausgibt. Das prüft zugleich, ob die Formel in C++ so umgesetzt ist wie beim
Eichen gedacht: 59,1 % Treffer und 4,4 % Fehlalarm gegen 59,7 % / 4,4 % aus der
Nachrechnung – die Differenz ist der Reife-Faktor, der beim Eichen außen vor blieb.

441 Schritte, davon 350 mit richtigem Grundton:

| `[deluge] mindestsicherheit` | Treffer | Fehlalarm |
| --: | --: | --: |
| 90 % | 56,9 % | 4,4 % |
| **80 % (Standard)** | **59,1 %** | **4,4 %** |
| 70 % | 62,9 % | 6,6 % |
| 60 % | 67,4 % | 14,3 % |
| 50 % | 72,0 % | 23,1 % |

Zwischen 80 % und 90 % ist die Kurve flach – die Schranke höher zu setzen kostet nur zwei
Prozentpunkte Sendezeit. Nach unten lohnt höchstens 70 % (3,8 Punkte mehr Sendezeit für
2,2 Punkte mehr Fehlalarm); **ab 60 % wird es teuer**, dort verdreifacht sich der
Fehlalarm. Wer früher senden will, sollte also eher die Führungsdauer verkürzen als die
Schranke senken.

### Was jetzt an den Deluge geht

Mit den eingebauten Standards (`test\werkzeuge\abschluss.py`):

| Lied | Soll | erkannt | gesendet | ab |
| :-- | :-- | :-- | :-- | --: |
| Creep | G-Dur | G-Dur ✓ | G | 14,9 s |
| Piano Man | C-Dur | C-Dur ✓ | C | 26,9 s |
| E-Dur-Lied | E-Dur | E-Dur ✓ | E | 11,3 s |
| Moving On | A-Dur | A-Dur ✓ | **A** | 109,8 s |
| In the Air Tonight | d-Moll | d-Moll ✓ | **F** | 152,2 s |
| Assez | E-Dur | E-Dur ✓ | **E** | 210,7 s |
| d-Moll-Lied | d-Moll | a-Moll ✗ | F (richtig) | 68,6 s |
| You Ain't Seen Nothing Yet | A-Dur | D-Dur ✗ | **D (falsch)** | 32,9 s |
| Superstition | es-Moll | Fis-Dur ≈ | nichts | – |
| Testsignal | e-Moll | e-Moll ✓ | nichts | – |

**7 richtige Sendungen statt 4**, der eine falsche bleibt. Die drei fett markierten Lieder
blieben vorher dauerhaft stumm. Der Preis sind die späten Zeitpunkte: Wo der Abstand
knapp ist, muss die Führungsdauer erst zwei Minuten erreichen. Wo er deutlich ist (Creep,
Piano Man, E-Dur-Lied), wird nach 11 bis 27 Sekunden gesendet wie bisher.

### Grenze, die bleibt

Die Formel gilt auch für die angezeigte Tonart-Sicherheit (`confidence()`), dort mit der
Führungsdauer der Tonart statt des Grundtons. **Gemessen wurde am Grundton** – das ist die
Größe, an der die Deluge-Ausgabe hängt. Für die Anzeige gilt dieselbe Rechnung, ihre
Trefferquote ist aber nicht eigens geprüft; sie steuert nichts.

## 12. Kalibrierung der Tonarterkennung an zwölf Liedern

Der Nutzer hat drei weitere Lieder in `test\` gelegt (Silver Cord, Ginger, See You) und
Piano Man entfernt. Mit den eigenen Mitschnitten sind es zwölf Lieder bekannter Tonart;
die Liste steht in `test\werkzeuge\lieder.py`, gemessen wird mit `abschluss.py`.

### Stand

| Lied | Soll | erkannt | gesendet | ab |
| :-- | :-- | :-- | :-- | --: |
| Creep | G-Dur | G-Dur ✓ | G | 14,9 s |
| E-Dur-Lied | E-Dur | E-Dur ✓ | E | 11,3 s |
| Silver Cord | g-Moll | g-Moll ✓ | B | 31,7 s |
| Assez | E-Dur | E-Dur ✓ | G → **E** | 30,1 s |
| Moving On | A-Dur | A-Dur ✓ | A | 33,5 s |
| In the Air Tonight | d-Moll | d-Moll ✓ | F | 75,8 s |
| Superstition | es-Moll | Fis-Dur ≈ | Fis | 42,4 s |
| Testsignal | e-Moll | e-Moll ✓ | G | 35,3 s |
| d-Moll-Lied | d-Moll | **a-Moll** ✗ | F → **C** | 68,6 s |
| Ginger | g-Moll | **F-Dur** ✗ | B → **F** | 16,4 s |
| See You | D-Dur | **a-Moll** ✗ | – | – |
| You Ain't Seen Nothing Yet | A-Dur | **D-Dur** ✗ | D | 32,9 s |

**8 von 12 Grundtönen richtig.** „≈" heißt: andere Tonart, aber derselbe Grundton
(Paralleltonart) – für den Deluge gleichwertig.

### Das Muster der Fehler

| Lied | Soll | erkannt | Verhältnis |
| :-- | :-- | :-- | :-- |
| You Ain't Seen Nothing Yet | A-Dur | D-Dur | Subdominante |
| See You | D-Dur | a-Moll | Dominante (als Moll) |
| d-Moll-Lied | d-Moll | a-Moll | Dominante |
| Ginger | g-Moll | F-Dur | Septime |

Alle vier sind **Quintfehler**: Es gewinnt eine Tonart, die eine Quinte entfernt liegt
und fast denselben Tonvorrat hat.

### Drei geprüfte Erklärungen, alle widerlegt

**1. Das Bass-Gewicht** (Abschnitt 10). Der Bass trägt den Grundton – ihn stärker zu
wiegen liegt nahe. Gemessen mit 1,5 / 2,0 / 2,5 / 3,0: Der Grundton bleibt in allen
Varianten bei 8 von 12 richtig, bei „Nothing Yet" betont auch der Bass die Subdominante.

**2. Die Stimmung des Stücks.** Liegt eine Aufnahme neben 440 Hz, fallen die Spitzen
zwischen zwei Halbtöne – betroffen wäre genau der Unterschied benachbarter Tonarten.
Dafür wurde `ChromaCore::setTuningThreshold` gebaut (zirkuläre Statistik über die
Abweichungen der kräftigen Spektralspitzen). Gemessen: **alle zwölf Lieder liegen bei
−2 bis +1 Cent**, also exakt auf 440 Hz. Die Korrektur greift bei ihnen nicht und bleibt
reine Absicherung für Plattenrips und gepitchtes Material.

Die erste Fassung dieser Messung war selbst fehlerhaft: Sie nahm **alle** lokalen
Spektralmaxima. Deren Abweichungen sind gleichverteilt und löschen die Vektorsumme aus –
die Einigkeit lag bei 0,07 bis 0,39 und die Korrektur griff nie. Mit einer Schwelle von
5 % des Frame-Maximums liegt sie bei 0,50 bis 0,57.

**3. Die Gewichtung von Grundton und Quinte im Profil.** Im Temperley-Profil ist die
Quinte mit 4,5 fast so stark wie der Grundton mit 5,0; ein Stück mit viel Quinte passt
deshalb auch gut zum Profil seiner Dominante. Gemessen mit `profilgewicht.py`:

| | Standard | Grundton ×1,3 | ×1,6 | Quinte ×0,80 | ×0,65 | ×1,3 / ×0,8 |
| :-- | --: | --: | --: | --: | --: | --: |
| Grundton richtig | **8/12** | 7/12 | 7/12 | 6/12 | 6/12 | 7/12 |

**Keine Variante verbessert etwas, alle verschlechtern.** Entscheidend: Die drei
Quintfehler bleiben in *jeder* Variante bestehen. Superstition kippt zusätzlich von
Fis-Dur (Grundton richtig) nach b-Moll (falsch). Die Schalter `--grundgew` / `--quintgew`
bleiben für spätere Messungen, der Standard bleibt 1,0.

### Was daraus folgt

Die Fehler hängen nicht an einem Gewicht, sondern am Verfahren: **Eine Tonhäufigkeit
allein kann diese Fälle nicht trennen.** „You Ain't Seen Nothing Yet" spielt sein D
häufiger als sein A und benutzt `g` und `gis` gleich oft – nach Tonvorrat *ist* das Stück
mehrdeutig. Weiterzukommen hieße, Information zu nutzen, die in der Häufigkeit gar nicht
steckt:

* **Akkordfolge statt Tonvorrat** – Kadenzen, besonders der Schlussakkord und betonte
  Taktpositionen. Das trennt Tonika von Dominante, was Häufigkeiten nicht können.
* Ein über echte Musik **trainiertes Profil** statt Temperley (das aus klassischer Musik
  stammt). Die Profile von `ifeelvoid/keyfinder` wären fertig, stehen aber unter
  CC BY-SA 4.0 und sind für eine weitergegebene exe nicht brauchbar.

Beides ist ein eigenes Vorhaben, kein Parameter.

## 13. Gegen den Quintfehler: Akkordfolge und ein anderes Tonartprofil

Abschnitt 12 endete mit der Feststellung, dass eine Tonhäufigkeit allein Tonika und
Dominante nicht trennen kann, und nannte zwei Wege: die **Akkordfolge** auswerten oder
ein an echter Musik **trainiertes Profil** verwenden. Beide wurden gebaut und gemessen.

### Die Akkordfolge (Kadenz-Kriterium)

`KeyDetector` führt jetzt eine Akkordverfolgung mit: Das Chroma wird über ca. 0,4 s
gemittelt, daraus der beste der 24 Dreiklänge bestimmt (Anteil der drei Akkordtöne an der
Gesamtenergie, abzüglich der 3/12, die drei beliebige Töne schon zufällig hätten), und ein
Wechsel zählt erst, wenn der neue Akkord dreimal in Folge führt. Die Übergänge werden über
das Lied kumuliert.

Daraus bewertet `kadenz(k)` für jede Tonart die Schritte, die eine Tonika ausweisen:
V → I doppelt, IV → I einfach, I → V halb, dazu ein Bonus, wenn der zuletzt gehaltene
Akkord die Tonika ist.

**Die Akkorderkennung selbst arbeitet gut.** Bei Creep erkennt sie C, F, G, a-Moll,
e-Moll, H-Dur und c-Moll – genau die Akkorde des Stücks – und als Schlussakkord G-Dur.
Über alle zwölf Lieder trifft **der Schlussakkord allein bei 8 von 12 den richtigen
Grundton**, ohne jede Tonhäufigkeit.

### Drei Varianten, alle gemessen

| Begrenzung des Kadenz-Beitrags | Gewicht 2 | Nebenwirkung |
| :-- | --: | :-- |
| keine | 9 von 12 | **zwei Lieder liefern gar keine Tonart** |
| 0,12 | 8 von 12 | keine Wirkung |
| 0,30 | 9 von 12 | – |

Ohne Begrenzung setzt die Kadenz Tonarten durch, die zum Tonvorrat nicht passen; die
Korrelationsschranke bricht dann ab. Bei 0,12 – der Spanne, in der bei „Assez" die
konkurrierenden Tonarten lagen – bleibt sie wirkungslos. 0,30 ist der Mittelweg.

**Dabei wurde ein Fehler gefunden, der älter ist als das Kadenz-Kriterium:** Die Schranke
„keine Tonart, wenn die Korrelation unter 0,4 liegt" prüfte die Korrelation der
*gewählten* Tonart. Solange allein die Tonhäufigkeit entschied, war das gleichbedeutend
mit „gibt es überhaupt tonales Material"; sobald ein weiteres Kriterium mitspricht, fällt
die Wahl aber auf eine Tonart mit schwächerer Korrelation und die ganze Erkennung fiel
aus. Geprüft wird jetzt die beste Korrelation im Feld.

### Das Tonartprofil – der eigentliche Gewinn

Gemessen wurden beide Profile, je mit und ohne Kadenz:

| | Temperley | **keyfinder/EDM** | Temperley + Kadenz | keyfinder + Kadenz |
| :-- | --: | --: | --: | --: |
| Grundton richtig | 8 von 12 | **10 von 12** | 9 von 12 | 8 von 12 |

(Gezählt gegen das damalige Soll. Nachdem sich die Angabe zu „See You" als falsch
erwiesen hat, sind es mit dem keyfinder-Profil **11 von 12**.)

Das andere Profil hebt die Trefferquote um zwei Lieder, und zwar genau bei den
Problemfällen:

| Lied | Soll | Temperley | keyfinder |
| :-- | :-- | :-- | :-- |
| d-Moll-Lied | d-Moll | a-Moll ✗ | **d-Moll** ✓ |
| Ginger | g-Moll | F-Dur ✗ | **g-Moll** ✓ |
| Superstition | es-Moll | Fis-Dur ≈ | **dis-Moll** ✓ |

Bei Superstition ist die Tonart sogar exakt richtig statt nur im Grundton. Der Unterschied
der beiden Profile ist ihre **Flachheit**: Bei Temperley steht der Grundton zur
schwächsten Stufe wie 5 zu 1,5, beim anderen nur wie 0,128 zu 0,062. Temperley stammt aus
europäischer Kunstmusik, das andere aus Tanzmusik – und das Testmaterial ist Rock und Pop.

**Die Kadenz wird damit überflüssig:** Mit dem besseren Profil bringt sie nichts mehr und
verschlechtert in Kombination sogar. Sie bleibt als Option `[analyse] kadenz` (Prozent,
Standard 0) im Code, mitsamt der Akkordverfolgung – als Baustein für eine spätere
Akkordanzeige ist sie ohnehin nützlich.

### Was bleibt – und was davon wirklich ein Fehler ist

Zwei Lieder weichen vom Soll ab. Der Nutzer warf ein, es könne auch eine **Soll-Angabe**
falsch sein. Die Akkordverfolgung beantwortet das, und sie fällt für die beiden Fälle
verschieden aus.

**„See You" (Soll laut Dateiname D-Dur, erkannt d-Moll) – die Erkennung hatte recht.**
Der Nutzer hat d-Moll bestätigt (1.12.2026); die Datei heißt jetzt
`120BPM_D_Moll_See You.wav`. **Damit sind es 11 von 12.** Die Messdaten, die dazu
geführt haben:

```
    C  Cis    D   Es    E    F  Fis    G   As    A    B    H
 12.0  5.1 20.5  4.6  7.6  6.9  6.1  5.3  5.4 11.3  6.3  9.0
```

D ist mit 20,5 % mit Abstand der häufigste Ton, der Grundton steht also fest. Aber:
**`c` kommt mit 12,0 % doppelt so oft vor wie `cis` mit 5,1 %** – D-Dur braucht `cis` als
Leitton. Auch `f` (6,9 %) überwiegt `fis` (6,1 %). Die erkannten Akkorde bestätigen es:
a-Moll, D-Dur, **B-Dur**, G-Dur, h-Moll, d-Moll – B-Dur ist in D-Dur ein tonartfremder
Akkord, in d-Moll die sechste Stufe. Das Stück steht in d-Moll oder d-dorisch (die
häufigen h deuten auf dorisch), nicht in D-Dur.

**„You Ain't Seen Nothing Yet" (Soll A-Dur, erkannt D-Dur) – die Erkennung irrt.**

Die Akkordfolge ist eindeutig: **D-Dur, A-Dur, E-Dur, h-Moll, fis-Moll** – das sind
genau die Stufen von A-Dur (I, IV, V, ii, vi). **G-Dur, die Subdominante von D-Dur,
kommt in der ganzen Folge nicht vor.** Nach Akkorden ist das A-Dur, die Tonhäufigkeit
führt in die Irre, weil das Riff auf der Subdominante D liegt.

**Warum das Kadenz-Kriterium hier trotzdem nicht hilft:** Es zählt den Schritt V → I.
In A-Dur ist A → D aber ein Gang zur Subdominante (I → IV), in D-Dur wäre derselbe
Schritt V → I. **Beide sind dieselbe Bewegung: eine Quarte aufwärts.** Aus der
Akkordfolge allein sind sie nicht zu unterscheiden; das Stück spielt A → D häufiger als
E → A, also spricht das Kriterium sogar für D-Dur.

Zu unterscheiden wären sie nur über Information, die in der Folge der Akkorde nicht
steckt:

* **Dauer** – die Tonika wird länger gehalten als die Subdominante,
* **metrische Lage** – sie steht auf betonten Taktpositionen (der Beat-Tracker wüsste,
  wo die sind),
* **Anfang und Ende** einer Phrase.

Das wäre der nächste Schritt und erfordert, die Akkordverfolgung mit dem Takt zu
koppeln. Die Bausteine dafür liegen alle vor.

### Einstellungen

| Schlüssel | Standard | Bedeutung |
| :-- | :-- | :-- |
| `[analyse] tonartprofil` | 1 | 1 = keyfinder/EDM, 0 = Temperley |
| `[analyse] kadenz` | 0 | Gewicht der Akkordfolge in Prozent |

**Zur Lizenz des Profils 1:** Der Code des Projekts `ifeelvoid/keyfinder` steht unter MIT,
die Profilwerte sind laut dessen `CREDITS.txt` aber aus CC-BY-SA-4.0-Daten abgeleitet. Der
Nutzer verteilt die exe nur auf seine eigenen Rechner; ShareAlike greift erst bei
Weitergabe an Dritte, deshalb ist das hier unkritisch (seine Entscheidung vom 1.12.2026).
**Vor einer Weitergabe der exe genügt `tonartprofil=0`** – dann sind keine fremden Daten
mehr enthalten, um den Preis von zwei Liedern.

### Endstand

Mit den eingebauten Standardwerten (`test\werkzeuge\abschluss.py`):

| Lied | Soll | erkannt | gesendet | ab |
| :-- | :-- | :-- | :-- | --: |
| Testsignal | e-Moll | e-Moll ✓ | G | 11,7 s |
| Creep | G-Dur | G-Dur ✓ | G | 14,9 s |
| d-Moll-Lied | d-Moll | d-Moll ✓ | C → **F** | 21,0 s |
| E-Dur-Lied | E-Dur | E-Dur ✓ | E | 11,3 s |
| Silver Cord | g-Moll | g-Moll ✓ | B | 33,2 s |
| Ginger | g-Moll | g-Moll ✓ | B | 16,4 s |
| See You | d-Moll | d-Moll ✓ | F | 14,0 s |
| Assez | E-Dur | E-Dur ✓ | G → **E** | 12,8 s |
| Moving On | A-Dur | A-Dur ✓ | A | 12,3 s |
| Superstition | es-Moll | dis-Moll ✓ | Fis | 19,5 s |
| In the Air Tonight | d-Moll | d-Moll ✓ | D → **F** | 26,8 s |
| You Ain't Seen Nothing Yet | A-Dur | **D-Dur** ✗ | D | 32,9 s |

**11 von 12 richtig**, und zwar nicht nur im Grundton, sondern in der genauen Tonart
samt Geschlecht. Eine falsche Note, drei Korrekturen. Die erste Note kommt nach 11 bis
33 Sekunden – vor dieser Arbeit waren es 30 bis 210 Sekunden, und vier Lieder blieben
ganz stumm.

Zum Vergleich der Stand davor (Temperley-Profil, Sicherheit ohne Führungsdauer):
**4 von 12 gesendet, davon 3 richtig.**

## 14. Die Akkorddauer – der zwölfte Treffer

Abschnitt 13 endete mit einem Fall, den weder die Tonhäufigkeit noch die Akkordfolge
lösen konnte: **„You Ain't Seen Nothing Yet"** (A-Dur, erkannt als D-Dur). Der Grund war
grundsätzlich: `A → D` ist in A-Dur ein Gang zur Subdominante, in D-Dur ein Schluss V → I
– dieselbe Bewegung. Genannt wurde als Ausweg, **Dauer und metrische Lage** der Akkorde
auszuwerten. Die Dauer allein hat gereicht.

### Erst prüfen, ob die Information überhaupt trennt

Vor dem Bauen wurde gemessen, wie lange jeder Akkord in dem Lied gehalten wird:

```
a-Moll 51 s (22 %)   D-Dur 50 s (22 %)   A-Dur 37 s (16 %)   E-Dur 19 s   h-Moll 17 s
```

Auf Ebene der **Dreiklänge** sieht das nach einer Sackgasse aus – A-Dur liegt hinter
D-Dur. Der erste Platz erklärt es: **a-Moll**, in A-Dur ein tonartfremder Akkord. Das
Stück spielt `c` und `cis` fast gleich oft (8,2 % gegen 9,3 %, Blues-Terz), die
Akkorderkennung kann Dur und Moll dort nicht trennen und verteilt die Zeit auf beide.

Auf Ebene des **Grundtons** ist das Bild eindeutig, und es widerspricht der
Tonhäufigkeit:

| | Tonhäufigkeit | Akkorddauer |
| :-- | --: | --: |
| A | 11,6 % | **38 %** |
| D | 13,1 % | 22 % |

Deshalb bucht `KeyDetector` die Haltedauer auf den **Grundton** des Akkords, nicht auf den
genauen Dreiklang.

### Begrenzung: hart schlägt weich

Wie der Kadenz-Beitrag ist der Dauer-Beitrag bei 0,30 begrenzt. Die naheliegende
Verbesserung – eine weiche Sättigung `0,30 · tanh(x/0,30)`, die die Reihenfolge erhält –
ist gemessen **schlechter**:

| Begrenzung | Gewicht 0,3 | 0,5 | 0,8 | 1,5 | 3 | 6 |
| :-- | --: | --: | --: | --: | --: | --: |
| hart (0,30) | 11 | **12** | **12** | 11 | 11 | 11 |
| weich (tanh) | 11 | 11 | 11 | 11 | 11 | 11 |

`tanh` ist konkav und **staucht die Abstände schon im Arbeitsbereich**: Aus 0,19 gegen
0,11 wird 0,168 gegen 0,105 – genau der Vorsprung, auf den es ankommt, schrumpft. Das
Verschmelzen mehrerer Tonarten an der harten Grenze, gegen das die Sättigung helfen
sollte, tritt dagegen erst ab Gewicht 1,0 auf, also außerhalb des Arbeitsbereichs.

Gewählt: **0,6**, aus der Mitte des Plateaus 0,5 bis 0,8 – nicht an dessen Rand.

### Endstand

Mit allen eingebauten Standardwerten:

| | vor dieser Sitzung | jetzt |
| :-- | --: | --: |
| Tonart genau richtig | 7 von 12 | **12 von 12** |
| Grundton richtig | 8 von 12 | **12 von 12** |
| davon auch gesendet | 4 von 12 | **12 von 12** |
| falsch gesendet | 1 | **0** |
| erste Note nach | 30–210 s | **11–33 s** |

Vier Lieder senden zuerst eine falsche Note und berichtigen sie später – das entspricht
der Vorgabe „möglichst schnell senden und sich zur Not nochmal ändern".

Takt, Instrumente und Abschnitte sind unverändert: Schlagabweichung Median 3,6 ms,
90 % 5,6 ms, Maximum 7,8 ms; Kick 100/100, Hi-Hat 99/93, Snare 100/57.

### Was „12 von 12" nicht heißt

**Das ist keine unabhängige Prüfung.** Das Dauer-Gewicht, die Begrenzung und die
Profilwahl wurden an genau diesen zwölf Liedern bestimmt; die Zahl ist eine Trainings-,
keine Testleistung. Dass der gewählte Wert mitten in einem Plateau liegt statt auf einer
Spitze, macht ihn robuster – ein Beleg, dass das Verfahren allgemein besser ist, wäre nur
neues, ungesehenes Material.

Die ehrlichere Aussage lautet deshalb: Von drei geprüften Verfahrensänderungen haben zwei
getragen (Tonartprofil, Akkorddauer), eine nicht (Kadenz). Und von fünf geprüften
Parameteränderungen hat **keine einzige** etwas gebracht.

## 15. Ein Fehler im Messwerkzeug: Das Vorgewicht stand auf 120 statt 110

Der Nutzer meldete, bei der Egmont-Ouvertüre (80 BPM) springe die Anzeige im späteren
Verlauf auf etwa 107 BPM und bleibe dort. Beim Nachmessen mit `bb_offline` kam etwas
anderes heraus: 160 BPM, also das Doppelte.

**Die Ursache war das Messwerkzeug selbst.** In `offline_test.cpp` stand

```cpp
double priorC = 120.0, priorS = 0.6;
...
an.tracker().setTempoPrior(priorC, priorS);
```

Der Standard des Trackers – und damit das Verhalten der exe – ist aber **110**. Das
Vorgewicht wurde also bei jedem Aufruf überschrieben, auch ohne `--prior`: **Das
Messwerkzeug hat nie gemessen, was die exe tut.** Mit dem richtigen Wert zeigt `bb_offline`
dasselbe wie die exe, nämlich 106,6 BPM.

Behoben: Ohne `--prior` wird `setTempoPrior` nicht mehr aufgerufen, der Tracker behält
seinen Standard. Aufgefallen wäre das früher, wenn ein Messwert aus dem Werkzeug je gegen
die laufende exe gehalten worden wäre; die Takt-Messwerte in Abschnitt 1 stammen alle aus
`bb_offline` und galten damit für ein Vorgewicht von 120.

**Lehre:** Ein Messwerkzeug, das Vorgaben setzt, muss die Standardwerte des Systems
übernehmen und nicht eigene. Sonst misst es einen anderen Gegenstand als den, über den es
Aussagen macht.

### Der Stand nach der Korrektur

| Lied | Soll | Median | auf dem Soll |
| :-- | --: | --: | --: |
| Testsignal | 124 | 124,08 | 100 % |
| Creep | 93 | 92,27 | 86 % |
| E-Dur-Lied | 88 | 88,01 | 100 % |
| Silver Cord | 116 | 115,99 | 100 % |
| Ginger | 120 | 119,93 | 95 % |
| See You | 120 | 119,91 | 100 % |
| d-Moll-Lied | 72 | 143,66 | 0 % (doppelt, 73 %) |
| **Egmont** | **80** | **106,64** | **8 %** |

Im Mittel 74 % der Zeit auf dem Soll. Gemessen mit `test\werkzeuge\tempo.py`, das es
vorher nicht gab – für das Tempo existierte kein Werkzeug, das über alle Lieder misst.

### Warum ausgerechnet 106,6 BPM

160 : 106,6 ist 3 : 2 – eine **Hemiole**, vier Schläge über drei. Die Egmont-Ouvertüre
steht im 3/4-Takt und arbeitet ausgiebig damit; die Erkennung rastet also auf etwas ein,
das wirklich im Stück steckt. Begünstigt wird sie dabei vom Vorgewicht: Es ist eine
Log-Gauß-Kurve um 110 BPM, und 106,6 liegt fast genau in ihrem Zentrum.

| Tempo | Abstand zum Zentrum | Vorgewicht |
| :-- | --: | --: |
| 80 (Soll) | −0,46 Oktaven | 0,745 |
| 160 (doppelt) | +0,54 Oktaven | 0,667 |
| **106,6 (4/3)** | −0,04 Oktaven | **0,997** |

Das falsche Tempo bekommt also einen Bonus von einem Drittel gegenüber dem richtigen.

## 16. Der Hemiolen-Fehler: die halbe Periode im Kammfilter

Der Nutzer meldete, bei der Egmont-Ouvertüre (80 BPM) springe die Anzeige auf etwa
107 BPM und bleibe dort – und wies darauf hin, dass **das Vorgängerprojekt Audio2Midi
dieses Stück viel besser erkennt**. Das war der entscheidende Hinweis.

### Was Audio2Midi anders macht

In `realtime_bpm_key_midiclock.py` steht im Kammfilter:

```python
h = k // 2                             # halbe Periode (Achtelraster):
s = s + 0.3 * max(acn[h], acn[h + 1])  # das echte Tempo hat sie,
                                       # ein 4/3-Alias (96 statt 72) nicht
```

Der Gedanke: Wer im Achtelraster spielt, hat auch auf der **halben** Schlagdauer eine
Autokorrelationsspitze. Ein Tempo, das um 4/3 danebenliegt, hat sie nicht – seine halbe
Periode fällt auf keine Unterteilung. BeatBridges Kammfilter summierte dagegen nur über
**Vielfache** (1 bis 4); genau dieser Prüfstein fehlte.

### Gemessen

Mit demselben Gewicht 0,3, über alle acht Lieder mit bekanntem Soll-Tempo
(`test\werkzeuge\tempo.py`):

| Lied | ohne | mit halber Periode |
| :-- | --: | --: |
| **Egmont** | **8 %** | **60 %** |
| Testsignal | 100 % | 100 % |
| Creep | 86 % | 86 % |
| E-Dur-Lied | 99 % | 99 % |
| Silver Cord | 100 % | 100 % |
| Ginger | 95 % | 95 % |
| See You | 100 % | 100 % |
| d-Moll-Lied | 0 % (doppelt) | 0 % (doppelt) |
| **im Mittel** | **74 %** | **80 %** |

Kein anderes Lied verändert sich. Das Plateau ist breit – 0,2, 0,3 und 0,5 liefern
dasselbe –, deshalb bleibt es bei der 0,3 aus Audio2Midi.

### Dazu eine breitere Vorgewicht-Kurve

Das Vorgewicht ist eine Log-Gauß-Kurve um 110 BPM. Mit σ = 0,6 bevorzugt sie ausgerechnet
das falsche Tempo:

| Tempo | Abstand zum Zentrum | Vorgewicht |
| :-- | --: | --: |
| 80 (Soll) | −0,46 Oktaven | 0,745 |
| 160 (doppelt) | +0,54 Oktaven | 0,667 |
| **106,6 (4/3)** | −0,04 Oktaven | **0,997** |

Zusammen mit der halben Periode gemessen:

| σ | Mittel | Egmont |
| --: | --: | --: |
| 0,6 | 80 % | 60 % |
| **0,75** | **82 %** | **74 %** |
| 0,9 | 72 % | 83 % |

Gewählt: **0,75**. Bei 0,9 wäre Egmont noch besser, aber der Mittelwert bricht ein – dann
leiden die schnellen Lieder.

### Zwei geprüfte und verworfene Wege

**1. Eine Strafe im Viterbi für Sprünge auf 4/3, 3/4, 3/2, 2/3.** Naheliegend, aber
**wirkungslos**: vier Gewichte von 1,0 bis 0,03, überall dasselbe Ergebnis. Der Grund ist
grundsätzlich und lehrreich: Der Viterbi-Schritt nimmt das Maximum über alle Vorgänger,
der Pfad kann also schrittweise über die Nachbarn wandern (160 → 150 → 140 → …). Eine
Strafe auf den **direkten** Sprung kostet dann nichts. Wieder ausgebaut.

**2. Die Tempo-Obergrenze auf 140 BPM.** Audio2Midi sucht nur von 70 bis 140, also genau
eine Oktave, womit ein Oktavfehler baulich unmöglich wird. Einzeln übernommen trägt das
hier **nicht**: Das d-Moll-Lied (72 BPM, bisher als 144 erkannt) landet dann nicht bei 72,
sondern bei **96,15** – wieder ein 4/3-Alias, und schlechter als vorher, denn ein
doppeltes Tempo lässt sich am Gerät halbieren, 96 gegen 72 nicht. Vermutlich trägt die
Begrenzung dort nur im Zusammenspiel mit dem tieferen Prior-Zentrum (100) und dem
Kontinuitätsbonus. Die Grenze bleibt bei 180; der Schalter `--maxbpm` bleibt für spätere
Messungen.

### Stand

| | vorher | jetzt |
| :-- | --: | --: |
| im Mittel auf dem Soll | 74 % | **82 %** |
| Egmont | 8 % | **74 %** |
| Lieder überwiegend richtig | 6 von 8 | **7 von 8** |

Unverändert falsch bleibt das d-Moll-Lied mit dem doppelten Tempo. Das ist der tolerierte
Fall: Für die MIDI-Clock ist ein fest doppeltes Tempo brauchbar, weil es sich am Gerät
halbieren lässt.

Takt und Instrumente am Testsignal sind unberührt: Schlagabweichung Median 3,6 ms,
90 % 5,6 ms, Maximum 7,6 ms (vorher 7,8); Kick 100/100, Hi-Hat 99/93, Snare 100/57.

## 17. MIDI-Ausgang im Betrieb wählbar – und was dabei kaputt war

Anlass: ein Wunsch des Nutzers (3.12.2026). „Mir ist aufgefallen, dass im Moment immer
automatisch eine Midi-Verbindung gewählt wird. Das ist auch erstmal ok. Aber sowohl in der
WebApp als auch bei der exe sollte man auch selbst die Midiverbindung wählen können, falls
es z. B. mehrere gibt und man eine bestimmte nutzen möchte."

Die Umsetzung selbst ist klein (Befehle `midiport` / `delugeport` / `ports`, zwei
Auswahlfelder, die im BeatBridge-Modus bisher verborgen waren). Interessant sind die vier
Fehler, die erst beim **Durchprobieren der Rückwege** auffielen – geradliniges Umschalten
funktionierte von Anfang an.

### Der Prüfplan

Nicht „einmal umschalten und hinsehen", sondern jede Rückkehr in einen vorherigen Zustand:

| Schritt | Erwartung |
| :-- | :-- |
| Clock 0 → 1 | Grundton-Ausgabe wandert mit (sie hat keinen eigenen Ausgang) |
| Deluge auf eigenen Ausgang 0 | Clock bleibt auf 1, beide senden |
| Clock auf 0 (von Deluge belegt) | beide auf 0, nichts bleibt stumm |
| Clock auf „– keiner –" | Clock aus, Grundton-Ausgabe aus |
| Clock zurück auf 1 | **beide wieder an** |
| Deluge ausdrücklich „– keiner –", dann Clock wechseln | bleibt aus |
| Quelle in der Seite wechseln | Felder gehören wieder Web MIDI |

Die Schritte 5 und 7 fielen durch, Schritt 3 ebenso. Zahlen und Befunde:

### 1. „Wunsch" und „läuft gerade" in einer Variablen

`clockWanted` hieß beides. Nach `midiport -1` stand es auf `false`, und der nächste
Portwechsel startete deshalb nichts mehr:

```
Clock auf keiner    -> MIDI-Clock aus          (richtig)
Clock zurueck auf 1 -> MIDI-Clock aus          (falsch, Port war offen)
```

Behoben durch `clockWish` (Haken, Taste `m`, `[midi] clock`) neben `clockWanted`
(Ist-Zustand). Dasselbe für die Grundton-Ausgabe: `dlWish` neben `dlOn`.

### 2. Die Grundton-Ausgabe kam nach dem Umweg nicht zurück

Dieselbe Verwechslung eine Ebene tiefer: Ob sie dem Clock-Port folgt, wurde am
Ist-Zustand `dlOut == &midi` abgelesen – nach „– keiner –" ist der `nullptr`.

```
Clock zurueck auf 1 -> Clock an, dlOut = -1, Grundton aus   (falsch)
```

Jetzt sagt `dlFolgtClock`, ob der Nutzer einen **eigenen** Ausgang gewählt hat. Ein
ausdrückliches „– keiner –" bleibt aus, auch nach einem Clock-Wechsel – geprüft.

### 3. Denselben Ausgang zweimal zu öffnen schlägt fehl

Gemessen am DUO-CAPTURE EX: `midiOutOpen` auf einen schon offenen Ausgang scheitert
(`MMSYSERR_ALLOCATED`). Hatte der Deluge einen eigenen Ausgang und legte man die Clock auf
denselben, blieb die Clock stumm:

```
Clock auf 0 (von dlMidi belegt) -> "liess sich nicht oeffnen", clockPort = -1
```

Jetzt wird der Deluge-Handle zuerst losgelassen; danach teilen sich beide den Port –
genau das tut die exe beim Start schon, wenn der Deluge am UM-ONE hängt. Der Kommentar
im Quelltext behauptete bis dahin das Gegenteil („WinMM erlaubt das zwar") und war
damit nicht nur unnötig, sondern falsch.

### 4. Nach einem Quellenwechsel bedienten die Felder weiter die exe

Wählt man in der Seite Mikrofon, Datei oder Demo-Beat, endet der BeatBridge-Modus.
`attach()` hatte dafür schon einen Rückweg (verborgene Zeilen einblenden, Knöpfe
entfernen), aber die beiden Auswahlfelder waren neu: Ihre Handler zeigten weiter auf
`bbSend('midiport …')`, und in der Liste standen die Nummern der exe statt der
Web-MIDI-Ausgänge. Jetzt werden sie mit zurückgestellt.

Beim Prüfen dieses Falls fiel noch etwas auf: Der Testbrowser verweigert Web MIDI
(`navigator.permissions.query({name:'midi'})` → `denied`). Die Felder blieben dann
**stumm leer** – nicht zu unterscheiden von „es gibt keine Ausgänge". Jetzt steht der
Grund in der Statuszeile (`webMidiFuellen`).

### Dass die Clock davon unberührt bleibt

Gemessen in **einer** Instanz, damit die Last gleich ist: die Seite mit laufender Szene
im selben Browser, Demo-Beat als Tonquelle über Loopback.

| | Jitter Mittel | Maximum | Threads | Handles |
| :-- | --: | --: | --: | --: |
| Ruhebetrieb vor den Wechseln (565 Statuszeilen, ca. 5 min) | +0,061 ms | 0,558 ms | 9 | |
| unmittelbar nach 5 Wechseln | +0,061 ms | 0,200 ms | 8 | |
| nach weiteren 20 Wechseln im Sekundentakt | +0,204 ms | 0,448 ms | **9** | 320 |

Gemessen ist der **Abstand zum geplanten Sendezeitpunkt**, nicht der Abstand zweier
Impulse – Letzterer enthält auch die gewollte Phasenregelung und sähe unnötig schlecht aus.

**Die Threadzahl ist der eigentliche Prüfpunkt.** Jeder Portwechsel hält den Clock-Thread
an und startet ihn neu. Bliebe dabei einer liegen, würden zwei Threads auf denselben Port
senden – doppelte Impulse, und das angeschlossene Gerät liefe mit doppeltem Tempo. 9
Threads vor und nach **25** Wechseln heißt: `clock.stop()` joint seinen Thread
zuverlässig. Die 8 in der Mitte ist ein Treiber-Thread von WinMM, der beim Portwechsel
abgebaut wurde; die Zahl schwankt um ±1, steigt aber nicht mit der Zahl der Wechsel.

Dass das Mittel in der dritten Zeile höher liegt, ist kein Rückschritt: `clock.start()`
setzt die Statistik zurück, und 20 Wechsel in sieben Sekunden füllen sie fast nur mit
Anlaufphasen.

Ein erster Versuch hatte +0,213/1,97 ms ergeben – dabei lief aber parallel ein voller
Build (Ninja über alle Kerne). Zwei Zahlen aus verschiedenen Instanzen unter verschiedener
Last zu vergleichen taugt nicht; deshalb die Messung oben in einer einzigen Instanz.

### Nebenbei: `.\build.ps1` brach ohne Fehler ab

Der Nutzer hatte berichtet, das Bauen gehe nicht – reproduzierbar:

```
cmd : Der Befehl "vswhere.exe" ist entweder falsch geschrieben oder
In ...\build.ps1:29 Zeichen:1 + cmd /c $cmd
```

`vcvars64.bat` schreibt diesen Hinweis auf **stderr** und läuft trotzdem erfolgreich
durch (Exit 0, einzeln geprüft). Mit `$ErrorActionPreference = "Stop"` macht PowerShell
aus jeder stderr-Zeile eines nativen Programms einen `NativeCommandError`. Maßgeblich ist
der Rückgabewert; das Skript setzt die Einstellung für den `cmd`-Aufruf jetzt auf
`Continue` und prüft `$LASTEXITCODE`. Derselbe Stolperstein wie bei `emsdk_env.bat`
(dort `EMSDK_QUIET=1`).

## 18. Die Snare-Genauigkeit: der dokumentierte Grund war der falsche

Anlass: Die Snare war mit 57 % richtig der schwächste Wert der Instrumententrennung,
seit dem ersten Messdurchlauf unverändert, und als „naheliegendster nächster
Verbesserungspunkt" vermerkt. Der Nutzer hat ihn in Auftrag gegeben („Ja mach das. Aber
gründlich", 3.12.2026).

### Erst messen, wo die Fehler liegen

Abschnitt 2 dieser Datei behauptete bis jetzt:

> Das Band 1,5–5 kHz spricht auch auf die Hi-Hats des Refrains an, obwohl die Regel
> „Snare nur, wenn ihr Band > 1,3 × das Hi-Hat-Band" greift.

**Das ist falsch.** Die Behauptung war nie geprüft, sie klang nur plausibel. Dazu wurde
`bb_offline` um eine Aufschlüsselung erweitert (`Instruments::onBands` liefert alle
Bandwerte je Frame). Ergebnis am Testsignal, 24 Fehlmeldungen von 56:

| | Anzahl |
| :-- | --: |
| auf einer Hi-Hat | **0** |
| auf einer Kick | **23** |
| bei keinem Ereignis | 1 |

Keine einzige auf einer Hi-Hat. Die Bandwerte sagen, warum die 1,3-Regel nichts
ausrichtet:

| | bei den Fehlmeldungen | bei den richtigen |
| :-- | --: | --: |
| Snare-Band / Hi-Hat-Band | 6,42 | 2,11 |
| Körperband (150-400 Hz) / Snare-Band | 14,25 | 0,89 |

Das Verhältnis Snare/Hi-Hat ist bei den **Fehlern höher** als bei den richtigen Snares.
Die Schwelle zu erhöhen trifft also zuerst die richtigen – gemessen:

| Faktor | Snare erkannt | richtig |
| --: | --: | --: |
| 1,0 | 100 % | 57 % |
| 1,3 (bisher) | 100 % | 57 % |
| 2,0 | **66 %** | 47 % |
| 3,0 | **0 %** | 0 % |

Bei 1,0 ändert sich nichts gegenüber 1,3: Die Regel greift am Testsignal ohnehin nie.
Sie ist nicht „zu niedrig geraten", sondern das falsche Werkzeug für dieses Problem.

### Die wirkliche Ursache: Spektralleckage der Kick

Die Kick des Testsignals ist ein Sinus-Sweep 150 → 42 Hz. Ein Sinus hat bei 1,5–5 kHz
keinen Klanginhalt. Was dort ankommt, sind die Nebenmaxima des **Hann-Fensters** der
1024er-FFT: Sie fallen mit etwa 18 dB/Oktave ab, und über die rund 80 Bins des
Snare-Bands summiert bleibt genug, um die Schwelle zu überschreiten. Erkennbar daran,
dass das Verhältnis Snare/Hi-Hat bei allen Fehlmeldungen **konstant 5,8** ist – das ist
keine Klangfarbe, das ist eine Fensterfunktion.

Weil die Leckage proportional zur Tieftonenergie ist, trennt das Verhältnis
Körperzuwachs (150–400 Hz) zu Snare-Zuwachs beide Fälle: `Instruments::setSnareBodyMax`.
Die Bins 150–400 Hz lagen bisher im ungenutzten vierten Band des ODF-Kerns.

### Das Kriterium an drei Testsignalen

Der entscheidende Einwand gegen eine Messung am bisherigen Testsignal: Dessen „Clap" ist
blosses Bandpass-Rauschen bei 1800 Hz – eine **körperlose** Snare. Eine echte hat eine
Fellresonanz um 200 Hz und damit selbst Körper; eine echte Kick hat einen Beater-Klick
im Snare-Band. Ein Kriterium, das nur am körperlosen Signal geprüft ist, könnte an
echten Snares versagen.

Deshalb hat `bb_gensignal` jetzt `--echt [körper] [klick]`: Snare-Körper als zwei
abklingende Sinus (185/245 Hz), Kick-Klick als 6-ms-Rauschimpuls über 1800 Hz.

**Der Klick-Anteil wurde geeicht**, damit das Prüfmaterial nicht selbst Unsinn erzeugt:

| Klick | Hi-Hat erkannt/richtig |
| --: | :-- |
| 0 | 99 % / 93 % |
| 0,12 | 99 % / **93 %** |
| 0,18 | 99 % / 85 % |
| 0,25 | 99 % / 82 % |

Ab 0,18 verdirbt der Klick die Hi-Hat-Genauigkeit, die an echter Musik bei 93 % liegt –
also ist 0,12 die plausible Obergrenze. Mit ihr gemessen:

| Grenze Körper/Snare | körperlos | realistisch (0,35) | viel Körper (0,70) |
| --: | :-- | :-- | :-- |
| aus | 100 % / 57 % | 100 % / 76 % | 100 % / 76 % |
| 1,5 | 100 % / 97 % | **81 %** / 96 % | **72 %** / 96 % |
| 2,0 | 100 % / 97 % | 100 % / 94 % | **84 %** / 93 % |
| **2,5** | 100 % / 94 % | 100 % / 94 % | 100 % / 94 % |
| **3,0** | 100 % / 94 % | 100 % / 94 % | 100 % / 94 % |
| **3,5** | 100 % / 94 % | 100 % / 94 % | 100 % / 94 % |
| 4,0 | 100 % / 94 % | 100 % / 91 % | 100 % / 91 % |

2,5 bis 3,5 ist das gemeinsame Plateau. **Standard 3,0**, die Mitte. Unter 2,5 gehen
Snares mit Körper verloren – das war genau der befürchtete Fall, und ohne das
realistische Material wäre er unentdeckt geblieben (am körperlosen Signal wäre 1,5
optimal gewesen).

### An echter Musik: wirkungslos, und das ist belegt

| Lied | Snare-Meldungen ohne Kriterium | mit Standard 3,0 |
| :-- | --: | --: |
| Silver Cord | 164 | 164 |
| See You | 165 | 165 |
| Ginger | 228 | 228 |
| Creep | 312 | 312 |
| Egmont | 318 | 317 |
| Testsignal | 56 | **34** |

Der Grund steht in der Verteilung. Bei „Silver Cord" liegt Körper/Snare in den Quantilen
10/50/90 bei 0,38 / 0,56 / 0,75 – weit unter jeder Schwelle. Und die Meldungen, die mit
einer Kick zusammenfallen, unterscheiden sich darin nicht von den übrigen (0,17 / 0,33 /
0,83). Bei dicht produzierter Musik hat das Band 1,5–5 kHz dauernd Inhalt (Becken,
Gitarren, Zischlaute); der Zuwachs dort auf dem Schlag ist groß, und die Kick-Leckage
verschwindet dagegen.

**Das Fehlerbild an echter Musik ist also ein anderes**: Die Snare-Erkennung spricht dort
auf den Gesamtanschlag an, nicht auf eine Snare. Rate und Kick-Deckung zeigen es:

| Lied | Snare-Meldungen je Schlag | davon auf einer Kick-Meldung |
| :-- | --: | --: |
| Silver Cord | 1,08 | 93 % |
| See You | 1,39 | 53 % |
| Ginger | 0,74 | 62 % |
| Egmont | 1,05 | 30 % |
| Creep | 0,89 | 21 % |

Eine Snare auf 2 und 4 ergäbe 0,5. Ob 1,08 bei „Silver Cord" falsch ist, lässt sich
**ohne Soll-Zeitpunkte nicht entscheiden** – die Testlieder haben keine. Jede weitere
Änderung wäre an dieser Stelle geraten, und darum wurde keine gemacht.

### Was ausdrücklich NICHT als Fehlermaß genommen wurde

Naheliegend wäre, die Egmont-Ouvertüre als Negativtest zu nehmen: ein Orchesterstück
ohne Schlagzeug, 318 Snare- und 362 Kick-Meldungen, Soll scheinbar null. Das wäre aber
die falsche Frage. Die Instrumententrennung treibt die **Grafik** an, nicht eine
Transkription. Bei Musik ohne Schlagzeug ist „Snare" sinnvollerweise „mittenbetonter
Anschlag", und die Grafik soll dort pulsieren statt stillzustehen. Die Zahl ist deshalb
kein Fehler, sondern erwünscht.

### Taktgekoppelte Sperrzeit: geprüft, nicht eingebaut

Die Sperrzeit der Snare ist mit 90 ms absolut gesetzt, während eine Sechzehntel bei
124 BPM 121 ms dauert. Gemessen wurden die Abstände aufeinanderfolgender Meldungen:

| Lied | < 1/16 | 1/16–1/8 | 1/8–1/4 | ~1 Schlag | größer |
| :-- | --: | --: | --: | --: | --: |
| Silver Cord | 1 | 10 | 1 | 141 | 10 |
| See You | 0 | 42 | 76 | 29 | 17 |
| Ginger | 0 | 35 | 24 | 113 | 55 |
| Egmont | 7 | 105 | 78 | 53 | 74 |
| Creep | 26 | 54 | 83 | 83 | 65 |
| Testsignal | 0 | 0 | 2 | 19 | 34 |

Es gibt also reichlich Meldungen dichter als eine Achtel. Eine Sperre von einer Achtel
würde sie beseitigen – aber echte Snare-Fills laufen in Sechzehnteln, und ohne
Soll-Zeitpunkte ist nicht zu unterscheiden, was davon ein Fill und was ein Doppelauslöser
ist. Am Testsignal (dem einzigen Material mit Soll) wäre nichts zu gewinnen: dort gibt es
keine Meldung unter einer Achtel. Deshalb unverändert.

### Ergebnis

| | vorher | jetzt |
| :-- | --: | --: |
| Snare, körperloses Testsignal | 100 % / **57 %** | 100 % / **94 %** |
| Snare, realistisches Testsignal | 100 % / 76 % | 100 % / **94 %** |
| Snare, echte Musik | – | unverändert (gemessen) |
| Kick | 100 % / 100 % | 100 % / 100 % |
| Hi-Hat | 99 % / 93 % | 99 % / 93 % |

Regression ohne Abweichung: Schlagabweichung Median 3,6 ms, 90 % 5,6 ms, Maximum 7,6 ms;
Tempo 82 % der Zeit auf dem Soll über acht Lieder; Tonart 13 von 13 richtig; Abschnitte
5 erkannt, 0 verpasst, 0 Fehlauslöser. Die WebApp läuft mit dem Modul fehlerfrei
(Modus WebAssembly, Takt eingerastet, Tonart 100 %, Szenen-Selbstprüfung leer).

Einstellbar über `[analyse] snarekoerper=300` (Prozent, 0 = aus) und
`bb_offline --snarekoerper <f>`; in der WebApp über `_bb_set_snare_body`.
Messwerkzeug: `test\werkzeuge\snare.py`.

### Der Weg von der INI bis in die Analyse, nachgemessen

Dass ein Parameter in der INI steht, heisst nicht, dass er ankommt. Geprueft wurde das
an der laufenden exe: Demo-Beat der Seite als Tonquelle (ueber Loopback), die Treffer der
exe ueber eine eigene WebSocket-Verbindung gezaehlt (`sAge` springt bei jedem Anschlag
zurueck), je 20 s:

| `[analyse] snarekoerper` | Snare | Kick | Hi-Hat |
| :-- | --: | --: | --: |
| 0 (aus) | **18** | 27 | 88 |
| 300 | **10** | 33 | 76 |

Die Snare-Treffer gehen um 44 % zurueck, Kick und Hi-Hat bleiben in derselben
Groessenordnung. Die Schwankung dort kommt daher, dass 20 s nicht denselben Liedabschnitt
treffen – der Demo-Beat wechselt alle 8 Takte zwischen Strophe und Refrain. Als
Genauigkeitsmessung taugt das nicht (dafuer ist `bb_offline` da), als Nachweis der
Verdrahtung schon.

Der Parameter steht in `Config::applyDefaults()`, nicht nur in `main.cpp`: Sonst erscheint
er nicht in der neu angelegten `beatbridge.ini`, und ein Stellhebel, den niemand findet,
ist keiner. Dieselbe Falle gilt noch fuer `analyse.tonartprofil`, `analyse.kadenz` und
`analyse.akkorddauer` – sie werden gelesen, aber nicht vorbelegt und tauchen in der Datei
deshalb nicht auf.

**Was offen bleibt:** Die Snare an dicht produzierter Musik. Dafür braucht es
Soll-Zeitpunkte für mindestens ein echtes Lied – von Hand gesetzt oder aus einer
Mehrspuraufnahme. Ohne sie ist dort nichts messbar und damit nichts zu verbessern.

## 19. Der Puls der Grafik: zwei Zeitbasen, und zwei untaugliche Messversuche

Anlass (Nutzer, 4.12.2026): „Seltsamerweise ist der Puls bei manchen Szenen genau im
Takt/Beat auf der Kick und dann bei anderen auch wieder nicht, obwohl auch ein
eindeutiger Beat/Kick zu hören ist."

Der Hinweis **„bei manchen Szenen"** schließt die Analyse als Ursache aus: Sie liefert
allen Szenen dieselben Werte. Gesucht war also, wie die Szenen den Puls beziehen.

### Zwei Messversuche, die nichts taugten – und warum

**Erster Versuch: zählen, ob `KB` im Shader vorkommt.** Ergebnis: 100 % in allen fünf
Familien. Nutzlos, denn jede Szene hat irgendwo einen Taktbezug – im 2D-Baukasten etwa
nutzt die ganze Kick-Reaktionsliste `KK` ausschließlich `KB`. Anwesenheit ist nicht
Gewicht.

**Zweiter Versuch: das Verhältnis der Vorkommen** (Takttreffer gegen Bandtreffer):

| Familie | Taktanteil | Szenen mit Taktbezug in der Minderheit |
| :-- | --: | --: |
| Epochen | 1,00 | 0 % |
| 3D-Baukasten | 0,73 | 0 % |
| 2D-Baukasten | 0,70 | 0 % |
| Spezialszenen | 0,54 | 21 % |
| Evolution | 0,47 | 22 % |

Das sah nach einer Erklärung aus, **war aber ebenfalls irreführend.** Der Blick in die
auffälligen Spezialszenen zeigt, dass sie richtig gebaut sind:

```
Korallen-Labyrinth:  Puls aus uBeat*uPunch (Verformung + Blitze),
                     uBass formt einen Radius, uHigh das Rauschen, uLevel die Helligkeit
Ferrofluid:          amp = .3*uBeat*uPunch, Leuchten *uBeat*1.6 - Puls taktbezogen
Sogtunnel:           Lichtkern (.25+.9*KB) - Puls taktbezogen
```

Takt treibt den Puls, die Bänder machen Klangfarbe und Form. Ein `uLevel` für die
Grundhelligkeit ist kein Fehler. **Die Zahl unterscheidet nicht zwischen Puls und
Klangfarbe und taugt deshalb nicht als Qualitätsmaß.** Von den 14 Spezialszenen war
genau eine wirklich zu schwach: die **Sog-Spirale**, deren einziger Taktbezug
`+.12*KB` auf die Flussgeschwindigkeit war – eine Geschwindigkeitsänderung von 12 %
sieht man nicht.

### Die Messung, die trägt: Taktgeber gegen Kick

Die Seite bildet ihren Puls als `max(beat*.8, ENV.k, acc)` – Maximum aus der Hüllkurve
des **vorhergesagten Schlags** und der Hüllkurve der **erkannten Kick**. Zwei Zeitbasen.
Liegen sie auseinander, sieht man zwei Pulse je Schlag. Gemessen wurde der Abstand
(`bb_offline`, nur Schläge, auf denen überhaupt eine Kick liegt):

| Lied | Schläge mit Kick | Median | 90 % | Maximum |
| :-- | --: | --: | --: | --: |
| Testsignal (synthetisch) | 84 von 119 | 7,5 ms | 11,7 ms | 15,5 ms |
| Silver Cord | 140 von 152 | 2,2 ms | 10,7 ms | 80,6 ms |
| See You | 81 von 119 | 10,8 ms | **49,5 ms** | 113,3 ms |
| Ginger | 153 von 308 | 11,5 ms | **54,4 ms** | 108,2 ms |
| Egmont | 111 von 304 | 14,7 ms | **80,1 ms** | 112,0 ms |
| Creep | 141 von 352 | 18,4 ms | **47,6 ms** | 112,0 ms |

**Am synthetischen Testsignal fallen beide zusammen** (Median 7,5 ms, nie über 16 ms) –
deshalb ist das hier nie aufgefallen. An echter Musik liegen sie in 10 % der Schläge
47–80 ms auseinander; bei 120 BPM ist das eine Achtel. Dann entstehen zwei Pulse, und
welcher der höhere ist, wechselt von Schlag zu Schlag: Mal sitzt der Puls auf dem
Raster, mal auf der Kick. Genau das beschreibt „manchmal verschoben".

Dass es szenenabhängig wirkt, hat denselben Grund wie oben: Szenen mit kräftiger
Pulsantwort zeigen den Doppelschlag deutlich, Szenen mit schwacher nicht.

### Abhilfe: eine Zeitbasis

Eine Kick nahe am vorhergesagten Schlag ist **derselbe Schlag** und kein zweites
Ereignis – sie verstärkt den Rasterpuls, statt einen eigenen zu setzen:

```js
const raster = beat * (nah ? min(1, .8 + .45*ENV.k) : .8);
ub = max(raster, nah ? 0 : ENV.k, acc);
```

`nah` heißt: Abstand zum Raster unter `KICK_RASTER` = 0,18 Periode (bei 120 BPM 90 ms).
Darüber liegt die Kick auf einer eigenen Unterteilung – eine Sechzehntel ist 0,25
Periode – und behält ihren eigenen Puls, denn eine Synkope soll sichtbar bleiben.
Der Puls hat damit eine klare Zeitbasis und behält die Wucht der echten Kick.

### Die Evolution: drei Quellen, die nichts voneinander wissen

Anders als bei handgeschriebenen Szenen **ist** in der Evolution die Formel das Bild;
eine Quelle in der Hauptformel moduliert direkt die Geometrie. Die Baustein-Kategorie
`'beat'` hatte drei gleich gewichtete Quellen:

| Quelle | Zeitlage |
| :-- | :-- |
| `KB` (= `uBeat*uPunch`) | auf dem vorhergesagten Schlag |
| `uBass` | grob auf der Kick, mit Analyser-Latenz |
| `uHigh` | **auf den Hi-Hats, also auf den Achteln** |

Mit gleichem Gewicht zog eine Szene zu zwei Dritteln eine Quelle, die nicht auf dem
Schlag liegt. `KB` wiegt jetzt das 2,5-fache:

| | vorher | jetzt |
| :-- | --: | --: |
| Taktanteil | 0,47 | **0,60** |
| Szenen mit Taktbezug in der Minderheit | 22 % | **3 %** |

**Wichtig für künftige Änderungen:** Die Reihenfolge von `EOP` darf nicht geändert
werden. Gespeicherte Genome halten Indizes in diese Liste (`EOP[n.o]`), eine Einfügung
oder Umsortierung würde den Evolution-Pool des Nutzers umdeuten. Eine reine
Gewichtsänderung (`opWeights`) ist unschädlich, ein neuer Baustein nur am **Ende**.

### Was nicht gemessen werden konnte

Gebaut ist auch eine Messung dessen, was man wirklich sieht: `__viz.pulsStart()`
zeichnet je Bild die Bildhelligkeit auf, `__viz.pulsErgebnis()` bucht jede Zunahme über
zirkuläre Statistik auf die Phase im Schlag (ein Umlauf = ein Schlag) und liefert
Schärfe und Versatz – dasselbe Verfahren wie bei der Stimmungskorrektur der Tonart.

**Im Testbrowser dieser Sitzung lief die Seite mit 2 Bildern je Sekunde** (der
Browser-Pane rendert gedrosselt). Bei einer Schlagdauer von 484 ms dauert ein Bild
länger als ein halber Schlag; eine Phasenmessung ist damit unmöglich. Die Funktion ist
deshalb **ungeprüft** und wartet auf einen Lauf am echten Rechner:

```
__viz.pulsStart()        // Aufzeichnung an, Szene laufen lassen
__viz.pulsErgebnis()     // Schaerfe 0..1, Versatz in Schlagbruchteilen und ms
```

Schärfe unter 0,15 heißt: kein wahrnehmbarer Puls auf dem Schlag. Versatz über 0,2
heißt: pulsiert, aber deutlich daneben. Damit ließe sich Szene für Szene belegen, was
hier nur über die Zeitbasen begründet ist.


## 20. Der Puls lief auseinander – und es war nicht die Vorhersage

Der Nutzer berichtete nach dem Einbau der Testszene `Taktpruefung`: „Nur fällt auf, dass
es immer wieder synchron ist und dann auseinander läuft. Vielleicht ist die Strategie den
Beat vorzuplanen für den Szenepuls doch nicht gut." Sein Vorschlag: den Puls direkt auf
die Audiodaten legen, „wie ein Flashlight, dass immer bei einer bestimmten Intensität
auslöst". Dazu: „Bei der WebApp funktioniert es übrigens noch viel schlechter."

Die Beobachtung war richtig. Die **Erklärung** war es nicht – und das ließ sich messen.
Gefunden wurden **fünf** Ursachen, und keine davon ist die Vorhersage.

### Zuerst der Befund: der Taktgeber wandert tatsächlich

`bb_offline` weist jetzt den Versatz Taktgeber/Kick in 10-s-Fenstern aus. Ein Median über
den ganzen Lauf verdeckt genau das, was den Nutzer stört.

| Lied | Kick auf … Schlägen | größter Sprung zwischen zwei Fenstern |
| :-- | --: | --: |
| Silver Cord | 92 % | 11 ms |
| Ginger | 50 % | 29 ms |
| **Creep** | **40 %** | **75 ms** (bei 93 BPM fast eine Achtel) |
| Egmont | 37 % | 70 ms |

Bei Creep pendelt der mittlere Versatz zwischen −59 ms und +44 ms. Der Zusammenhang ist
eindeutig: **je seltener die Kick, desto weiter wandert der Taktgeber.** Wo die Kick
fehlt, regelt die Phase gegen andere Onsets (Hi-Hats, Gitarrenanschläge, Gesang), und
wenn die Kick wiederkommt, passt das Raster nicht mehr.

### Ursache 1 (die Hauptursache): `uAge` hing am Bildzeitpunkt

Dass der Puls aus dem **genauen Schlagzeitpunkt** statt aus dem Bildzeitpunkt kommen
muss, stand längst im Code – aber nur für `beat`. Die Uniform **`uAge`** lief weiter über
`lastBeat`, und das wird in `fireBeat` auf `now` gesetzt, also auf den Zeitpunkt des
Bildes, in dem der Schlag auffiel.

`uAge` ist nicht irgendeine Größe: Sie steuert jeden Ring (`ring()`), jeden Warp-Streifen
und **den harten Blitz der Testszene** (`step(uAge,.045)`).

Gemessen in der laufenden Seite über 184 Schläge bei 60 fps – der Abstand des
Bildzeitpunkts vom genauen Rasterzeitpunkt:

| | Wert |
| :-- | --: |
| Median | 7,5 ms |
| Spanne | −4,2 bis **+24,8 ms** |

**29 ms Spanne, und von Schlag zu Schlag verschieden.** Die Wahrnehmungsschwelle für
Gleichzeitigkeit von Ton und Bild liegt bei etwa 20 ms. Genau deshalb sitzt der Blitz
„immer wieder synchron" und dann wieder nicht: Es ist kein Wegdriften, sondern ein
**Zittern** mit der Bildrate. Bei 30 fps wäre die Spanne doppelt so groß.

`uAge` kommt jetzt aus `gBeatT`, dem genauen Rasterzeitpunkt.

### Ursache 2: der Puls-Versatz stand in der Zeitbasis – und hielt sie an

Die Frame-Schleife lautete:

```js
while(now+lead>=oscNext&&g++<4){ … fireBeat(now,true); oscNext+=oscP; }
```

`lead` ist `leadMs()`, und das zieht `ac.outputLatency` ab – **gemessen −56 ms**. Die
Schleife feuerte also erst, wenn `oscNext` 56 ms in der Vergangenheit lag. In der WebApp
läuft aber `bbApply` 90-mal je Sekunde und zieht `oscNext` jedes Mal auf die neue
Vorhersage, also knapp vor diese Schwelle zurück.

Gemessen am Demo-Beat (124 BPM, 484 ms Periode):

| | Schläge in 30 s | erwartet |
| :-- | --: | --: |
| vorher | **12** | 62 |
| nachher | 62 (21 in 10 s) | 62 |

Nur jeder fünfte Schlag wurde ausgelöst. Das heißt auch: **keine Szenenwechsel**, kein
`beatCount`, kein Schub auf `tStep`.

Behoben durch Trennung: `oscNext` ist reine Zeitbasis und wird ohne Vorlauf weitergerückt;
der Grafik-Taktgeber `gTick()` berechnet daraus das Raster **mit** Vorlauf und löst
`fireBeat` aus. Damit gibt es nur eine Stelle, die Schläge auslöst, und der Vorlauf wirkt
genau einmal. `fireLog`, `predLog` und `pulsLog` wachsen seither im Gleichschritt.

Betroffen war **nur die WebApp**: `leadMs()` zieht `ac.outputLatency` nur ab, wenn
`viaDest` gilt, also wenn der Ton aus der Seite selbst kommt. Im BeatBridge-Modus kommt
er vom System, der Vorlauf blieb 0. Die Trennung ist dennoch richtig – sobald dort ein
Puls-Versatz von Hand gesetzt wird, hätte derselbe Mechanismus zugeschlagen: bei
positivem Wert doppelte Schläge, bei negativem keine.

### Ursache 3 (die WebApp): der Empfangszeitpunkt war nicht die Audiozeit

`waBlock` nahm `performance.now()` beim Empfang der Worklet-Nachricht als Zeitpunkt des
Analyseblocks. Die WebAssembly-Analyse läuft aber im Hauptprogramm, also **hinter dem
Rendering**: Blockiert ein Bild den Hauptthread, stauen sich zwei bis drei Blöcke und
kommen danach alle mit praktisch demselben Zeitstempel an.

Gemessen in der WebApp (`__viz.pulsStand().blockAlterMs`):

| | Wert |
| :-- | --: |
| Median | 3 ms (bei 60 fps: 9 ms) |
| Maximum über den Lauf | **104,5 ms** |

104 ms bei 484 ms Periode ist ein Fünftel Schlag, und dieser Fehler ging über
`oscNext += e*0.5` **sofort** in die Phase. Das ist das „bei der WebApp noch viel
schlechter".

Das Feed-Worklet schickt jetzt die Audiozeit des Blockendes mit
(`currentTime + (i+1)/sampleRate`); `waBlock` datiert den Zustand damit zurück. Dieselbe
Größe, die die exe über den QPC-Zeitstempel des WASAPI-Pakets herausrechnet.

### Ursache 4: der Prüfklick kam aus einer anderen Zeitbasis

`klickPlanen()` plante aus `oscNext`, der Blitz kam aus `gBeatT`. Solange es nur eine
Zeitbasis gab, war das dasselbe. Mit dem Grafik-Taktgeber wären Klick und Blitz
auseinandergelaufen – und der Abgleich von Ton und Bild hätte Unsinn gemessen, ohne es zu
zeigen. Der Klick kommt jetzt aus derselben Referenz, aber **ohne** Vorlauf: Der Blitz
trägt ihn, und genau diesen Unterschied stellt der Regler ein.

### Ursache 5: der Kick-Versatz hängte an der Bildrate

Erst beim Prüfen gefunden, und der lehrreichste der fünf Funde. Die erste Fassung fragte
`BANDS[0].last` in `gTick` ab, also im Bildtakt, und verwarf Meldungen, die älter als der
Prüfzeitraum waren. Gemessen im Browser-Pane mit gedrosseltem Rendering:

| | vorher (im Bildtakt) | nachher (ereignisgetrieben) |
| :-- | --: | --: |
| Blockalter (Maximum) | 499 ms | 496 ms |
| Kicks im Fenster | **0** | **16** |
| letzte gewertete Kick | **13 648 ms** | **255 ms** |
| Versatz aktiv | nein | ja |

Dieselbe Drosselung, derselbe Zustand der Analyse – nur die Anbindung ist anders. Auf
einem schwachen Rechner wäre der Versatz wirkungslos gewesen, ohne dass es auffiele.

Jetzt ruft jede Meldestelle `kpllKick(k)` direkt: `bbApply` für exe und WebAssembly,
die Bandprüfung für die ältere JavaScript-Analyse. Nur das Verfallen bleibt im Bildtakt,
weil es zeitabhängig ist und nichts kostet.

Dazu ein Mindestabstand von 60 ms zwischen zwei gewerteten Meldungen: Im BeatBridge-Modus
wird `BANDS[0].last` 70-mal je Sekunde als `now - kAge` neu berechnet und wandert dabei um
ein paar Millisekunden – genau deshalb gleicht die Seite die Laufzeit über das Minimum der
letzten 0,7 s ab, und zwar nur für `nextBeatIn`, nicht für die Bänder. Ohne den Abstand
hätte der Median über 16 Messungen **einer** Kick gemittelt. 60 ms liegen unter der
Sperrzeit der Kick-Erkennung (110 ms), aber weit über dem Zittern.

### Der Kick-Versatz: zwei verworfene Formen, bevor eine trug

Zum Wunsch des Nutzers, den Puls an die Kick zu binden, wurden drei Formen gemessen.

**Form 1 – ein freilaufender Kick-Takt** (eigene PLL auf die Kicks, Tempo vom
Haupttaktgeber). **Verworfen.** Am Testsignal gegen die bekannten Schlagzeiten:

| | Median | 90 % | Maximum |
| :-- | --: | --: | --: |
| Haupttaktgeber | **3,6 ms** | **5,6 ms** | **7,6 ms** |
| freilaufender Kick-Takt | 8,6 ms | 29,6 ms | 151,6 ms |

Wo der Haupttakt gut ist, erbt eine eigene PLL nur die Streuung der Kick-Erkennung und
driftet in den Kick-Pausen weg.

**Form 2 – Mittelwert der Kick-Versätze** als Korrektur des Haupttakts. **Verworfen, und
zwar deutlich:** bei Creep stieg der Anteil sichtbar verschobener Schläge von 26 % auf
84 %, bei See You von 17 % auf 91 %.

Der Grund wurde gemessen, nicht geraten – das Histogramm der Kick-Lagen im Schlagraster:

| Lied | Kicks auf dem Viertel | wo der Rest liegt |
| :-- | --: | :-- |
| testbeat | 100 % | – |
| Silver Cord | 91 % | – |
| See You | 42 % | Achtel 17 %, Sechzehntel 15 % |
| Ginger | 35 % | **Achtel 56 %** |
| Creep | 34 % | Achtel 31 %, Sechzehntel 16 % |
| Egmont | 25 % | breit verstreut |

Bei echter Musik liegt nur ein Viertel bis die Hälfte der erkannten Kicks auf dem
Viertel. Ein Mittelwert zieht das Raster zwangsläufig zwischen zwei Lagen.

**Form 3 – Median über Kicks, die schon nahe am Raster liegen** (höchstens
`KICK_RASTER` = 0,18 Perioden daneben, 16 Werte, Nachführung mit 0,25). **Übernommen.**
Der Median hält auch dann, wenn ein Drittel der Werte Ausreißer sind.

| Lied | Median ohne → mit | sichtbar verschoben (> 30 ms) ohne → mit |
| :-- | --: | --: |
| testbeat | 3,6 → 4,2 ms | 0 % → 0 % |
| Silver Cord | 2,2 → 3,7 ms | 4 % → 4 % |
| See You | **10,7 → 3,5 ms** | 17 % → 14 % |
| Ginger | **11,5 → 3,7 ms** | 15 % → 12 % |
| Creep | 18,1 → 14,3 ms | 26 % → 22 % |
| Egmont | 13,9 → 11,7 ms | 32 % → 34 % |

Ehrlich eingeordnet: Das ist ein **moderater** Gewinn, kein Durchbruch. Drei Lieder
verbessern ihren Median deutlich, zwei bleiben gleich, am synthetischen Testsignal wird
es minimal schlechter. Die große Wanderung fängt er nicht ein – dafür ist der Median zu
träge. Die Hauptwirkung auf das, was der Nutzer sah, kommt aus den Ursachen 1 bis 3.

### Negatives Ergebnis: die Phasenregelung ist nicht zu schnell

Der naheliegende Verdacht war, dass der Faktor 0,35 je Schlag jede Schwankung der
Vorhersage direkt auf die Phase überträgt. `--phasen` macht ihn verstellbar,
`test\werkzeuge\phasenregelung.py` fährt die Reihe. **Widerlegt:**

| Faktor | testbeat gegen Soll (Median) | Creep: größter Sprung | Creep: sichtbar verschoben |
| --: | --: | --: | --: |
| **0,35** | **3,6 ms** | **74,8 ms** | **26 %** |
| 0,25 | 3,7 ms | 88,8 ms | 33 % |
| 0,18 | 4,4 ms | 117,8 ms | 37 % |
| 0,12 | 5,5 ms | 110,3 ms | 40 % |
| 0,08 | 7,0 ms | 105,5 ms | 45 % |

Jeder trägere Wert ist schlechter, in beiden Maßen. Die Regelung braucht ihre
Schnelligkeit, um dem Material zu folgen. **0,35 bleibt**, der Schalter dient nur dem
Messen.

### Die Pulsquelle ist jetzt wählbar

Weil der Wunsch des Nutzers (reine Reaktion) für manches Material das Richtige sein kann
und sich das nur am Material entscheiden lässt, ist die Quelle ein Auswahlfeld:

| Stellung | Woher die Phase kommt | wofür |
| :-- | :-- | :-- |
| **Kick-Takt** (Standard) | Haupttaktgeber plus Median der Kick-Versätze | der Normalfall |
| Vorhersage | nur Haupttaktgeber (Stand vorher) | Vergleich, Material ohne Kick |
| Nur Kick (Flashlight) | reine Reaktion auf die Kick-Meldung | genau der Wunsch des Nutzers |

Zu „Nur Kick" gehört eine Einschränkung, die man kennen muss: In Kick-Pausen gibt es
keinen Puls, und der Regler „Puls-Versatz" kann nur noch nach **hinten** verschieben –
man kann nicht blitzen, bevor man die Kick kennt. Deshalb ist diese Stellung nicht der
Standard. Der Prüfklick folgt ihr: Er wird dort bei der Kick-Meldung sofort gespielt und
macht damit hörbar, wie weit die Reaktion nachläuft.

### Regression

Analyse unverändert: Schlagabweichung Median 3,6 ms, 90 % 5,6 ms, Maximum 7,6 ms;
Kick 100 % / 100 %, Snare 100 % / 94 %, Hi-Hat 99 % / 93 %; Abschnitte 5 erkannt,
0 verpasst, 0 Fehlauslöser. Szenen: `selftest()` 0 Fehler, `pulsTest()` über 73 Szenen
Median 0,16 (vorher 0,13–0,15), schwächste 0,041, eine Szene unter 0,06.
`Taktpruefung` unverändert Takt 0,155 / Band 0 / Anteil 1,0.

### Zwei Einschränkungen dieser Messreihe

1. **Für echte Musik fehlt eine harte Referenz.** Gemessen wird gegen die *erkannten*
   Kicks, und der Kick-Versatz rastet darauf ein – für den Abstand ist das wohlwollend.
   Belastbar sind dort nur der Verlauf (wandert das Raster?) und der Vergleich der
   Varianten untereinander. Soll-Zeitpunkte für ein echtes Lied bleiben der offene Punkt.
2. **Die Pulsquellen wurden nicht im Browser gegeneinander gemessen.** Der Versuch über
   `messLauf`/`messVergleich` lieferte je Lauf zu wenige gewertete Schläge (14 gegen 53),
   weil das Umschalten das Einschwingen neu startet. Die Zahlen oben stammen deshalb aus
   der Nachbildung in `bb_offline` – Logik Zeile für Zeile gleich, aber eine Nachbildung.
3. **Die exe-Variante ist im Bildlauf nicht nachgemessen.** Server, WebSocket und Analyse
   liefen (`analyse: BeatBridge`, Takt eingerastet, Kick-Versatz aktiv, Versatz
   −0,1 ms), aber der Browser-Pane der Entwicklungsumgebung meldet seinen Tab als
   `hidden`, und dann pausiert `requestAnimationFrame` – die Schlagzähler standen still.
   Nachgewiesen ist der gleichmäßige Lauf nur in der WebApp (21 Schläge in 10 s gegen
   20,7 erwartete). Der Code-Pfad ist identisch, am echten Rechner nachzuholen.
4. **Im BeatBridge-Modus gibt es keinen AudioContext**, solange der Prüfklick aus ist.
   `predLog` und `pulsLog` hängen an `ac.currentTime` und bleiben dort leer; `pulsStand()`
   ist deshalb die Diagnose für diese Form, nicht `messVergleich`.


## 21. Der Abgleich in der exe: drei Fehler auf dem Ausgabeweg

Nach den fünf Korrekturen aus Abschnitt 20 berichtete der Nutzer: „Kick-Takt ist am
besten. Sehr oft auch synchron, aber immer wieder dann auch nicht synchron und verschoben.
**Am krassesten bemerkt man es beim ‚Ton/Bild abgleichen'.**" Auf Rückfrage: „Ich rede von
der exe." Dazu: **„Die BPM Zahl bleibt aber bei einem Song konstant."**

Beide Angaben grenzen die Suche ein, und zwar scharf.

**Das konstante BPM schließt einen Tempofehler aus.** Tempo und Phase sind unabhängig:
Ein Taktgeber kann 124,0 BPM konstant melden und die Phase trotzdem um 50 ms verschieben
– ein längerer und ein kürzerer Schlagabstand, im Mittel unverändert.

**„Am krassesten beim Abgleich" schließt auch die Phase aus.** Dort stehen Blitz und
Prüfklick gegeneinander, und beide kommen aus **demselben** Rasterzeitpunkt. Übrig bleibt
der Weg von diesem Zeitpunkt bis zur Ausgabe – zwei Wege, einer für Ton, einer für Bild.

### Ursache 6: Der Klick trug die Ausgabeverzögerung, der Blitz nicht

`ac.currentTime` bezeichnet nicht den hörbaren Augenblick, sondern den Block, der gerade
in den Audiographen geschrieben wird; hörbar wird er erst eine Pufferlänge später. Die
Planung lautete `klickTon(ac.currentTime + (t-jetzt)/1000)`.

Gemessen über `ac.getOutputTimestamp()`, zehn Proben im laufenden exe-Modus – die
Differenz der alten zur richtigen Abbildung:

| | Wert |
| :-- | --: |
| Median | **61,4 ms** |
| Spanne | 58,7 – 64,9 ms |

Bei 124 BPM ist das ein Achtel Schlag.

**Warum nur in der exe:** `leadMs()` zieht `ac.outputLatency` nur ab, wenn `viaDest` gilt
– wenn der Ton aus der Seite kommt. In der WebApp ist das so, und der Blitz wurde dadurch
um fast denselben Betrag mitverschoben; beide fielen halbwegs zusammen. Im BeatBridge-Modus
kommt der Ton vom System, `viaDest` ist false, `leadMs()` liefert 0 – der Klick trug die
Verzögerung, der Blitz nicht.

`audioZeitFuer(T)` rechnet jetzt über `getOutputTimestamp()`: `contextTime` ist der Frame,
der im Augenblick `performanceTime` das Ausgabegerät erreicht. Der Klick liegt damit genau
auf dem Rasterzeitpunkt. Vorausplanung 300 -> 400 ms, Mindestfenster 5 -> 90 ms, sonst
fällt bei 70 ms Puffer der erste Klick jedes Schlags weg.

### Ursache 7: Der Blitz begann immer im ersten Bild nach dem Schlag

`step(uAge,.045)` schaltete den Blitz im ersten Bild ein, dessen Zeitpunkt nach dem Schlag
lag – also 0 bis eine ganze Bilddauer zu spät, von Schlag zu Schlag anders. Bei 60 fps
0–17 ms (Mittel 8), bei 30 fps das Doppelte.

| Maßnahme | Wirkung |
| :-- | :-- |
| halbes Bild vorverlegt | Fehler ± halbe Bilddauer statt 0 bis +eine ganze; Mittel 0 statt 8 ms |
| zeitliches Antialiasing (`uFlash`) | Lichtmenge und Schwerpunkt unabhängig von der Bildrate |

Zum Antialiasing: Der Blitz bekommt den **Anteil**, den das Fenster \[0, 45 ms\] am
laufenden Bildintervall hat. Summiert über eine Periode ergibt das
`(45/bild) / (P/bild) = 45/P` – der Bildabstand fällt heraus. Das ist kein Weichzeichnen
des Zeitpunkts, sondern das Gegenteil: Die harte Kante bleibt, nur ihre Lage wird nicht
mehr auf das Bildraster gerundet.

### Ursache 8: Die Klickplanung lief im Bildtakt

`klickPlanen()` stand in `frame()`. Bei schwankender Bildrate wurde die Planung
ungleichmäßig; bei einem Hänger von mehr als 310 ms fiel ein Klick ganz aus – hörbar als
Aussetzer, obwohl der Takt lief. Derselbe Fehler wie Ursache 5. Jetzt ein eigener Timer
mit 40 ms, solange der Klick an ist.

**Dreimal derselbe Fehler in dieser Messreihe** (Ursachen 5, 8 und, mit anderem Vorzeichen,
2): Was an der Zeit oder an einem Ereignis hängt, gehört nicht in den Bildtakt. Mit 60 fps
fällt es nie auf.

### Nebenbei behoben: der Abgleich überschrieb die Starteinstellung

Der Knopf rief beim **Start** `saveSet()` – nachdem er Szenenwechsel abgeschaltet und
das Nachleuchten auf 0 gesetzt hatte. Damit wurden die Werkzeug-Werte als
Starteinstellung des Nutzers gespeichert; beim nächsten Laden waren sie die „vorigen"
Werte, und das Beenden stellte nichts mehr her. Gespeichert wird jetzt erst beim Beenden,
mit den echten Werten. Geprüft: Szenenwechsel an, Nachleuchten 65 – im Abgleich aus und
0 – danach wieder an und 65, Prüfklick aus.

### Gemessen in der exe

Testsignal über den System-Loopback, Seite aus der exe:

| | Wert |
| :-- | --: |
| Takt | 123,9 BPM (Soll 124), eingerastet |
| Tonart | e-Moll, 100 % |
| Clock-Jitter | +0,07 ms im Mittel, 0,52 ms größte |
| Kick-Versatz | eingerastet, Fenster voll (16 Kicks), Versatz 6,8 ms |
| Grafikschläge | 16 in 8 s gegen 16,5 erwartete |
| Prüfklicks | **20 in 10 s gegen 20,6 erwartete** |
| Vorlauf (`leadMs`) | 0 ms – wie es im exe-Modus sein soll |

### Was nicht gemessen ist

1. **Der visuelle Abgleich selbst.** Der Browser-Pane rendert mit 1,8 bis 25 Bildern je
   Sekunde statt 60; eine Phasenaussage innerhalb eines 485-ms-Schlags ist damit
   unmöglich. Dass Blitz und Klick nun zusammenfallen, ist gerechnet und in den
   Teilgrößen geprüft – **nicht gesehen.**
2. **Der mittlere Blitzanteil.** Der Versuch, ihn über viele Bilder zu mitteln, lieferte
   45 Bilder in 25 s (1,8 fps) – die Statistik trägt nicht. Die Formel ist stattdessen
   analytisch belegt (siehe oben); geprüft ist nur, dass der Blitz überhaupt kommt.
3. **Die WebApp.** Der Nutzer berichtet, sie laufe „eher noch schlechter"; auf seinen
   Wunsch wurde das nicht verfolgt. Zwei Verdächtige sind notiert und **ungeprüft:**
   Erstens zieht `leadMs()` dort weiterhin `ac.outputLatency` ab, obwohl der Klick die
   Verzögerung seit Ursache 6 nicht mehr trägt – beide könnten jetzt um genau diesen
   Betrag auseinanderliegen, und es ist zu prüfen, ob der Abzug überhaupt noch nötig ist.
   Zweitens läuft die WebAssembly-Analyse im Hauptprogramm, also hinter dem Rendering
   (Blockalter bis 104 ms gemessen); ein Worker wäre der saubere Weg.
