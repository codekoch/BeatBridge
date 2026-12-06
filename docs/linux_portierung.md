# BeatBridge unter Linux – was dafür nötig wäre

Stand: 1. Dezember 2026. Noch nicht begonnen; diese Datei hält fest, was zu tun wäre und
was es kostet, damit die Entscheidung auf Zahlen steht statt auf Gefühl.

## Die gute Nachricht: der größte Teil ist schon portabel

| Teil | Zeilen (ca.) | portabel? |
| :-- | --: | :-- |
| `src/dsp/` – die gesamte Analyse | 2600 | **ja**, reines C++17, nur `<cmath>`, `<vector>`, `<array>` |
| `web/beat-visualizer.html` | – | **ja**, läuft in jedem Chrome/Firefox |
| `cmake/embed_file.cmake` | 35 | **ja**, reines CMake |
| `src/app/config.cpp` | 140 | fast, nur Pfadtrennzeichen |

Das ist der Kern und der aufwendigste Teil der Arbeit – er bleibt unangetastet. Zu
ersetzen sind vier Bausteine, die an Windows hängen:

## Was ersetzt werden muss

| Baustein | heute (Windows) | unter Linux |
| :-- | :-- | :-- |
| Tonaufnahme | WASAPI-Loopback (`src/audio/wasapi_loopback.cpp`, ~260 Zeilen) | **PipeWire** oder PulseAudio: Aufnahme von einer `.monitor`-Quelle. Entspricht dem Loopback eins zu eins; bei PulseAudio reicht die einfache `simple`-API. |
| MIDI-Ausgabe | WinMM `midiOutShortMsg` (`src/midi/midi_out.cpp`, ~90 Zeilen) | **ALSA-Sequencer** (`snd_seq_event_output`) oder JACK. Für die Clock ist ALSA direkt richtig. |
| Echtzeit-Thread | MMCSS „Pro Audio", `timeBeginPeriod(1)`, QPC | `pthread_setschedparam` mit `SCHED_FIFO` und `clock_gettime(CLOCK_MONOTONIC)`. Für `SCHED_FIFO` braucht der Nutzer die Gruppe `audio` oder eine `limits.conf`-Zeile – sonst läuft es mit normaler Priorität weiter (muss sauber abgefangen werden). |
| HTTP/WebSocket | Winsock (`src/net/ws_server.cpp`, ~330 Zeilen) | BSD-Sockets. Der Code ist ohnehin fast POSIX; zu tauschen sind `WSAStartup`, `closesocket`, `SOCKET` und die Fehlerabfragen. Schätzung: ein Tag. |
| Autostart | Registry `HKCU...\Run` | `~/.config/autostart/beatbridge.desktop` oder eine systemd-User-Unit. |
| Browser öffnen | `ShellExecuteW` | `xdg-open` |
| MP3 lesen (nur `bb_offline`) | Media Foundation | hier fehlt ein Ersatz ohne Fremdcode. Entweder **libsndfile + libmpg123** (beide LGPL, dynamisch gelinkt zulässig) oder **minimp3** (CC0, eine Header-Datei, einbettbar). Für die exe selbst irrelevant – sie nimmt ihr Signal vom Loopback. |

## Aufwandsschätzung

* Sockets und Pfade: **1 Tag**
* PipeWire/PulseAudio-Aufnahme samt Stille-Behandlung: **1–2 Tage**
* ALSA-MIDI samt Jitter-Messung: **1 Tag**
* Echtzeit-Priorität, Zeitbasis, Autostart: **1 Tag**
* Bauen, Prüfen, Messen auf einer echten Distribution: **1–2 Tage**

Zusammen etwa **eine Arbeitswoche**, vorausgesetzt es gibt einen Linux-Rechner zum Testen.
Die Analyse muss dabei nicht neu gemessen werden, wohl aber der MIDI-Jitter: Ob ein
Standard-Kernel ohne `PREEMPT_RT` die 0,15 ms von Windows erreicht, ist offen. Zu erwarten
sind eher 0,5 bis 1 ms, was für MIDI immer noch reicht (ein Byte dauert auf 5-Pol-MIDI
0,32 ms).

## Wie der Bau organisiert würde

Die saubere Form ist eine dünne Schnittstelle je Baustein – `AudioInput`, `MidiOut`,
`Clock` – mit je einer Windows- und einer Linux-Umsetzung, ausgewählt in `CMakeLists.txt`.
Die `src/dsp/`-Bibliothek und `src/app/main.cpp` sehen dann nur noch die Schnittstelle.
`midi_out.h` und `wasapi_loopback.h` sind dafür schon fast richtig geschnitten; die
Einbettung der Seite funktioniert bereits plattformunabhängig.

## Eine einzelne Datei wie unter Windows?

Unter Linux ist das nicht so einfach wie eine statisch gelinkte `.exe`:

* **Statisch gegen glibc** wird nicht empfohlen (`getaddrinfo` und NSS brechen).
* **AppImage** ist der übliche Weg für „eine Datei, die überall läuft" – die Seite steckt
  ohnehin schon in der Binärdatei, es ginge nur noch um die Bibliotheken.
* **Flatpak** wäre sauberer verteilt, bringt aber eine Sandbox, die beim Zugriff auf den
  Systemton und auf MIDI zusätzliche Rechte braucht.

Empfehlung, wenn es so weit ist: zuerst eine schlichte Binärdatei mit dynamischen
Abhängigkeiten (`libpipewire`, `libasound`), die über die Paketverwaltung zu haben sind,
und erst danach ein AppImage – es nützt nichts, die Verpackung zu lösen, bevor die vier
Bausteine laufen.
