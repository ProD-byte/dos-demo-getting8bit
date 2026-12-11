# Getting 8 Bit – DOS-Demo

Demoscene-Demo zum Lied „Getting 8 Bit“ (4:36): Ein Roboter sitzt nachts am See und spielt Flöte für den Mond.
Läuft unter echtem DOS / DOSBox (VGA Mode 13h, Sound Blaster 8-Bit-PCM per Auto-Init-DMA). Die Demozeit
kommt aus der Abspielposition des DMA-Puffers – Bild und Ton bleiben synchron.

## Aufbau
- `src/dosmain.c` – DOS-Plattform: VGA, Sound Blaster, Tastatur (DJGPP)
- `src/demo.c` – alle Effekte und Szenen, reine Funktion der Zeit
- `src/pcshot.c` – PC-Vorschau: rendert Einzelbilder (BMP) oder Rohvideo für ffmpeg
- `src/gen_*.h` – erzeugt: Schrift (VGA 8x16 aus DOSBox), Roboter, Liedtext mit Wortzeiten, Lautstärke-Hüllkurven
- `werkzeug/` – Generatoren (Python), Whisper-Textzeiten, `blatt.sh` (Vorschaublatt)
- `daten/LIED.RAW` – Musik, 8 Bit unsigned mono, 22222 Hz (SB-Zeitkonstante 211)

## Szenen
| Zeit | Teil | Effekt |
|---|---|---|
| 0:00 | Intro | Sterne, Mond geht auf, Auge/Herz gehen an, Pixelstaub, Titel mit Copper-Balken |
| 0:45 | Vers 1 | See mit Spiegelung und Wellen, Sternbilder, glühende Flöte, Glitch bei „zerbricht“ |
| 1:16 | Refrain | Mond wächst, Silberblau, Noten aus der Flöte |
| 1:44 | Instrumental | Sinus-Scroller + Copper, im See gespiegelt |
| 1:56 | Vers 2 | Maschinenwald mit LEDs (Parallax), Sternschnuppen |
| 2:26 | Refrain 2 | Silberblauer Tunnel, dann Copper + Noten |
| 2:55 | Bridge | Roboterkopf in Großaufnahme, Glitch, Scanlines, flackernder Mond |
| 3:23 | Instrumental | Plasma-Herz + EKG-Linie im Bass-Takt |
| 3:39 | Finale | Morgenröte, Sterne schlafen ein, Sonne geht auf, Herz wird warm, Abspann |

## Bauen
`./build.sh` → `dist/DEMO.EXE`, `dist/LIED.RAW`, `dist/GET8BIT.ZIP` (braucht DJGPP in `D:\Projekte\_werkzeuge\djgpp`).
Vorschau: `werkzeug/pcshot.exe bild.bmp 85` (MinGW aus `D:\Projekte\_werkzeuge\msys64`).
DOS-Optionen: `DEMO -t 120` (ab Sekunde 120), `-nosound`, `-log` (DEMO.LOG), `-dauer 20`.
