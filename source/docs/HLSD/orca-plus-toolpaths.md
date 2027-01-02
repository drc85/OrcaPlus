# Orca PLUS – Quellen und Testwege

Stand 1. Januar 2027. Die lokalen Anpassungen sind im Quellcode dieses Forks enthalten.

## OrcaSlicer und Bambu Lab H3C

- [Nightly 35f76e8f](https://github.com/OrcaSlicer/OrcaSlicer/commit/35f76e8fac8180470821b9c4d5a494cd0f9e411c) mit [73 Änderungen seit 07a536b](https://github.com/OrcaSlicer/OrcaSlicer/compare/07a536bc23763bc1cf8b17f714aa0ae3cb6399dc...35f76e8fac8180470821b9c4d5a494cd0f9e411c).
- [H3C-Profile aus PR 18055](https://github.com/OrcaSlicer/OrcaSlicer/pull/18055), separat aus [1daaa6c4](https://github.com/norjms/OrcaSlicer/commit/1daaa6c417653082ef40493c70e7e7a0c69ec6e3) übernommen. Zum Prüfen in der Druckerauswahl Bambu Lab H3C mit 0,2, 0,4, 0,6 oder 0,8 mm hinzufügen. Vorhandene Online-Profile können neuer sein.
- [Rack-Kalibrierung](https://github.com/OrcaSlicer/OrcaSlicer/pull/18116), [AMS-Zuordnung](https://github.com/OrcaSlicer/OrcaSlicer/pull/18632), [Filament Map](https://github.com/OrcaSlicer/OrcaSlicer/pull/18588) und [externe Spulen](https://github.com/OrcaSlicer/OrcaSlicer/pull/18727) gehören zum Nightly. PLUS enthält zusätzlich [PR 18831 zur Berechnung der Wechselzeit](https://github.com/OrcaSlicer/OrcaSlicer/pull/18831) und [PR 18864 zur Filamentauswahl im Gerätetab](https://github.com/OrcaSlicer/OrcaSlicer/pull/18864). Diese beiden Patches sind getrennt vom Nightly übernommen worden.

## Profile unter Windows

Neue Installationen nutzen `%LOCALAPPDATA%\OrcaPLUS\Orca`. Der bestehende Entwicklungsbuild verwendet weiter `build\UI-Profil\Orca`, wenn dieser Ordner bereits existiert. Die Datei darin heißt aus Kompatibilitätsgründen weiterhin `OrcaSlicer.conf`. Zusätzliche Drucker-Tabs bekommen eigene Arbeitsprofile. Eine 3MF-Datei kann eigene Projekt- und Druckeinstellungen mitbringen.

## Process → Surface & Toolpath

| Funktion | Quelle und Test |
|---|---|
| Fine Layers | [Fine-Layers-Branch](https://github.com/I-changed-a-thing/OrcaSlicer/tree/fine-layers-preview) und [Funktionsdokumentation](fine-layers.md). Unter Extras bei 0,20 mm Schichthöhe die Fine-Layer-Höhe auf 0,05 mm setzen. An einer Schräge die Z-Schritte der Außenwand prüfen. 0 deaktiviert die Funktion. |
| Wave Overhangs | [OrcaSlicer-WaveOverhangs](https://github.com/dennisklappe/OrcaSlicer-WaveOverhangs). Unter Extras einschalten, eine frei spannende Brücke slicen und die Unterseite anschauen. Die Integration greift bei externen Brücken. |
| Conformal Infill | [Bambu Studio](https://github.com/bambulab/BambuStudio/tree/master/src/libslic3r/Fill). Unter Extras aktivieren und im Zylinder bei 15 % eine mittlere Schicht prüfen. Radiale Füllung mit Ausweichmuster für ungeeignete Flächen. |
| SVG Infill | Eigene Implementierung. Unter Extras einschalten und eine SVG mit Vektorpfaden innerhalb der Zeichenfläche wählen. Die Pfade werden als Linien wiederholt. Die Infill-Dichte steuert die Abstände. Aus- und Einschalten lädt eine andere Datei. Das Projekt speichert die aufbereiteten Pfade. Conformal und SVG schließen sich gegenseitig aus. |
| Brick Layers | [Bricklayers](https://github.com/TengerTechnologies/Bricklayers) als Referenz. Eigene Variante für zwei Wände mit Reihenfolge innen nach außen und mindestens 0,16 mm. Zum Testen senkrechte, identische Querschnitte ohne Löcher verwenden und Fine Layers, Vase und Fuzzy Skin ausschalten. |
| Fuzzy top | [Fuzzyficator](https://github.com/TengerTechnologies/Fuzzyficator) als Referenz. Eigene Variante mit kleinen Z-Anhebungen unter Fuzzy Skin oberhalb von Apply fuzzy skin to first layer. Zum Prüfen Bügeln ausschalten. |
| Oberflächen und Blobs | [OGcode](https://ogcode.dabi.design/) und [NozzleBoss](https://github.com/Heinz-Loepmeier/nozzleboss) als Referenzen. Eigene Effekte unter Fuzzy Skin. Für einen Test am ganzen Modell Contour wählen. Für Painted only zuerst Flächen markieren. |

Die Optionen mit Stern für Columns, Mesh und Lace zeigen Geometrievorschauen. Ein druckbarer G-Code-Export für diese drei Vorschauen steht aus.

Weitere SVG-Referenzen sind [ClaySlicer](https://gcodetools.gumroad.com/l/ClaySlicerSubscription) und die [Testmuster von GCodeTools](https://gcodetools.com/freebies).

## Weitere besprochene Projekte

- [FOrcaSlicer](https://github.com/jiyang1018/FOrcaSlicer)
- [Snapmaker Orca Color](https://github.com/davidkrammer/Snapmaker-Orca-Color)
- [OrcaSlicer ImageMap](https://github.com/sentientstardust-dev/OrcaSlicer-ImageMap)
- [Moonraker Obico](https://github.com/TheSpaghettiDetective/moonraker-obico)
