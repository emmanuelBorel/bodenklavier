# Startanleitung – Bodenklavier

Diese Anleitung beschreibt den Start der Tiefenkamera- und der RGB-Version sowie der wichtigsten Testprogramme. Alle Befehle werden im Projektverzeichnis ausgeführt:

```bash
cd ~/bodenklavier
```

Liegt das Projekt an einem anderen Ort, stattdessen in dieses Verzeichnis wechseln. Eine grafische Sitzung mit Bildschirm ist für die OpenCV-Fenster erforderlich. Tastaturbefehle funktionieren, wenn ein Anwendungsfenster den Fokus hat.

## Voraussetzungen

- Raspberry Pi beziehungsweise Linux-Rechner mit C++17-Compiler, CMake und `pkg-config`.
- OpenCV mit ArUco-Modul sowie die Entwicklungsbibliotheken für SDL2 und SDL2_mixer. Die RGB-Anwendung verwendet `cv::aruco::ArucoDetector`; die installierte OpenCV-Version muss diese API bereitstellen.
- Für die Tiefenkamera: Orbbec Astra, OpenNI2 und ein passendes OpenNI2-Gerätetreiberpaket. CMake erwartet das SDK unter `OpenNI_2.3.0.86_202210111155_4c8f5aa4_beta6_a311d/`. Das SDK ist laut `.gitignore` nicht Bestandteil eines frischen Checkouts und muss separat bereitgestellt werden.
- Für die RGB-Version: eine mit V4L2 nutzbare Kamera. Das Programm öffnet Kameraindex `0`; gegebenenfalls muss der Index in `src_cpp/bodenklavier_rgb.cpp` angepasst werden.
- Für die Tonausgabe: funktionierende Audioausgabe und 24 WAV-Dateien für C4 bis B5 unter `media/sounds_piano/`. Die Audiodateien sind ebenfalls in `.gitignore` eingetragen und müssen lokal vorhanden sein.

Die vorhandenen Klaviersamples können, sofern die Salamander-Quelldateien und `ffmpeg` installiert sind, mit `python3 scripts/generate_piano_samples.py` erzeugt werden. Das Skript erwartet das Projekt ausdrücklich unter `~/bodenklavier` und die SFZ-Datei unter `media/piano_samples/SalamanderGrandPianoV3_44.1khz16bit/SalamanderGrandPianoV3.sfz`.

## Kompilieren

```bash
cmake -S . -B build
cmake --build build -j 2
```

CMake sucht die Abhängigkeiten bereits bei der Konfiguration, auch wenn nur eine einzelne Anwendung benötigt wird. Nach Änderungen kann der zweite Befehl erneut ausgeführt werden. Bei fehlender `libOpenNI2.so` zur Laufzeit kann vor dem Start der SDK-Pfad gesetzt werden:

```bash
export OPENNI2_REDIST="$PWD/OpenNI_2.3.0.86_202210111155_4c8f5aa4_beta6_a311d/sdk/libs"
export LD_LIBRARY_PATH="$OPENNI2_REDIST${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
```

## Bodenklavier mit Orbbec Astra

1. Kamera und Audioausgabe anschließen, Matte und Kamera fest positionieren und die Matte freihalten.
2. Anwendung aus dem Projektverzeichnis starten:

   ```bash
   ./build/bodenklavier_visual
   ```

   Falls die Audioausgabe über PulseAudio beziehungsweise PipeWire erfolgen soll, kann alternativ `SDL_AUDIODRIVER=pulseaudio ./build/bodenklavier_visual` verwendet werden.
3. Bei vorhandener ArUco-Referenz `tests/aruco/aruco_reference.yml` startet die automatische Kalibrierung. Marker IDs 0 bis 3 müssen entsprechend der Referenz sichtbar sein; das Programm wartet auf 30 gültige Bilder. Mit **M** kann zur manuellen Kalibrierung gewechselt werden. Dazu im RGB-Fenster die vier Ecken in dieser Reihenfolge anklicken: oben links, oben rechts, unten rechts, unten links.
4. Nach erfolgreicher Kalibrierung die leere Matte im Bild lassen und **C** drücken. Dadurch wird die Tiefenreferenz aufgenommen. Anschließend können die Tasten betreten werden.

| Taste | Funktion |
|---|---|
| **A** | Automatische ArUco-Kalibrierung neu starten, sofern die Referenzdatei geladen wurde |
| **M** | Manuelle Kalibrierung starten |
| **R** | Kalibrierung und Tiefenreferenz zurücksetzen |
| **C** | Leere Matte als Tiefenreferenz aufnehmen |
| **Q** | Anwendung beenden |

Nach einer Neukalibrierung muss die Tiefenreferenz erneut mit **C** aufgenommen werden. Die Erkennung basiert auf Tiefenänderungen und weist tatsächlichen Bodenkontakt noch nicht zuverlässig nach. Für die Zuordnung der Tiefen- zur Farbbildgeometrie ist die Registrierung `DEPTH_TO_COLOR` wichtig; ihren Status zeigt die Anwendung an.

## Bodenklavier mit RGB-Kamera

Die RGB-Anwendung erwartet `config/calibration/rgb_reference.yml` mit Bildgröße und Mattenecken sowie `config/calibration/rgb_aruco_points.yml` mit vier Markerreferenzen. Die gespeicherten Werte gelten für den jeweiligen Aufbau. Sind sie vorhanden und passen zum Aufbau:

```bash
./build/bodenklavier_rgb
```

