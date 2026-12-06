# Uebersetzt die Analysekette (src\dsp) nach WebAssembly, damit die Seite dieselbe
# Analyse benutzt wie BeatBridge.exe.
#
# Ergebnis: build\wasm\bbdsp.js - eine einzige JavaScript-Datei, in der das WASM-Modul
# als Base64 steckt (-sSINGLE_FILE). Nur so bleibt die Seite eine einzelne HTML-Datei,
# die sich per Doppelklick oeffnen laesst.
#
# Emscripten wird unter %LOCALAPPDATA%\emsdk erwartet; der Pfad laesst sich mit -Emsdk
# ueberschreiben. Einrichten:
#   git clone --depth 1 https://github.com/emscripten-core/emsdk.git "%LOCALAPPDATA%\emsdk"
#   cd "%LOCALAPPDATA%\emsdk"; .\emsdk install latest; .\emsdk activate latest
param(
  [string]$Emsdk = "$env:LOCALAPPDATA\emsdk",
  [switch]$Debug
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Definition
$aus = Join-Path $root "build\wasm"
if (-not (Test-Path $aus)) { New-Item -ItemType Directory -Force $aus | Out-Null }

$envBat = Join-Path $Emsdk "emsdk_env.bat"
if (-not (Test-Path $envBat)) { throw "Emscripten nicht gefunden: $envBat (siehe Kopf dieser Datei)" }

# Alle Quellen der Analyse plus die C-Schnittstelle
$quellen = @()
Get-ChildItem (Join-Path $root "src\dsp") -Filter *.cpp | ForEach-Object { $quellen += "`"$($_.FullName)`"" }
$quellen += "`"$(Join-Path $root 'src\wasm\bb_wasm.cpp')`""

# Nach aussen sichtbare Funktionen. _malloc und _free braucht die Seite fuer ihre Puffer.
# Kommagetrennt und OHNE Anfuehrungszeichen: Die Klammer-Schreibweise aus der
# Emscripten-Dokumentation ueberlebt den Weg durch PowerShell und cmd nicht.
$fn = "_bb_create,_bb_destroy,_bb_reset,_bb_process,_bb_state,_bb_spectrum," +
      "_bb_state_count,_bb_set_kick,_bb_set_section,_bb_set_lead,_bb_set_snare_body," +
      "_bb_set_key_enabled," +
      "_bb_set_key_profile,_bb_set_relative_major,_malloc,_free"

$opt = if ($Debug) { "-O1 -g" } else { "-Os" }

# -fno-exceptions ist zulaessig, weil die Analyse nichts wirft: Die beiden
# std::function-Rueckrufe (onBeat, onNovelty) werden in analyzer.cpp vor dem Aufruf
# geprueft, ein bad_function_call kann also nicht entstehen. Spart spuerbar Platz.
$flags = @(
  $opt, "-std=c++17", "-fno-exceptions",
  "-I", "`"$(Join-Path $root 'src')`"",
  "-o", "`"$(Join-Path $aus 'bbdsp.js')`"",
  "-sMODULARIZE=1", "-sEXPORT_NAME=BBDSP",
  "-sSINGLE_FILE=1",                       # WASM als Base64 in die JS-Datei
  "-sALLOW_MEMORY_GROWTH=1",
  "-sENVIRONMENT=web",
  "-sEXPORTED_FUNCTIONS=$fn",
  "-sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPF64,HEAPU8",
  "-sINVOKE_RUN=0", "-sFILESYSTEM=0",      # kein Dateisystem noetig, spart Platz
  "--no-entry"
)

Write-Host "Uebersetze $($quellen.Count) Quelldateien nach WebAssembly ..."
# Wichtig: em++, nicht emcc. emcc behandelt den Link-Schritt als C und laesst die
# C++-Standardbibliothek weg - der Linker meldet dann fehlende operator new/delete,
# __cxa_throw und vtables, obwohl jede Datei einzeln uebersetzt.
# EMSDK_QUIET unterdrueckt den Hinweis auf stderr, aus dem PowerShell sonst einen
# Abbruch macht (NativeCommandError), obwohl nichts fehlgeschlagen ist.
$env:EMSDK_QUIET = "1"
$cmd = "`"$envBat`" >nul 2>nul && em++ " + (($flags + $quellen) -join " ")
$alt = $ErrorActionPreference
$ErrorActionPreference = "Continue"
cmd /c $cmd
$code = $LASTEXITCODE
$ErrorActionPreference = $alt
if ($code -ne 0) { throw "em++ ist fehlgeschlagen (Code $code)" }

$datei = Join-Path $aus "bbdsp.js"
Write-Host ""
Write-Host ("Fertig: {0} ({1} KB)" -f $datei, [int]((Get-Item $datei).Length / 1KB))
