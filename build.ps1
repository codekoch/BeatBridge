# BeatBridge bauen (x64, Release, statische Laufzeit).
# Voraussetzung: Visual Studio Build Tools mit "Desktopentwicklung mit C++".
# CMake und Ninja bringen die Build Tools selbst mit.
#
# Gebaut wird in %LOCALAPPDATA%\BeatBridge\build, NICHT im Projektordner:
# Der liegt in OneDrive, und die laufende Synchronisierung sperrt sonst beim Linken
# die exe (Fehler LNK1104) und spiegelt tausende Objektdateien in die Cloud.
# Fertige exe-Dateien werden anschliessend nach .\build kopiert.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw "Visual Studio Installer nicht gefunden. Build Tools installieren: https://aka.ms/vs/18/release/vs_BuildTools.exe" }
$vsPath = & $vswhere -latest -products * -property installationPath
if (-not $vsPath) { throw "Keine Visual-Studio-Installation gefunden." }
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path $vcvars)) { throw "vcvars64.bat fehlt - fehlt die Arbeitslast 'Desktopentwicklung mit C++'?" }

$cmake = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$ninja = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if (-not (Test-Path $cmake)) { $c = Get-Command cmake -ErrorAction SilentlyContinue; if ($c) { $cmake = $c.Source } else { throw "CMake nicht gefunden." } }

$workDir = Join-Path $env:LOCALAPPDATA "BeatBridge\build"
$outDir = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $workDir, $outDir | Out-Null

$gen = if (Test-Path $ninja) { "-G Ninja -DCMAKE_MAKE_PROGRAM=`"$ninja`"" } else { "" }
$cmd = "`"$vcvars`" >nul && `"$cmake`" -S `"$root`" -B `"$workDir`" $gen -DCMAKE_BUILD_TYPE=Release && `"$cmake`" --build `"$workDir`" --config Release"
# vcvars64.bat schreibt auf manchen Installationen einen Hinweis auf stderr
# ("Der Befehl vswhere.exe ... konnte nicht gefunden werden") und laeuft trotzdem
# erfolgreich durch (Exit 0). Mit $ErrorActionPreference = "Stop" macht PowerShell
# aus jeder stderr-Zeile eines nativen Programms einen NativeCommandError und bricht
# ab - der Build scheiterte dadurch, obwohl nichts fehlgeschlagen war. Maßgeblich ist
# der Rückgabewert, nicht stderr.
$eapAlt = $ErrorActionPreference
$ErrorActionPreference = "Continue"
cmd /c $cmd
$cmdRc = $LASTEXITCODE
$ErrorActionPreference = $eapAlt
if ($cmdRc -ne 0) { throw "Build fehlgeschlagen." }

# Nur die Ziele aus dem Build-Wurzelverzeichnis, nicht CMakes Hilfsprogramme aus CMakeFiles.
# Eine laufende Instanz sperrt ihre eigene Datei - die anderen werden trotzdem kopiert.
$gesperrt = @()
Get-ChildItem $workDir -Filter *.exe | ForEach-Object {
  $name = $_.Name   # im catch unten ist $_ der Fehler, nicht mehr die Datei
  $ziel = Join-Path $outDir $name
  # Eine laufende Instanz, die ohnehin schon den neuen Stand hat, ist kein Grund zur Meldung.
  if (Test-Path $ziel) {
    $z = Get-Item $ziel
    if ($z.Length -eq $_.Length -and $z.LastWriteTimeUtc -eq $_.LastWriteTimeUtc) { return }
  }
  try { Copy-Item $_.FullName $outDir -Force -ErrorAction Stop }
  catch { $gesperrt += $name }
}
if ($gesperrt.Count) {
  Write-Host ""
  Write-Host ("Nicht kopiert (laeuft gerade): " + ($gesperrt -join ", "))
  Write-Host "Mit [q] beenden und build.ps1 erneut aufrufen."
}

# Die Liesmich fuer Empfaenger neben die exe legen, damit beides beisammen liegt.
$liesmich = Join-Path $root "dist\LIESMICH.txt"
if (Test-Path $liesmich) { Copy-Item $liesmich $outDir -Force -ErrorAction SilentlyContinue }

Write-Host ""
Write-Host "Fertig. Zwischendateien: $workDir"
Write-Host "Ergebnisse in $outDir :"
Get-ChildItem $outDir -Filter *.exe | ForEach-Object { Write-Host ("  " + $_.Name + "  " + [math]::Round($_.Length/1KB) + " KB") }
