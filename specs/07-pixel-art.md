# Spec 07: Pixel-Art

## Ziel
Einheitliche, gut lesbare Pixel-Optik statt Platzhalterformen, ohne Änderung an Spielmechanik oder Hitboxen.

## Umfang
`src/game/render/{palette,sprites,world,hud}.*`.

## Anforderungen

### Palette
- Eine feste Palette mit höchstens 32 Farben in `palette.hpp`. Rendering-Code benutzt nur diese Namen.
- Das Spielerauto hat eine Farbe, die kein geparktes Auto bekommt. Zusätzlich unterscheidet es sich durch ein Dachmuster, damit es nicht nur über Farbe erkennbar ist.

### Sprites
- Definiert als Zeichenraster im Code (ein Zeichen = ein Pixel, Zeichen → Palettenrolle), beim Start in Texturen mit Punktfilter umgewandelt.
- Compile-Time- oder Startprüfung: Rastermaße entsprechen exakt den Fahrzeugmaßen aus Spec 03.
- Vier Fahrzeugtypen, je sechs Farben über Palettentausch, plus Spielerauto.
- Alle Sprites blicken nach Osten (Winkel 0). Schatten fallen in Weltkoordinaten immer in dieselbe Richtung.

### Drehung
- Darstellungswinkel auf 5°-Schritte gerundet, Position auf ganze Pixel. Physik bleibt unberührt.
- Gerundet wird auf den nächsten Schritt, also höchstens 2,5° Abweichung. An den Ecken des Spielerautos sind das bis 0,6 px durch den Winkel plus bis 0,7 px durch die Positionsrundung, zusammen höchstens etwa 1,3 px. Fällt das beim Schrammen auf, wird auf feinere Schritte gewechselt.
- Zeichnen ausschließlich in den Low-Res-Canvas, nie direkt ins Fenster.

### Welt
- Asphalt mit dezenter, deterministischer Körnung (keine Zufallswerte pro Frame).
- Parkmarkierungen werden aus geparkten Autos und dem Start abgeleitet und sind rein dekorativ.
- Wände mit Kante, damit ihre Kollisionsfläche klar erkennbar ist.
- Zielzone mit gestreiftem Rand und animiertem Richtungspfeil; bleibt auch ohne Farbe erkennbar.

### Rückmeldung
- Vorderräder zeigen den Lenkwinkel, Bremslicht beim Bremsen, Rückfahrlicht beim Rückwärtsfahren.
- Treffer: kurze Funken (höchstens 8 Partikel, 0,3 s). Kein Bildschirmwackeln.
- Effekte beeinflussen die Simulation nicht.

## Nicht-Ziele
PNG-Pipeline, Tag/Nacht, Fahrzeugauswahl, Sound.

## Tests
- Sprite-Maße entsprechen den Hitboxen; jedes Zeichen ist definiert.
- Winkelrundung: 0°, 2,4°, 2,6°, 359° und negative Winkel.

## Abnahme
- [ ] Screenshots aller 10 Level gesichtet: Spielerauto, Ziel und Hindernisse sofort unterscheidbar, auch in Graustufen.
- [ ] Keine Mischfarben bei 3×.
- [ ] `gridlock-check` liefert dieselben Ergebnisse wie vor der Phase.
- [ ] Mindestens 60 FPS auf dem Zielrechner.
