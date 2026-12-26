# Spec 08: Menü, Fortschritt & Paket

## Ziel
Das Spiel ist über ein Menü bedienbar, merkt sich Ergebnisse und lässt sich sauber installieren.

## Umfang
`src/core/progress.*`, `src/game/screens/menu.*`, Install-Regeln, `packaging/`, `README.md`, `tests/`.

## Menü
- Titel und Levelraster mit 5 × 4 Feldern pro Seite, blätterbar. Muss mit 300+ Leveln funktionieren.
- Jedes Feld zeigt Nummer und beste Sterne; der Name des gewählten Levels steht unten.
- Bedienung: Pfeile/WASD, Enter, Maus. Esc beendet im Menü.
- Beim Start ist das erste noch nicht geschaffte Level gewählt.
- **Alle Level sind freigeschaltet.** Für einen Prototyp ist freies Testen wichtiger als eine Sperre.
- Esc führt aus Play und Result zurück ins Menü. `--level` funktioniert weiter.

## Fortschritt
- Datei `$XDG_DATA_HOME/gridlockd/progress.json`, sonst `~/.local/share/gridlockd/progress.json`.
- Inhalt: `{"formatVersion": 1, "levels": {"001-first-exit": {"score": 1000, "stars": 3, "hits": 0, "timeMs": 7420}}}`
- Es wird der beste Lauf gespeichert: höhere Punktzahl, bei Gleichstand kürzere Zeit. Sterne werden unabhängig davon als Bestwert geführt.
- Schreiben über temporäre Datei im selben Verzeichnis und `rename`.
- Beschädigte Datei wird nach `progress.json.bak` verschoben, das Spiel startet mit leerem Stand. Bei unbekannter, neuerer Version wird nichts überschrieben.
- Nicht schreibbares Verzeichnis: Meldung auf stderr, Spiel läuft weiter.
- Einträge zu unbekannten Leveln bleiben erhalten.

## Paket
- `cmake --install` legt ab: `bin/gridlockd`, `bin/gridlock-check`, `share/gridlockd/levels/`, `share/applications/gridlockd.desktop`, ein Icon unter `share/icons/hicolor/`, Lizenztexte der Abhängigkeiten.
- Abhängigkeiten installieren keine eigenen Header oder Bibliotheken mit.
- CPack erzeugt ein `.tar.gz`, das nach dem Entpacken direkt startet.
- README: Installation, Steuerung, Levelformat, Projektstruktur, Screenshot.

## Offene Frage
Das Repo hat noch keine Lizenz. Vor einer Veröffentlichung muss der Nutzer eine wählen.

## Nicht-Ziele
Flatpak, AppImage, AUR, Einstellungsmenü, Cloud-Speicherstände.

## Tests
- Fortschritt: fehlend, gültig, beschädigt, neuere Version, unbekannte Level, Bestwertregeln.
- Pfadwahl mit und ohne `XDG_DATA_HOME` (relative Werte werden ignoriert).
- Seitenberechnung bei 0, 1, 20, 21 und 300 Leveln.

## Abnahme
- [x] Installation in ein leeres Präfix startet von beliebigem Arbeitsverzeichnis.
- [x] Archiv entpackt und gestartet, ohne Zugriff auf den Quellordner.
- [x] Ergebnisse überstehen einen Neustart.
- [x] Alle Tests grün, `gridlock-check` 10 von 10.
