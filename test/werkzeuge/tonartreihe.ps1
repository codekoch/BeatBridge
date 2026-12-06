# Misst die Tonarterkennung an allen Testliedern.
# Aufruf: tonartreihe.ps1 <terzgewicht>
param([double]$Terz = 0)

$proj = (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$tmp = $env:TEMP
$lieder = @(
  @{ d = "$env:LOCALAPPDATA\BeatBridge\testmaterial\assez_E_Dur.wav";             soll = "E-Dur";  n = "Assez" },
  @{ d = "$proj\test\93BPM_G_Dur_Creep.wav";      soll = "G-Dur";  n = "Creep" },
  @{ d = "$proj\test\89BPM_C_Dur_Piano_Man.wav";  soll = "C-Dur";  n = "Piano Man" },
  @{ d = "$proj\test\72BPM_D_Moll.mp3";           soll = "d-Moll"; n = "d-Moll-Lied" },
  @{ d = "$proj\test\88BPM_E_Dur.mp3";            soll = "E-Dur";  n = "E-Dur-Lied" },
  @{ d = "$proj\test\testbeat.wav";               soll = "e-Moll"; n = "Testsignal" }
)
Write-Host ("== Terz-Gewicht {0} ==" -f $Terz)
Write-Host "Lied            Soll     erkannt   ab       Wechsel  gesendet"
$richtig = 0
foreach ($l in $lieder) {
  $a = & "$proj\build\bb_offline.exe" $l.d --terzgew $Terz
  $i = ($a | Select-String "^--- Tonart ---").LineNumber
  $j = ($a | Select-String "^--- Ausgabe an den Deluge").LineNumber
  $zeilen = $a[$i..($j-2)] | Where-Object { $_ -match "^\s+\d+\.\d+ s: " }
  $erg = (($a | Select-String "^Ergebnis:.*(Dur|Moll)" | Select-Object -First 1) -replace "Ergebnis:\s+","" -replace "\s+\(.*","").Trim()
  $erste = if ($zeilen.Count -gt 0) { ($zeilen[-1] -replace "\s+s:.*","").Trim() + " s" } else { "-" }
  $snd = ($a | Select-String "-> Grundton (\S+)" | Select-Object -First 1)
  $gesendet = if ($snd) { ($snd.Matches.Groups[1].Value) } else { "nichts" }
  $ok = if ($erg -eq $l.soll) { "OK " } else { "    " }
  if ($erg -eq $l.soll) { $richtig++ }
  Write-Host ("{0,-15} {1,-8} {2}{3,-8} {4,-8} {5,-7} {6}" -f $l.n, $l.soll, $ok, $erg, $erste, $zeilen.Count, $gesendet)
}
Write-Host ("richtig: {0} von {1}" -f $richtig, $lieder.Count)
