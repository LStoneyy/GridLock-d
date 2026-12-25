# Spec 03: Level-System

## Ziel
Level kommen ausschließlich aus JSON-Dateien. Ein neues Level braucht nur eine neue Datei.

## Umfang
`src/core/level.*`, `src/core/level_repo.*`, `data/levels/001-first-exit.json`, Umstellung der Testszene, `tests/`.

## Dateien und Reihenfolge
- `data/levels/NNN-slug.json`, Muster `^[0-9]{3,}-[a-z0-9-]+\.json$`.
- Sortierung nach Nummer (numerisch), dann Dateiname. Doppelte Nummern sind ein Fehler.
- Die Level-ID ist der Dateiname ohne Endung. Angezeigt wird die Position in der Liste.
- Alle Level werden beim Start geladen; das reicht auch für einige hundert kleine Dateien.

## Format, Version 1

```json
{
  "formatVersion": 1,
  "name": "First Exit",
  "size": [320, 166],
  "parTime": 20,
  "start": { "pos": [40, 83], "angle": 0 },
  "exit": { "pos": [300, 83], "size": [36, 28], "angle": 0 },
  "cars": [
    { "type": "sedan", "pos": [160, 40], "angle": 90 },
    { "type": "sedan", "pos": [160, 126], "angle": 90 }
  ],
  "walls": []
}
```

| Feld | Pflicht | Bedeutung |
| --- | --- | --- |
| `formatVersion` | ja | muss 1 sein |
| `name` | ja | 1–24 Zeichen, druckbares ASCII |
| `size` | ja | Breite, Höhe; höchstens 320 × 166 |
| `parTime` | ja | Sekunden, > 0 |
| `start` | ja | Mittelpunkt und Winkel des Spielerautos |
| `exit` | ja | Zielzone; `angle` optional, Standard 0 |
| `cars` | ja | darf leer sein; `color` optional (0–5), sonst aus dem Index abgeleitet |
| `walls` | ja | `pos`, `size`, `angle` optional; jede Seite ≥ 4 px |
| `scoring` | nein | Objekt mit `startScore` (> 0), `hitPenalty`, `secondPenalty` (je ≥ 0), ganze Zahlen; jeder Schlüssel einzeln optional, fehlende behalten den Standard aus Spec 04 |

- Koordinaten: Ursprung oben links im Spielfeld, Einheit Pixel, `pos` ist immer der **Mittelpunkt**.
- Winkel in Grad, 0 = Osten, positiv = im Uhrzeigersinn.
- Fahrzeugtypen (Länge × Breite): `compact` 20×11, `sedan` 24×12, `van` 28×13, `truck` 38×14. Das Spielerauto hat immer die Maße von `sedan`; beide nutzen dieselbe Konstante.
- Kleinere Level werden im Spielfeld zentriert.

## Validierung
Fehler enthalten Datei, Feldpfad und Grund, z. B. `003-x.json: cars[2].type: unknown vehicle type "bus"`. Es werden alle Fehler einer Datei gesammelt.

Geprüft wird:
- Pflichtfelder, Typen, endliche Zahlen, Wertebereiche; unbekannte Felder sind Fehler (fängt Tippfehler).
- Startauto und Zielzone liegen vollständig im Spielfeld.
- Startauto überlappt kein Hindernis und liegt nicht schon im Ziel.
- Zielzone: kurze Seite ≥ 16 px, lange Seite ≥ 28 px.
- Kein Hindernis überlappt die Zielzone. Geparkte Autos überlappen weder einander noch Wände. Wände dürfen sich überlappen.

Verhalten: Das Spiel überspringt ungültige Level mit Meldung auf stderr. Gibt es kein gültiges Level, erscheint eine lesbare Fehlermeldung im Fenster. Der Prüfer aus Phase 5 behandelt jeden Fehler als Fehlschlag.

## Schnittstelle

```cpp
struct LevelLoadResult { std::optional<Level> level; std::vector<std::string> errors; };
LevelLoadResult parseLevel(std::string_view json, std::string_view fileName);
struct LevelRepo { std::vector<Level> levels; std::vector<std::string> errors; };
LevelRepo loadLevels(const std::filesystem::path& dir);
```

nlohmann/json erscheint nur in `.cpp`-Dateien. Keine Ausnahme verlässt diese Funktionen.

## Nicht-Ziele
Editor, Levelpakete, Scrolling, Lösbarkeitsprüfung.

## Tests
- Beispiel oben lädt mit den erwarteten Werten.
- Je ein Test pro Validierungsregel, kaputtes JSON, falsche Typen, leere Datei.
- Sortierung: `002` vor `010` vor `100` vor `1000`; doppelte Nummern werden gemeldet.
- Ein kaputtes Level verhindert nicht das Laden der übrigen.
- 500 erzeugte Level laden in unter 1 s (Release).

## Abnahme
- [ ] Neue Datei erscheint nach Neustart ohne Neubau im Spiel.
- [ ] Keine Leveldaten mehr im Code.
- [ ] Alle Tests grün.
