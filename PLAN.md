# GridLock'd: Implementierungsplan

2D-Top-Down-Ausparkspiel in Pixel-Art für Linux. Der Spieler steuert **nur das eigene Auto** aus engen Parklücken zu einer markierten Ausfahrt. Geparkte Autos und Wände sind statisch.

Status: Planung abgeschlossen, noch kein Spielcode. Jede Phase hat eine Spec unter [`specs/`](specs/).

## 1. Tech-Stack

**Entscheidung: C++20 + raylib 6.2, CMake, nlohmann/json, doctest.**

| Kandidat | Stand (Dez. 2026) | Größe | Bewertung |
| --- | --- | --- | --- |
| **C++ + raylib** | 6.2 | Spielbinary ca. 1,2 MB (gemessen, siehe unten) | Kein Editor, keine Laufzeitumgebung, volle Kontrolle über Canvas und Physik. **Gewählt.** |
| LÖVE (Lua) | 11.5 stabil (Dez. 2023); für 12 kein stabiles Release gefunden | ca. 5 MB plus Bibliotheken | Guter Zweitplatzierter. Braucht die LÖVE-Laufzeit, keine statische Typisierung. |
| Python + pygame-ce | 2.5.8 | ca. 22 MB (Arch-Paket `python-pygame`) plus Python | Schnell zu schreiben, aber Verteilung schwerer; der Level-Solver (Phase 5) wäre in reinem Python deutlich langsamer. |
| Godot 4 | 4.7.2 | Editor ca. 175 MB installiert | Stark, aber für ein Spiel mit einem Bildschirm und eigener Fahrphysik überdimensioniert. |

Größen von LÖVE, pygame und Godot: installierte Größe laut Arch-/CachyOS-Paketquellen.

**Machbarkeitstest auf dem Zielrechner** (Wegwerfcode, nicht im Repo): raylib 6.2 und nlohmann/json über CMake `FetchContent` gebaut, Release-Binary gestrippt 1,24 MB, raylib statisch gelinkt. Ein 320×180-Canvas wurde mit Punktfilter auf 960×540 skaliert: ein Pixel ergab exakt 3×3 Pixel, keine Mischfarben. Das Fenster lief dabei über X11 (unter Wayland also XWayland), siehe Risiken.

Abhängigkeiten werden auf Version **und** SHA-256 festgenagelt (Werte in [Spec 01](specs/01-fundament.md)). Lizenzen: raylib zlib, nlohmann/json MIT, doctest MIT.

## 2. Leitentscheidungen

1. **Simulation ohne raylib.** Physik, Kollision, Level und Scoring liegen in `gridlock_core` und sind ohne Fenster testbar. Spiel, Tests und Level-Prüfer benutzen denselben Code.
2. **Fester Zeitschritt, 120 Hz.** Deterministisch und unabhängig von der Bildrate; das Rendering interpoliert.
3. **1 Welteinheit = 1 Canvas-Pixel.** Canvas 320×180: oben 14 px HUD, darunter 320×166 Spielfeld. *Seit Phase 9: Canvas 640×360, 1 Welteinheit = 2 Canvas-Pixel.*
4. **Eigene Physik statt Engine.** Kinematisches Einspurmodell plus OBB-Kollision (SAT). Für ein bewegtes Objekt genügt das.
5. **Ein Level = eine JSON-Datei.** Neues Level: Datei in `data/levels/` ablegen, kein Code, kein Manifest.
6. **Fairness wird geprüft.** Ein Solver sucht für jedes Level einen Weg mit Sicherheitsabstand, ein Bot fährt ihn mit normalen Tasteneingaben in der echten Physik.
7. **Sprites als Pixelraster im Code.** Keine Binärassets nötig, Farbvarianten per Palette. PNGs lassen sich später ergänzen.

## 3. Projektstruktur

```text
GridLock-d/
├── CMakeLists.txt, CMakePresets.json
├── cmake/Dependencies.cmake
├── data/levels/001-….json … 010-….json
├── src/
│   ├── core/            # gridlock_core, ohne raylib
│   │   ├── math.hpp         Vec2, Pose, OBB
│   │   ├── vehicle.*        Fahrphysik, Fahrzeugtypen
│   │   ├── collision.*      SAT, Trennvektor
│   │   ├── level.*          Level-Struct, JSON, Validierung
│   │   ├── level_repo.*     Verzeichnis laden und sortieren
│   │   ├── session.*        ein Levelversuch: Zeit, Treffer, Ziel
│   │   ├── scoring.*        Punkte und Sterne
│   │   ├── solver.*         Hybrid-A*
│   │   └── progress.*       Spielstand
│   ├── game/            # gridlockd, mit raylib
│   │   ├── main.cpp, app.*, canvas.*, input.*, paths.*
│   │   ├── render/          world, hud, sprites, palette
│   │   └── screens/         menu, play, result
│   └── tools/level_check.cpp
├── tests/
├── packaging/           # .desktop, Icon
└── specs/
```

Abhängigkeitsrichtung: `game` und `tools` → `core`. `core` kennt weder raylib noch Fenster.

## 4. Spielregeln

