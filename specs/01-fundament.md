# Spec 01: Fundament

## Ziel
Ein baubares Projekt mit Fenster, scharf skaliertem Low-Res-Canvas, festem Zeitschritt und lauffähigen Tests.

## Umfang
`CMakeLists.txt`, `CMakePresets.json`, `cmake/Dependencies.cmake`, `.gitignore`, `README.md`, `src/core/math.hpp`, `src/game/{main.cpp,app.*,canvas.*,input.*,paths.*}`, `tests/`.

## Anforderungen

### Build
- CMake ≥ 3.28, C++20, Presets `debug` (mit ASan/UBSan) und `release`.
- Targets: `gridlock_core` (statisch, ohne raylib), `gridlockd` (Spiel), `gridlock_tests`.
- Eigener Code mit `-Wall -Wextra -Wpedantic`; Warnungen aus Abhängigkeiten zählen nicht.
- Abhängigkeiten über `FetchContent` mit `URL_HASH`; doctest nur bei `BUILD_TESTING`:

| Paket | URL | SHA-256 |
| --- | --- | --- |
| raylib 6.2 | `https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz` | `df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee` |
| nlohmann/json 3.12.0 | `https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz` | `42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa` |
| doctest 2.5.3 | `https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz` | `174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331` |

### Canvas
- `RenderTexture2D` 320×180, `TEXTURE_FILTER_POINT`.
- Skalierung `max(1, floor(min(w/320, h/180)))`, zentriert, Rest schwarz. `w`/`h` sind die echten Framebuffer-Maße.
- Fenster startet mit 960×540, frei skalierbar, Mindestgröße 320×180, F11 schaltet Vollbild.
- Die Skalierungsrechnung ist eine reine Funktion in `core` (`Viewport computeViewport(int w, int h)`) samt Umrechnung Fenster- zu Canvas-Koordinaten.

### Hauptschleife
- Fester Schritt `dt = 1/120 s` mit Akkumulator; Frame-Zeit auf 0,25 s begrenzt.
- Rendering interpoliert zwischen vorigem und aktuellem Zustand.
- Tastendrücke mit Einmalwirkung werden pro Frame erfasst und genau einmal verarbeitet, auch wenn in einem Frame kein Simulationsschritt läuft.
- `SetExitKey(KEY_NULL)`, damit Esc später „zurück“ bedeuten kann. In dieser Phase beendet Esc das Spiel.

### Pfade
Datenverzeichnis in dieser Reihenfolge: `$GRIDLOCKD_DATA_DIR`, `<exe-Verzeichnis>/data`, `<exe-Verzeichnis>/../share/gridlockd`. Das Build legt `data` neben dem Binary als Symlink auf den Quellordner an. Exe-Verzeichnis über `/proc/self/exe`.

### Mathe
`Vec2` (double), `Pose {Vec2 pos; double angle;}`, `Obb {Vec2 center; Vec2 half; double angle;}`. Winkel intern in Radiant, 0 = Osten, positiv = im Uhrzeigersinn (y zeigt nach unten).

### README
Beschreibung korrigieren (eigenes Auto fahren statt Schiebepuzzle), Bauanleitung und benötigte Systempakete ergänzen.

## Nicht-Ziele
Fahrzeug, Level, HUD.

## Tests
- `computeViewport`: 320×180 → 1×, 960×540 → 3×, 1000×600 → 3× mit Offset (20, 30), 200×100 → 1×.
- Koordinatenumrechnung hin und zurück, Punkte im Rand werden als außerhalb erkannt.
- Vektorrotation und OBB-Ecken.

## Abnahme
- [ ] `cmake --preset release && cmake --build --preset release` läuft auf frischem Checkout durch.
- [ ] `ctest` grün, auch mit Sanitizern.
- [ ] Testmuster im Canvas ist bei 3× ohne Mischfarben (per Screenshot geprüft).
- [ ] `gridlock_core` linkt nicht gegen raylib.
- [ ] Ergebnis der Wayland-Prüfung bei gebrochener Skalierung ist in der README notiert.
