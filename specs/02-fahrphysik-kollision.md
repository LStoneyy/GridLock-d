# Spec 02: Fahrphysik & Kollision

## Ziel
Ein Auto, das sich nach Auto anfühlt, und eine Kollision, die nie klemmt oder Hindernisse durchdringt. Alles in `core`, sichtbar in einer fest codierten Testszene.

## Umfang
`src/core/vehicle.*`, `src/core/collision.*`, Testszene in `src/game`, `tests/`.

## Fahrmodell
Kinematisches Einspurmodell, Referenzpunkt Hinterachse, dann Umrechnung auf den Mittelpunkt.

```cpp
struct DriveInput { bool throttle, reverse, left, right; };
struct VehicleState { Pose pose; double speed; double steer; }; // pose = Mittelpunkt
void stepVehicle(VehicleState&, const DriveInput&, const VehicleParams&, double dt);
```

| Parameter | Wert |
| --- | --- |
| Länge × Breite | 24 × 12 px |
| Radstand, Achsen bei ±7 px | 14 px |
| Max. Lenkwinkel | 35° (Radius Hinterachse ≈ 20 px) |
| Lenkrate / Rückstellrate | 180°/s / 240°/s |
| Max. Tempo vorwärts / rückwärts | 70 / 40 px/s |
| Beschleunigung | 60 px/s² |
| Bremsen (Gegenrichtung) | 160 px/s² |
| Ausrollen | 40 px/s² |

- Drehrate = `speed / Radstand × tan(steer)`. Bei Tempo 0 dreht sich das Auto also nicht. Die Räder dürfen im Stand einschlagen.
- Links und rechts gleichzeitig gilt als keine Lenkung, Gas und Rückwärts gleichzeitig als kein Gas.
- Bremsen endet bei Tempo 0; bleibt die Taste gedrückt, beschleunigt das Auto in die neue Richtung.
- Ausrollen überschwingt nie über 0.

## Kollision
- OBB gegen OBB über SAT, Ergebnis `{overlap, normal, depth}`. Die Normale zeigt vom Hindernis zum Auto. Reine Berührung (Tiefe 0) ist keine Kollision.
- Ablauf pro Schritt: Pose integrieren → Überlappungen finden → tiefste zuerst entlang der Normalen lösen, höchstens 4 Durchläufe.
- Bleibt danach eine Überlappung, wird die letzte freie Pose wiederhergestellt und `speed = 0` gesetzt. **Invariante:** Nach jedem Schritt ist das Auto überlappungsfrei (Toleranz 0,001 px).
- Tempoänderung einmal pro Schritt für die tiefste Überlappung, aber nur, wenn sich das Auto entlang der Fahrtrichtung auf das Hindernis zubewegt (`speed × dot(heading, normal) < 0`). Mit `f = |dot(heading, normal)|`:
  `speed = speed × (1 − f) − bounce`, wobei `bounce = f × 0,25 × speed`, betragsmäßig höchstens 15 px/s. Das gilt nur für einen neuen Kontakt (siehe Trefferzählung). Bei anhaltendem Kontakt entfällt der Rückprall, stattdessen gilt `|speed| ≤ Höchsttempo × (1 − f)`: Frontal bleibt das Auto stehen, flach schrammt es zügig entlang.
- **Trefferzählung:** Ein Kontakt meldet ein `CollisionEvent {obstacleId, impactSpeed}`, wenn dieses Hindernis zuvor mindestens 0,3 s nicht berührt wurde. Dauerkontakt zählt einmal; ein begonnener Kontakt gilt weiter, solange das Auto weniger als 0,1 px entfernt bleibt. Berührung ohne Überlappung beginnt keinen Kontakt. Zwei Hindernisse gleichzeitig sind zwei Treffer.
- Die Spielfeldgrenze besteht aus vier Wänden außerhalb des Felds mit einer gemeinsamen `obstacleId`.
- Höchsttempo 70 px/s ergibt rund 0,6 px pro Schritt. Mit mindestens 4 px dicken Wänden ist Tunneln ausgeschlossen.

## Testszene
Eine Parkreihe, ein schräges Auto, eine Wand. Platzhalterrechtecke genügen. R setzt zurück.

## Nicht-Ziele
Leveldateien, Punkte, Drift, Schadensmodell, bewegliche Hindernisse.

## Tests
- Im Stand mit Lenkeingabe bleibt der Winkel exakt gleich.
- Volleinschlag ergibt einen Kreis mit Radius 20 px (±1 %) an der Hinterachse.
- Rückwärts mit Linkseinschlag dreht entgegengesetzt zu vorwärts.
- Höchsttempi werden nicht überschritten; Ausrollen endet exakt bei 0.
- SAT: getrennt, überlappend, rotiert, ineinander enthalten, reine Berührung.
- Frontalaufprall: Rückprall mit höchstens 15 px/s, genau ein Event.
- 5 s gegen eine Wand drücken: genau ein Event.
- Zufallstest mit festem Seed, 100.000 Schritte: Invariante hält, keine NaN.
- Determinismus: gleiche Eingaben, bitgleicher Endzustand im selben Build.

## Abnahme
- [ ] Alle Tests grün, auch mit Sanitizern.
- [ ] Testszene fahrbar mit WASD und Pfeilen.
- [ ] **Spieltest durch den Nutzer:** Fahrgefühl freigegeben, bevor Phase 6 Level baut.