**Steuerung:** WASD/Pfeile fahren und lenken, R Reset (auch als anklickbarer HUD-Button), Enter weiter, Esc zurück, F11 Vollbild.

**Fahrgefühl:** Gas baut Tempo auf, ohne Gas rollt das Auto aus, die Gegenrichtung bremst zuerst. Das Auto dreht sich nur, wenn es rollt. Wendekreis und Radstand entsprechen etwa einem echten Pkw.

**Kollision:** Frontal prallt das Auto leicht zurück, seitlich schrammt es entlang. Ein Kontakt zählt einmal, nicht pro Frame.

**Ziel:** Alle vier Ecken des Autos liegen in der Zielzone. Anhalten ist nicht nötig.

**Punkte:** `max(0, 1000 − 100 × Kollisionen − 5 × volle Sekunden über Par)`. Die Uhr startet mit der ersten Fahreingabe. 0 Punkte beenden das Level nicht.

**Sterne:** 3 = keine Kollision und innerhalb Par; 2 = mindestens 600 Punkte; 1 = geschafft.

## 5. Phasen

| # | Phase | Ergebnis | Hängt ab von |
| --- | --- | --- | --- |
| 1 | [Fundament](specs/01-fundament.md) | Fenster mit scharfem Low-Res-Canvas, Zeitschritt, Tests laufen | – |
| 2 | [Fahrphysik & Kollision](specs/02-fahrphysik-kollision.md) | Fahrbares Auto mit Hindernissen in Testszene | 1 |
| 3 | [Level-System](specs/03-level-system.md) | Level kommen aus JSON, Fehler werden klar gemeldet | 2 |
| 4 | [Spielablauf, Scoring & HUD](specs/04-spielablauf-scoring-hud.md) | Kompletter Durchlauf: fahren, Ziel, Ergebnis, nächstes Level | 3 |
| 5 | [Level-Prüfer](specs/05-level-pruefer.md) | `gridlock-check` prüft Lösbarkeit | 3, 4 |
| 6 | [10 Level](specs/06-level-inhalte.md) | 10 geprüfte Level, **Prototyp spielbar** | 4, 5 |
| 7 | [Pixel-Art](specs/07-pixel-art.md) | Endgültige Optik statt Platzhalterformen | 4 |
| 8 | [Menü, Fortschritt & Paket](specs/08-menue-fortschritt-paket.md) | Levelauswahl, Spielstand, Installation | 6, 7 |
| 9 | [Feinere Grafik & Einstellungen](specs/09-grafik-einstellungen.md) | 640×360, neue Fahrzeuge, Kennzeichnung des eigenen Autos, Anzeige-Einstellungen | 7, 8 |
| 10 | [Level 11–20](specs/10-level-11-20.md) | 10 weitere geprüfte Level | 6, 9 |

Jede Phase endet mit grünem Build ohne Warnungen im eigenen Code, grünen Tests, geprüftem Diff und einem startbaren Spiel.

## 6. Teststrategie

- **Unit-Tests (doctest, headless):** Physik, SAT, Parser, Scoring, Solver, Spielstand.
- **Datentest:** `gridlock-check data/levels` läuft als CTest und prüft jedes Level.
- **Determinismus:** gleiche Eingabefolge ergibt gleichen Endzustand.
- **Sichtprüfung:** Screenshots des Canvas bei 1×, 3× und krummer Fenstergröße.
- **Spieltest durch dich:** Fahrgefühl und Schwierigkeit lassen sich nicht automatisch bewerten. Feste Termine: nach Phase 2 und Phase 6.

## 7. Risiken

| Risiko | Gegenmaßnahme |
| --- | --- |
| XWayland-Fenster kann bei gebrochener Desktop-Skalierung vom Compositor unscharf skaliert werden | In Phase 1 prüfen; bei Bedarf GLFW mit Wayland-Unterstützung bauen |
| Rotierte Low-Res-Sprites flimmern | Darstellung auf 5°-Schritte runden, Physik bleibt stufenlos |
| Auto verkeilt sich zwischen Hindernissen | Fallback auf letzte freie Pose, Tempo 0 |
| Solver findet Weg, der für Menschen unangenehm ist | 1 px Sicherheitsabstand, nur Volleinschlag/geradeaus, dazu Spieltest |
| Fahrgefühl passt nicht | Alle Werte in `VehicleParams`; Änderungen lösen erneute Levelprüfung aus |

## 8. Nicht im Prototyp

Sound und Musik, Level-Editor, Gamepad, scrollende Kamera, bewegte Hindernisse, Online-Ranglisten, Windows/macOS. Das Levelformat ist versioniert, damit es später erweitert werden kann.

## 9. Getroffene Annahmen

- Spieltexte sind **Englisch** (wie die README), Plan und Specs Deutsch.
- Die README beschreibt derzeit ein „sliding puzzle“. Das widerspricht der Anforderung, dass nur das eigene Auto fährt, und wird in Phase 1 korrigiert.
- Zeit kostet erst nach Ablauf der Par-Zeit Punkte, damit vorsichtiges Rangieren nicht bestraft wird.
