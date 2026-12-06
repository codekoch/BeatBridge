"""Die Testlieder mit ihren bekannten Tonarten - gemeinsame Liste fuer alle Messskripte.

Tonarten in der Schreibweise der Anzeige (Dur gross, Moll klein). Die Angaben zu den
Spotify-Liedern stammen vom Nutzer, nicht aus dem Internet: Die bequemen Quellen
(Tunebat und Verwandte) sind selbst algorithmisch erzeugt und verwechseln gerade
Dur und Moll.
"""
import os

PROJ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # Projektordner, zwei Ebenen ueber test\werkzeuge
MAT = os.path.join(os.environ["LOCALAPPDATA"], "BeatBridge", "testmaterial")
TEILE = os.path.join(MAT, "playlist_teile")

# Die Eintraege sind (Name, Pfad, Soll-Tonart, Soll-Tempo). Ein Tempo von 0 heisst: nicht
# bekannt - diese Lieder bleiben in den Tempo-Messungen aussen vor.
LIEDER_ROH = [
    # Testsignal und Dateien, die der Nutzer in test\ bereitstellt (Tonart im Dateinamen)
    ("Testsignal",      os.path.join(PROJ, "test", "testbeat.wav"), "e-Moll", 124.0),
    ("Creep",           os.path.join(PROJ, "test", "93BPM_G_Dur_Creep.wav"), "G-Dur", 93.0),
    ("d-Moll-Lied",     os.path.join(PROJ, "test", "72BPM_D_Moll.mp3"), "d-Moll", 72.0),
    ("E-Dur-Lied",      os.path.join(PROJ, "test", "88BPM_E_Dur.mp3"), "E-Dur", 88.0),
    ("Silver Cord",     os.path.join(PROJ, "test", "116BPM_G_Moll_Siver_Cord.wav"), "g-Moll", 116.0),
    ("Ginger",          os.path.join(PROJ, "test", "120BPM_G_Moll_Ginger.wav"), "g-Moll", 120.0),
    # Die Datei hiess zuerst "120BPM_D_Dur_See You.wav". Die Messung sprach dagegen
    # (c doppelt so haeufig wie cis, B-Dur in der Akkordfolge), der Nutzer hat d-Moll
    # bestaetigt (1.12.2026) - die Erkennung lag also richtig und das Soll falsch.
    ("See You",         os.path.join(PROJ, "test", "120BPM_D_Moll_See You.wav"), "d-Moll", 120.0),
    ("Egmont",          os.path.join(PROJ, "test", "80BPM_F_Moll_Egmont.wav"), "f-Moll", 80.0),
    # Eigene Mitschnitte aus Spotify (ausserhalb von OneDrive)
    ("Assez",           os.path.join(MAT, "assez_E_Dur.wav"), "E-Dur", 0.0),
    ("Moving On",       os.path.join(TEILE, "01_Gary_Moore_Moving_On.wav"), "A-Dur", 0.0),
    ("Nothing Yet",     os.path.join(TEILE, "03_Bachman_Turner_Overdrive_You_Ain_t_Seen_.wav"), "A-Dur", 0.0),
    ("Superstition",    os.path.join(TEILE, "04_Gentlemen_s_Blues_Club_Superstition_Thro.wav"), "dis-Moll", 0.0),
    ("In the Air",      os.path.join(TEILE, "05_Phil_Collins_In_the_Air_Tonight_2015_Rem.wav"), "d-Moll", 0.0),
]
# Piano Man (C-Dur) war bis 1.12.2026 dabei; der Nutzer hat die Datei entfernt.

# Die bisherigen Messskripte erwarten Dreier-Tupel; die Tempo-Messung braucht das Tempo.
LIEDER = [(n, p, k) for n, p, k, t in LIEDER_ROH]
TEMPO_LIEDER = [(n, p, t) for n, p, k, t in LIEDER_ROH if t > 0]

NAMEN = ["C", "Des", "D", "Es", "E", "F", "Fis", "G", "As", "A", "B", "H"]
PC = {"c": 0, "des": 1, "cis": 1, "d": 2, "es": 3, "dis": 3, "e": 4, "f": 5,
      "fis": 6, "ges": 6, "g": 7, "as": 8, "gis": 8, "a": 9, "b": 10, "h": 11}


def grundton_pc(tonart):
    """Tonhoehenklasse, die die exe fuer diese Tonart sendet (Moll als paralleles Dur)."""
    import re
    m = re.match(r"^(.+)-(Dur|Moll)$", tonart.strip())
    if not m:
        return None
    pc = PC.get(m.group(1).lower())
    if pc is None:
        return None
    return (pc + 3) % 12 if m.group(2) == "Moll" else pc


def grundton_name(tonart):
    pc = grundton_pc(tonart)
    return NAMEN[pc] if pc is not None else "?"
