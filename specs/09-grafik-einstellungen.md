# Spec 09: Feinere Grafik und Einstellungen

## Ziel
Schärfere Assets, ein sofort erkennbares eigenes Auto und Anzeige-Einstellungen im Hauptmenü. Fahrphysik und Level bleiben unverändert.

## Zeichenfläche
- 640×360 statt 320×180. Eine Welteinheit (Level, Physik) sind jetzt **2 Canvas-Pixel** (`kPixelsPerUnit`). Das löst die Festlegung „1 Einheit = 1 Pixel“ aus Spec 01 ab.
- HUD 28 px hoch, Spielfeld 640×332. Weiterhin kein Blending und kein Weichzeichnen.

## Assets
- Fahrzeuge doppelt so fein (Limousine 48×24 px) mit Licht- und Schattenton, Scheiben, Spiegeln und Radkästen.
- Asphalt mit Körnung und Rissen, abgenutzte Parklinien, Bordstein und Grünstreifen um kleinere Level.
- Die Palette hat höchstens 64 Farben. Darstellungswinkel werden auf 2,5° gerundet.

## Eigenes Auto
- Kräftiges Cyan mit weißen Streifen; geparkte Autos sind bewusst gedämpft.
- Durchgehende helle Kontur, die auch ohne Farbsehen auffällt.
- Bis zum Losfahren blinkt die Kontur, und ein Pfeil mit „YOU“ zeigt auf das Auto.

## Einstellungen
- Erreichbar über SETTINGS im Hauptmenü. Gespeichert in `$XDG_CONFIG_HOME/gridlockd/settings.json`, sonst `~/.config/gridlockd/settings.json`.
- Fenstermodus (Fenster, randlos, Vollbild), Auflösung, Bildwiederholrate, FPS-Limit, VSync, Skalierung, FPS-Anzeige.
- Skalierung: ganzzahlig (alle Pixel gleich groß) oder fensterfüllend.
- Die Bildwiederholrate wirkt nur im Vollbild, sonst bestimmt sie der Desktop.
- Die Simulation läuft unabhängig davon immer mit 120 Hz.
- Fehlende oder ungültige Einzelwerte fallen auf ihren Standard zurück. Beschädigte Dateien werden wie beim Fortschritt behandelt (Spec 08).
