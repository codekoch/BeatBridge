# Nimmt eine ganze Spotify-Playlist mit und protokolliert, welcher Titel wo im
# Mitschnitt steht.
#
# Zweck: Die Tonarterkennung soll an Liedern bekannter Tonart gemessen werden. Einzeln
# aufnehmen waere muehsam; hier laeuft die Playlist am Stueck durch, und das Protokoll
# sagt hinterher, welcher Abschnitt zu welchem Lied gehoert.
#
# Zwei Dinge, die beim ersten Versuch schiefgingen und jetzt anders geloest sind:
#
# 1. Der Zeitstempel ist nicht die Wanduhrzeit, sondern die Audioposition im Mitschnitt
#    (aus der Dateigroesse gerechnet). Nur so passen Protokoll und WAV auch dann
#    zusammen, wenn die Aufnahme spaeter anlaeuft oder ein Paket ausfaellt.
#
# 2. Ob noch Musik laeuft, wird am PEGEL DES MITSCHNITTS gemessen, nicht am
#    Spotify-Fenstertitel. Der Titel ist leer, sobald das Fenster geschlossen oder in
#    den Infobereich minimiert wird - Spotify spielt dann weiter, der erste Versuch
#    hielt es aber fuer eine Pause und brach nach 5 von 8 Liedern ab.
#
# Der Fenstertitel wird weiter protokolliert, denn nur er sagt, WELCHES Lied laeuft.
# Deshalb: das Spotify-Fenster waehrend der Aufnahme offen lassen.
#
# Aufruf: playlistaufnahme.ps1 [-Minuten 45] [-Datei <pfad.wav>]
param(
  [int]$Minuten = 45,
  [string]$Datei = ""
)

$exe = Join-Path (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)) "build\BeatBridge.exe"
$ziel = "$env:LOCALAPPDATA\BeatBridge\testmaterial"
if (-not (Test-Path $ziel)) { New-Item -ItemType Directory -Force $ziel | Out-Null }
if ($Datei -eq "") { $Datei = "$ziel\playlist.wav" }
$prot = [System.IO.Path]::ChangeExtension($Datei, ".titel.txt")

Remove-Item $Datei, $prot -ErrorAction SilentlyContinue

# Spitzenpegel der letzten Sekunden des Mitschnitts (0..1). Liest die Datei, in die
# BeatBridge gerade schreibt - sie ist mit Lesefreigabe geoeffnet.
function Get-Spitzenpegel {
  param([string]$Pfad, [int]$Rate, [double]$Sekunden)
  try {
    $fs = [System.IO.File]::Open($Pfad, [System.IO.FileMode]::Open,
          [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
    $wunsch = [int]($Rate * $Sekunden) * 2
    $start = [math]::Max(44, $fs.Length - $wunsch)
    $len = [int]($fs.Length - $start)
    if ($len -lt 2) { $fs.Close(); return 0.0 }
    $fs.Position = $start
    $buf = New-Object byte[] $len
    $fs.Read($buf, 0, $len) | Out-Null
    $fs.Close()
    $max = 0
    # Jedes 32. Sample genuegt fuer die Frage "kommt ueberhaupt Ton an?"
    for ($i = 0; $i + 1 -lt $len; $i += 64) {
      $v = [math]::Abs([BitConverter]::ToInt16($buf, $i))
      if ($v -gt $max) { $max = $v }
    }
    return $max / 32768.0
  } catch {
    return 1.0   # Lesefehler darf die Aufnahme nicht beenden
  }
}

Write-Host "Starte BeatBridge mit Mitschnitt nach $Datei"
$p = Start-Process -FilePath $exe -ArgumentList "--nobrowser", "--record", "$Datei" `
                   -PassThru -WindowStyle Minimized

$t0 = Get-Date
while (((Get-Date) - $t0).TotalSeconds -lt 20) {
  if ((Test-Path $Datei) -and (Get-Item $Datei).Length -gt 1000) { break }
  Start-Sleep -Milliseconds 200
}
if (-not (Test-Path $Datei)) {
  Write-Host "FEHLER: Mitschnitt kam nicht zustande."
  if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
  exit 1
}

# Abtastrate aus dem WAV-Kopf (Byte 24..27), mit Freigabe lesen.
$sr = 44100
try {
  $fs = [System.IO.File]::Open($Datei, [System.IO.FileMode]::Open,
        [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
  $kopf = New-Object byte[] 44
  $fs.Read($kopf, 0, 44) | Out-Null
  $fs.Close()
  $gelesen = [BitConverter]::ToUInt32($kopf, 24)
  if ($gelesen -ge 8000 -and $gelesen -le 192000) { $sr = $gelesen }
  else { Write-Host "WARNUNG: Abtastrate im Kopf unglaubwuerdig ($gelesen), nehme 44100" }
} catch {
  Write-Host "WARNUNG: Kopf nicht lesbar, nehme 44100 Hz"
}
Write-Host ("Aufnahme laeuft, {0} Hz. Spiele jetzt die Playlist ab." -f $sr)
Write-Host "Spotify-Fenster offen lassen - nur daraus ist der Titel zu lesen."
Write-Host ("Ende nach {0} Minuten oder wenn 25 s kein Ton mehr kommt." -f $Minuten)

"# Audiosekunde<TAB>Titel" | Set-Content $prot -Encoding utf8
$letzter = ""
$stillSeit = $null
$t0 = Get-Date
$n = 0
$tonGehabt = $false

while (((Get-Date) - $t0).TotalMinutes -lt $Minuten) {
  if ($p.HasExited) { Write-Host "BeatBridge wurde beendet."; break }
  $pos = [math]::Round(((Get-Item $Datei).Length - 44) / 2.0 / $sr, 2)
  $posText = $pos.ToString([Globalization.CultureInfo]::InvariantCulture)

  $proc = Get-Process Spotify -ErrorAction SilentlyContinue |
          Where-Object { $_.MainWindowTitle -ne "" } | Select-Object -First 1
  $titel = if ($proc) { $proc.MainWindowTitle } else { "(Fenster verborgen)" }
  if ($titel -eq "Spotify" -or $titel -eq "Spotify Premium" -or $titel -eq "Spotify Free") {
    $titel = "(nichts gewaehlt)"
  }
  if ($titel -ne $letzter) {
    ("{0}`t{1}" -f $posText, $titel) | Add-Content $prot -Encoding utf8
    $letzter = $titel
    $n++
    Write-Host ("  {0,8} s  {1}" -f $posText, $titel)
  }

  # Ende nur am Ton entscheiden, nicht am Fenstertitel.
  $pegel = Get-Spitzenpegel -Pfad $Datei -Rate $sr -Sekunden 3.0
  if ($pegel -gt 0.002) {
    $tonGehabt = $true
    $stillSeit = $null
  } elseif ($tonGehabt) {
    if ($null -eq $stillSeit) { $stillSeit = Get-Date }
    elseif (((Get-Date) - $stillSeit).TotalSeconds -gt 25) {
      Write-Host "25 s kein Ton - Aufnahme beendet."
      break
    }
  }
  Start-Sleep -Milliseconds 1000
}

$pos = [math]::Round(((Get-Item $Datei).Length - 44) / 2.0 / $sr, 2)
("{0}`t<ende>" -f $pos.ToString([Globalization.CultureInfo]::InvariantCulture)) |
  Add-Content $prot -Encoding utf8
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Start-Sleep -Seconds 2
Write-Host ("Fertig: {0:N1} s Mitschnitt, {1} Protokolleintraege." -f $pos, $n)
Write-Host "  $Datei"
Write-Host "  $prot"
