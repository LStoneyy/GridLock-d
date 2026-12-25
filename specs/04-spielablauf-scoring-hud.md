# Spec 04: Spielablauf, Scoring & HUD

## Ziel
Ein vollständiger Durchlauf: Level starten, fahren, Kollisionen zählen, Ziel erreichen, Ergebnis sehen, weiter.

## Umfang
`src/core/session.*`, `src/core/scoring.*`, `src/game/screens/{play,result}.*`, `src/game/render/{world,hud}.*`, `tests/`.

## Session
Eine `Session` ist ein Versuch an einem Level und kennt kein raylib.

```cpp
class Session {
public:
    explicit Session(const Level&);
    void step(const DriveInput&, double dt);
    void reset();
    // Zustand: Ready → Driving → Finished
};
```

- **Ready:** wartet, Uhr steht. Die erste Fahreingabe (Gas oder Rückwärts) wechselt zu Driving; Lenken allein startet nicht.
- **Driving:** Physik, Uhr, Treffer. Zeit wird in ganzen Schritten gezählt, nicht als Fließkommasumme.
- **Finished:** sobald alle vier Ecken des Autos in der Zielzone liegen (Rand zählt als innen). Kein Anhalten, keine Ausrichtung verlangt. Danach ändern sich Zeit und Punkte nicht mehr.
- Ein Treffer im selben Schritt wie das Ziel zählt noch.
- `reset()` stellt den Anfangszustand vollständig her, inklusive Kontaktzeiten der Trefferzählung.

## Scoring
```text
overtime = max(0, floor(zeit − parTime))
score    = max(0, startScore − hitPenalty × treffer − secondPenalty × overtime)
```
Standard: 1000 / 100 / 5.

| Sterne | Bedingung |
| --- | --- |
| 3 | 0 Treffer und `overtime == 0` |
| 2 | sonst, Punkte ≥ 60 % von `startScore` |
| 1 | sonst, Level geschafft |

Bei 0 Punkten läuft das Level weiter.

## HUD
Leiste mit 14 px Höhe über dem Spielfeld, verdeckt nie das Level:

```text
LV 01   SCORE 1000   HITS 0   00:07/00:15   [R] RESET
```

- Pixel-Schrift ohne Kantenglättung, ganzzahlige Position und Größe. Alles muss auch bei `LV 100`, `HITS 99` und `09:59` passen; größere Zeiten werden als `09:59` angezeigt.
- Nach Ablauf der Par-Zeit wechselt die Zeit die Farbe.
- Bei Treffer blinkt `HITS` kurz und der Punktabzug erscheint.
- `[R] RESET` ist auch per Maus klickbar (Koordinaten über den Viewport aus Phase 1).

## Bildschirme
- **Play:** R startet jederzeit sofort neu, ohne Rückfrage und ohne Übergang.
- **Result:** Punkte, Treffer, Zeit, Sterne. Enter = nächstes Level, R = nochmal. Nach dem letzten Level erscheint ein Abschlussbild, Enter beginnt von vorn.
- Esc beendet bis Phase 8 das Spiel.
- Startparameter `--level <Nummer>` (Position in der Liste, ab 1) springt zum Testen direkt in ein Level. Ungültige Werte: Meldung und Exit-Code 2.
- Fensterfokus verloren: Eingaben gelten als losgelassen, die Simulation pausiert.

## Nicht-Ziele
Levelauswahl, gespeicherter Fortschritt, endgültige Grafik, Sound.

## Tests
- Uhr steht in Ready und nach Finished; Lenken startet sie nicht.
- Ziel: drei Ecken innen reicht nicht, vier reichen; gedrehte Zielzone.
- Scoring an den Grenzen: genau Par, Par + 0,99 s, Par + 1 s, Untergrenze 0, genau 600 Punkte, eigene `scoring`-Werte.
- `reset()` nach beliebigem Verlauf ist gleich einer neuen Session.

## Abnahme
- [ ] Level 001 ist von Start bis Ergebnis spielbar.
- [ ] R wirkt in Play und Result innerhalb eines Frames.
- [ ] HUD-Extremwerte per Screenshot geprüft.
- [ ] Alle Tests grün.