Die Marker 0 bis 3 sichtbar platzieren und die Matte zunächst freihalten. Nach der Ausrichtung **C** drücken, um das aktuelle entzerrte Bild als leere RGB-Referenz aufzunehmen. Erst danach werden Bildänderungen für die Tastenerkennung ausgewertet. Bei vier erkannten Markern wird die Transformation aktualisiert; ansonsten verwendet das Programm die zuletzt gültige beziehungsweise die initiale Transformation.

| Taste | Funktion |
|---|---|
| **C** | Leere Matte als RGB-Referenz aufnehmen |
| **H** | Schattenfilter ein- oder ausschalten |
| **S** | Aktuelles Kamerabild als `config/calibration/rgb_aruco_reference.png` speichern |
| **Q** | Anwendung beenden |

### RGB-Referenz für einen neuen Aufbau erstellen

Die beiden Hilfsprogramme sind nicht als CMake-Ziele eingetragen und können separat kompiliert werden:

```bash
c++ -std=c++17 src_cpp/rgb_manual_calibration.cpp -o build/rgb_manual_calibration $(pkg-config --cflags --libs opencv4)
c++ -std=c++17 src_cpp/rgb_aruco_reference.cpp -o build/rgb_aruco_reference $(pkg-config --cflags --libs opencv4)
```

1. `./build/rgb_manual_calibration` starten. Die Ecken oben links, oben rechts, unten rechts und unten links anklicken und mit **S** speichern. **R** setzt die Auswahl zurück, **Q** beendet das Programm.
2. Ein Kamerabild desselben Aufbaus mit sichtbaren Markern 0 bis 3 als `config/calibration/rgb_aruco_reference.png` bereitstellen. Die RGB-Anwendung kann ein solches Bild mit **S** speichern, benötigt dafür aber bereits eine gültige `rgb_aruco_points.yml` zum Start.
3. `./build/rgb_aruco_reference` ausführen. Das Programm liest die manuelle Kalibrierung und das Referenzbild und schreibt `config/calibration/rgb_aruco_points.yml`. Anschließend die RGB-Anwendung starten und mit **C** die leere Matte aufnehmen.

Die Hilfsprogramme und die RGB-Anwendung verwenden Kameraindex 0 beziehungsweise die gespeicherte Bildauflösung. Nach Änderungen an Kamera, Position, Auflösung oder Matte die Referenzen erneut prüfen und gegebenenfalls erstellen.

## Tests und Experimente

Die folgenden Programme sind CMake-Ziele und werden mit dem allgemeinen Build-Befehl erstellt:

```bash
./build/aruco_test             # Marker im Astra-Farbbild prüfen; Q beendet
./build/aruco_calibration      # ArUco-Referenz interaktiv erstellen
./build/aruco_auto_test        # automatische Kalibrierung mit Referenz prüfen
./build/aruco_module_test      # Laden der ArUco-Referenz prüfen
./build/bodenkontakt_experiment
```

Im ArUco-Kalibrierungsprogramm zeigen die Terminalmeldungen die Bedienung: **A** erfasst Marker, **M** erlaubt die Auswahl der vier Mattenecken, **S** speichert die Referenz, **R** löscht die manuell gewählten Ecken und **Q** beendet. Die Referenzdatei wird dabei überschrieben. `aruco_auto_test` benötigt diese Referenz; **S** speichert dort eine Kontrollaufnahme.

Das Bodenkontakt-Experiment legt beim Start eine neue Sitzung unter `evaluation/bodenkontakt/session_XX/` an. Im RGB-Fenster zuerst eine ROI mit der Maus auswählen, dann bei leerer Matte **R** für die Referenz drücken. Mit **1** bis **5** einen Zustand auswählen und mit **C** die Aufnahme bestätigen; **X** bricht die Auswahl ab und **Q** beendet. Die Messwerte und ROI-Bilder werden im Sitzungsordner gespeichert. Eine vorhandene Sitzung mit Konfiguration und Tiefenreferenz kann bei unverändertem Aufbau fortgesetzt werden:

```bash
./build/bodenkontakt_experiment --resume session_03
```

`session_03` ist ein Beispiel und muss durch eine tatsächlich fortsetzbare Sitzung ersetzt werden. Weitere Angaben zu Messgrößen stehen in `tests/bodenkontakt/README.md`.

`./build/bodenklavier_depth` ist ein früher Tiefen-Prototyp mit fünf festen Zonen, ohne grafische Oberfläche und ohne die vollständige Audioverarbeitung; er kann im Terminal mit **Strg+C** beendet werden.

## Fehlersuche

- **Kamera wird nicht geöffnet:** USB-Verbindung, Zugriffsrechte und bei RGB den Kameraindex prüfen. Bei Astra zusätzlich OpenNI2-SDK und Gerätetreiber kontrollieren.
- **Keine oder falsche Kalibrierung:** Bildauflösung und feste Position von Kamera, Matte und Markern prüfen; die passende Referenzdatei für den Aufbau neu erstellen.
- **Keine Tastenerkennung:** Nach der Kalibrierung die leere Matte mit **C** aufnehmen und sicherstellen, dass das richtige Anwendungsfenster aktiv ist.
- **Kein Ton:** Audioausgabe und Dateien in `media/sounds_piano/` prüfen; bei PulseAudio/PipeWire gegebenenfalls die oben genannte SDL-Umgebungsvariable verwenden.
- **Bibliothek nicht gefunden:** CMake-Ausgabe und Laufzeitpfad für OpenNI2 prüfen; anschließend neu konfigurieren beziehungsweise `LD_LIBRARY_PATH` wie oben setzen.
