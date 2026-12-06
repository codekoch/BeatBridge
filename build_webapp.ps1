# Baut die eigenstaendige WebApp: eine einzelne HTML-Datei mit eingebetteter Analyse.
#
# Verhaeltnis der beiden Ausgabeformen:
#
#   dist\webapp\beat-visualizer.html   die Seite MIT eingebettetem WebAssembly. Laeuft
#                                      allein im Browser (Doppelklick) und benutzt
#                                      dieselbe Analyse wie die exe.
#   build\BeatBridge.exe               die Seite OHNE WebAssembly. Dort liefert die exe
#                                      die Analyse ueber WebSocket, das Modul waere
#                                      totes Gewicht - und die exe hat zusaetzlich die
#                                      MIDI-Clock mit Echtzeit-Thread, die ein Browser
#                                      nicht leisten kann.
#
# Die Quelldatei web\beat-visualizer.html bleibt deshalb ohne Modul: so bleibt sie
# lesbar und bearbeitbar, und die exe wird nicht unnoetig gross.
param([switch]$MitBauen)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Definition
$seite = Join-Path $root "web\beat-visualizer.html"
$modul = Join-Path $root "build\wasm\bbdsp.js"
$ausOrdner = Join-Path $root "dist\webapp"
$aus = Join-Path $ausOrdner "beat-visualizer.html"

if ($MitBauen -or -not (Test-Path $modul)) {
  Write-Host "Uebersetze die Analyse nach WebAssembly ..."
  & (Join-Path $root "build_wasm.ps1")
}
if (-not (Test-Path $modul)) { throw "Modul fehlt: $modul (mit .\build_wasm.ps1 erzeugen)" }
if (-not (Test-Path $ausOrdner)) { New-Item -ItemType Directory -Force $ausOrdner | Out-Null }

$html = Get-Content $seite -Raw -Encoding UTF8
$js = Get-Content $modul -Raw -Encoding UTF8

# Ein </script> im eingebetteten Code wuerde den HTML-Parser den Block vorzeitig
# schliessen lassen. In JavaScript-Zeichenketten ist <\/script> gleichbedeutend.
$js = $js -replace '</script>', '<\/script>'

# Das Modul muss vor dem Hauptskript stehen: waInit() fragt typeof BBDSP ab.
$marke = '<script>' + "`n" + '(function(){'
if ($html -notmatch [regex]::Escape($marke)) {
  # Zeilenenden koennen CRLF sein
  $marke = "<script>`r`n(function(){"
  if ($html -notmatch [regex]::Escape($marke)) { throw "Einfuegestelle (Beginn des Hauptskripts) nicht gefunden" }
}
$block = "<script>/* Analysekette aus src/dsp, uebersetzt nach WebAssembly (build_wasm.ps1).`n" +
         "   Dieselbe Analyse wie in BeatBridge.exe - siehe build_webapp.ps1. */`n" + $js + "`n</script>`n" + $marke
$html = $html.Replace($marke, $block)

[System.IO.File]::WriteAllText($aus, $html, (New-Object System.Text.UTF8Encoding $false))

# Dieselbe Datei auch nach demo\index.html: das ist die Quelle fuer GitHub Pages
# (siehe .github\workflows\pages.yml). Sie wird eingecheckt, weil das Bauen Emscripten
# braucht und sich in einem Linux-Runner nicht lohnt. So kann sie nicht veralten.
$demoOrdner = Join-Path $root "demo"
if (-not (Test-Path $demoOrdner)) { New-Item -ItemType Directory -Force $demoOrdner | Out-Null }
Copy-Item $aus (Join-Path $demoOrdner "index.html") -Force

$kb = [int]((Get-Item $aus).Length / 1KB)
$kbQ = [int]((Get-Item $seite).Length / 1KB)
Write-Host ""
Write-Host "Fertig: $aus"
Write-Host ("  Seite ohne Modul: {0} KB, mit Modul: {1} KB" -f $kbQ, $kb)
Write-Host "  Laeuft per Doppelklick, ohne BeatBridge.exe, mit derselben Analyse."
Write-Host "  Auch nach demo\index.html kopiert (Quelle fuer GitHub Pages)."
