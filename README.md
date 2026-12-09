# thisismade VCA-1

Ein **Stereo-Bus-Kompressor im VCA-Stil** als **VST3**- und **CLAP**-Plugin, gebaut mit **JUCE 8** (C++17).
Bedienung und Wertebereiche orientieren sich am klassischen Konsolen-Bus-Kompressor der 1980er
(G-Bus-Prinzip), das Aussehen am thisismade-Design von CLA-1 und CDP-2.

VCA-Kompressor (Voltage-Controlled Amplifier), der als Stereo-Bus-Kompressor konzipiert ist.
Er wird primär auf dem Master-Bus (Mixbus) oder Drum-Buses eingesetzt, um die einzelnen Spuren eines Mixes
klanglich zusammenzufügen („Glue"-Effekt), die Dynamik zu straffen und dem Mix mehr Kohäsion, Punch und Präsenz zu verleihen.

![thisismade VCA-1 – Oberfläche](data/thisismade-VCA-1.png)

*Vorschau der Oberfläche mit denselben Maßen und Farben wie im Plugin-Code, erzeugt mit
`tools/preview.py` – kein Screenshot des laufenden Plugins.*

## Bedienung

| Element | Funktion |
|---|---|
| **01 THRESHOLD** −20 … +20 dB | Einsatzpunkt. 0 dB am Regler entspricht −18 dBFS. |
| **02 MAKEUP** 0 … +20 dB | Aufholverstärkung hinter der Regelung. |
| **03 ATTACK** | 0.1 / 0.3 / 1 / 3 / 10 / 20 / 30 ms |
| **04 RELEASE** | 0.1 / 0.3 / 0.4 / 0.6 / 0.8 / 1.2 s / Auto (zweistufig, programmabhängig) |
| **05 RATIO** | 1.5 / 2 / 3 / 4 / 10 / 20 / X (X = 100:1). Das Knie wird mit steigender Ratio härter. |
| **06 COMPRESSOR in** | Kompressor ein/aus (Auto Fade bleibt aktiv). |
| **07 S/C HPF** off … 185 Hz | Hochpass (12 dB/Okt.) im Sidechain, damit Bässe weniger pumpen. |
| **08 MIX** dry … wet | Parallelkompression. |
| **09 OVERSAMPLING** off / 2x / 4x | Rechnet intern mit höherer Abtastrate; die Latenz wird dem Host gemeldet. |
| **10 SIDECHAIN external s/c** | Regelung über den Sidechain-Eingang des Plugins. |
| **11 FADE RATE** 1 … 60 s, **12 AUTO FADE** | Blendet den Ausgang in der gewählten Zeit aus und wieder ein. |
| **VU-Meter** | Gain Reduction 0 … 20 dB als Zeiger und als Zahl. |
| **undo / redo, a / b, Presets** | Schritte zurück/vor, zwei Einstellungen vergleichen, 15 Werkspresets. |

Doppelklick auf einen Regler setzt ihn zurück.

## Technik

- Feed-forward-Regelung im dB-Bereich, Spitzenwert-Detektor über den lauteren Kanal (stereo gekoppelt)
- Kennlinie mit weichem Knie (12 dB bei 1.5:1 bis 1 dB bei X)
- Auto-Release: schnelle Stufe (0,15 s) und langsame Stufe (lädt in 0,4 s, erholt sich in 2 s)
- Oversampling mit Polyphasen-IIR-Halbbandfiltern (`juce::dsp::Oversampling`)
- Mono und Stereo, optionaler Sidechain-Bus

Das ist eine eigene digitale Umsetzung des Prinzips, **keine Schaltungsemulation** eines
bestimmten Geräts. Zeitkonstanten des Auto-Release, Kniebreiten und Presets sind eigene Festlegungen.

| Datei | Inhalt |
|---|---|
| `Source/PluginProcessor.*` | Parameter, Regelung, Oversampling, Presets, Zustand |
| `Source/PluginEditor.*` | Oberfläche (700 × 700), VU-Meter, Regler, Tasten |
| `Source/Presets.h` | Werkspresets |
| `tests/Tests.cpp` | 46 Signalprüfungen (Kennlinie, Zeiten, Oversampling, Sidechain, Zustand) |
| `tools/preview.py` | erzeugt das Vorschaubild |
| `packaging/build-deb.sh`, `packaging/build-macos.sh` | bauen Debian-Paket und macOS-Installer |
| `.github/workflows/build.yml` | baut VST3 und CLAP für Linux, Windows und macOS |

## Bauen

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE 8.0.6 und die [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (für CLAP) werden
dabei automatisch geladen. Die Plugins liegen danach unter
`build/thisismadeVCA1_artefacts/Release/VST3/thisismade VCA-1.vst3` und
`build/thisismadeVCA1_artefacts/Release/CLAP/thisismade VCA-1.clap`.

Linux braucht vorher:
`sudo apt install libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev`

## Installieren

Fertige Dateien liegen unter [**Releases**](../../releases/latest); Zwischenstände als Artefakte unter **Actions**.

| System | Artefakt | Installation |
|---|---|---|
| Ubuntu / Debian | `thisismade-VCA-1-ubuntu-deb` | `sudo apt install ./thisismade-vca-1_*_amd64.deb` → `/usr/lib/vst3` und `/usr/lib/clap` |
| Linux ohne Paket | `thisismade-VCA-1-linux-vst3`, `thisismade-VCA-1-linux-clap` | Ordner `thisismade VCA-1.vst3` nach `~/.vst3/`, Datei `thisismade VCA-1.clap` nach `~/.clap/` kopieren |
| Windows | `thisismade-VCA-1-windows-vst3`, `thisismade-VCA-1-windows-clap` | nach `C:\Program Files\Common Files\VST3` bzw. `C:\Program Files\Common Files\CLAP` kopieren |
| macOS (Intel + Apple Silicon) | `thisismade-VCA-1-macos-pkg` | `.pkg` doppelt anklicken → `/Library/Audio/Plug-Ins/VST3` und `/CLAP` |
| macOS ohne Installer | `thisismade-VCA-1-macos-vst3`, `thisismade-VCA-1-macos-clap` | nach `/Library/Audio/Plug-Ins/VST3` bzw. `/Library/Audio/Plug-Ins/CLAP` kopieren |

Das Debian-Paket baut `packaging/build-deb.sh`, den macOS-Installer `packaging/build-macos.sh`, jeweils aus dem fertigen VST3 und CLAP.

macOS: Das Plugin ist ad hoc signiert, aber nicht von Apple notarisiert. Blockiert macOS den Installer:
Systemeinstellungen → Datenschutz & Sicherheit → „Dennoch öffnen“.

## Lizenz

Der Quellcode von thisismade VCA-1 steht unter der [BSD-3-Clause-Lizenz](LICENSE).

Das Plugin wird mit JUCE 8 gebaut. JUCE selbst steht unter AGPLv3 oder einer kommerziellen JUCE-Lizenz;
für die fertig gebauten Plugin-Dateien gelten deshalb zusätzlich die Bedingungen von JUCE.
