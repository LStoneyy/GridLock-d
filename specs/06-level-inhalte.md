# Spec 06: Die 10 Level

## Ziel
Zehn faire, unterscheidbare Level mit steigender Schwierigkeit. Danach ist der Prototyp spielbar.

## Voraussetzung
Fahrgefühl aus Phase 2 ist freigegeben. Spätere Änderungen an `VehicleParams` erfordern eine neue Prüfung aller Level.

## Umfang
`data/levels/001-…` bis `010-…`. Kein Spielcode; Fehler in Physik oder Prüfer werden gesondert behoben.

## Maße als Richtwert
Auto 24×12, Wenderadius 20 px. Für das Ausparken aus einer 18 px breiten Querlücke in einem Zug braucht die Gasse geometrisch rund 24 px, mit 1 px Reserve rund 27 px.

| Gasse | Wirkung |
| --- | --- |
| ≥ 40 px | entspannt |
| 32–39 px | verlangt sauberes Einlenken |
| 27–31 px | sehr eng, ein Zug gerade noch möglich |
| < 27 px | Rangieren nötig |

Querlücken und Durchfahrten sind mindestens 18 px breit. Bei 16 px bliebe exakt die Solver-Reserve von 1 px je Seite, das Raster würde dort unzuverlässig.

## Level

| # | Datei | Name | Idee | Richtungswechsel im Solver-Weg |
| --- | --- | --- | --- | --- |
| 1 | `001-first-exit` | First Exit | Geradeaus über einen leeren Platz | 0 |
| 2 | `002-right-turn` | Right Turn | Aus einer Querlücke in eine breite Gasse | 0 |
| 3 | `003-back-out` | Back Out | Wand vor der Nase, rückwärts ausparken | 1 |
| 4 | `004-slalom` | Slalom | Versetzte Autos in Schlangenlinie umfahren | 0 |
| 5 | `005-parallel` | Parallel | Längs zwischen zwei Autos eingeparkt | ≥ 1 |
| 6 | `006-narrow-aisle` | Narrow Aisle | Querlücke, Gasse 27–31 px, Kurve am Ende | 0–2 |
| 7 | `007-bad-parker` | Bad Parker | Schräg abgestellte Autos ragen in die Gasse | ≥ 1 |
| 8 | `008-dead-end` | Dead End | Falsche Seite ist zu, in einer Nische wenden | ≥ 2 |
| 9 | `009-delivery-day` | Delivery Day | Lkw blockieren den direkten Weg, enger Umweg | ≥ 2 |
| 10 | `010-gridlockd` | GridLock'd | Enge Längslücke, schmale Gasse und Wendung kombiniert | ≥ 3 |

## Regeln für Fairness
- Ziel und Weg sind vom ersten Moment an vollständig sichtbar.
- Mindestens 2 px Abstand rund um das Startauto.
- Schwierigkeit entsteht durch Raum, nicht durch Zeitdruck: `parTime` = geschätzte Zeit × 2,5, aufgerundet auf 5 s, mindestens 15 s.
- Jedes Level führt eine Idee ein oder kombiniert bekannte. Keine zwei Level nutzen dieselbe Anordnung.
- Abkürzungen, die die Levelidee umgehen, werden geschlossen. Kontrolle über Richtungswechsel und Weg des Solvers.
- Geschätzte Zeiten müssen nicht streng steigen, der Durchschnitt der Level 6–10 liegt aber über dem der Level 1–5.

## Vorgehen je Level
Entwurf → `gridlock-check` → Screenshot ansehen → Maße anpassen → Par-Zeit setzen.

## Abnahme
- [ ] `gridlock-check data/levels`: 10 von 10 bestanden, Bot überall 0 Kollisionen, keine Warnungen.
- [ ] Richtungswechsel entsprechen der Tabelle.
- [ ] Screenshots aller Level gesichtet.
- [ ] **Spieltest durch den Nutzer:** alle 10 geschafft, Reihenfolge fühlt sich ansteigend an. Rückmeldungen sind eingearbeitet oder notiert.
