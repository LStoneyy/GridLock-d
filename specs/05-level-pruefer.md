# Spec 05: Level-Prüfer

## Ziel
Ein Kommandozeilenwerkzeug, das für jedes Level belegt: Es ist gültig, hat einen Weg mit Reserve und ist mit normalen Tasteneingaben ohne Kollision schaffbar.

## Umfang
`src/core/solver.*`, `src/tools/level_check.cpp`, CTest-Eintrag, `tests/`.

## Solver
Hybrid-A* über Pose der Hinterachse und Fahrtrichtung.

- Raster: 2 px, 5°, Fahrtrichtung. Im Knoten bleibt die exakte Pose gespeichert.
- Schritte: vorwärts/rückwärts × Lenkung {−35°, 0°, +35°}, Bogenlänge 3 px. **Keine Zwischenwinkel**, weil Tasten sie nicht halten können.
- Kollision mit demselben Code wie im Spiel, das Auto aber rundum um **1 px vergrößert** (26 × 14). Zwischenposen höchstens 1 px auseinander.
- Kosten: Weglänge + 20 je Richtungswechsel + 2 je Lenkwechsel. Heuristik: Dijkstra-Abstand auf einem 2D-Raster vom Ziel aus, wobei Zellen nur gesperrt sind, wenn der kleinste halbe Autoquerschnitt dort sicher nicht passt.
- Ziel: das **unvergrößerte** Auto liegt vollständig in der Zielzone.
- Obergrenze 3 Mio. expandierte Knoten; danach „nicht gefunden“. Das ist kein Beweis der Unlösbarkeit, gilt aber als Fehlschlag.
- Hat das Startauto rundum weniger als 1 px Abstand, meldet der Prüfer das als eigenen Fehler und sucht nicht weiter.

## Bot
Fährt den Weg in einer echten `Session` nur über `DriveInput`:

1. Aufeinanderfolgende gleiche Schritte zu Abschnitten zusammenfassen.
2. Pro Abschnitt: im Stand einschlagen, mit höchstens 20 px/s fahren, am Abschnittsende anhalten.
3. Von der tatsächlichen Pose neu planen, bis das Ziel erreicht ist. Gelingt das Neuplanen mit 1 px Zuschlag nicht, mit 0,5 px wiederholen.

Bestanden, wenn das Ziel mit **0 Kollisionen** und höchstens 100 Abschnitten erreicht wird.

## Kommandozeile
```text
gridlock-check [--json] [--no-bot] <Datei oder Verzeichnis>...
```

Ausgabe je Level: Status, Weglänge, Richtungswechsel, geschätzte Zeit, Botzeit, expandierte Knoten. Geschätzte Zeit = `Länge / 35 + 0,8 × Richtungswechsel` Sekunden.

Zusätzlich eine Warnung, wenn `parTime` unter dem 1,5-Fachen der geschätzten Zeit liegt. Warnungen ändern den Exit-Code nicht.

Exit-Codes: 0 alles bestanden, 1 mindestens ein Level fehlerhaft, 2 falscher Aufruf.

## Nicht-Ziele
Beweisbar optimale Wege, Levelgenerator, Hinweise im Spiel.

## Tests
- Leeres Feld: Weg gefunden, 0 Richtungswechsel, Länge nahe Luftlinie.
- Ausfahrt hinter geschlossener Wand: nicht gefunden, terminiert.
- Lücke mit 13 px (Auto passt, Reserve fehlt): nicht gefunden. Gerade Lücke mit 18 px: gefunden.
- Sackgasse, die Rangieren erzwingt: mindestens ein Richtungswechsel.
- Jede Pose des Wegs ist mit dem Spielcode kollisionsfrei.
- Bot schafft Level 001 mit 0 Treffern.
- Zwei Läufe liefern dasselbe Ergebnis.

## Abnahme
- [ ] `gridlock-check data/levels` läuft als CTest.
- [ ] Release-Build: Solver je Level unter 2 s, Bot je Level unter 30 s.
- [ ] Kurzanleitung „Level hinzufügen und prüfen“ in der README.
