# Playtests, Bug-Reports und automatische Tests

Drei Ebenen, die ineinandergreifen:

| Ebene | Wer | Wo | Wofür |
|---|---|---|---|
| **Playtest** | du, von Hand | QEMU-VM (Mac OS 9.2.2, G3), `tools/playtest.sh` | Spielt es sich wie das Original? Findet Bugs, die kein Skript findet |
| **Regression** | Claude, automatisch | Linux-Host-Build, `tools/regress.sh` | Bleibt alles, was schon ging, auch nach jeder Änderung gleich (Tutorials bis zum Ende, Logik-Trace = Original)? |
| **Abnahme** | Claude, automatisch | PowerBook G3 (`mac-hw-test`) | Ein Feature gilt erst als fertig, wenn es dort wie das Original läuft (AGENTS.md) |

Jeder Bug aus einem Playtest wird zu einem automatischen Test (unten „Vom Bug zum Test“),
damit er nicht wiederkommt.

## 1. Playtest in der VM

```bash
tools/playtest.sh
```

Das baut die neueste Version dieses Checkouts (`retro68/build-german-debug`, nur was sich
geändert hat), kopiert sie in das Playtest-Image und bootet Mac OS 9 in einem Fenster.
Das Spiel startet nach ca. 30 s von selbst (Startobjekte).

- `tools/playtest.sh --pull` holt vorher den neuesten Stand von `origin/main`
  (nur bei sauberem Arbeitsbaum).
- `--engine dingus` testet Mac OS 8.6 auf einem 604 (sehr langsam, nur vor Releases).
- `--reset` nimmt ein frisches OS-Image. Die Spielstände sind dann weg, die letzte
  Session hat eine Kopie in `Save/`.
- Das Playtest-Image (`$EMU_WORK_DIR/s4-playtest`) ist ein anderes als das der
  automatischen Smoke-Tests. Deine Spielstände bleiben also zwischen den Playtests erhalten.

Bedienung: Ins Fenster klicken fängt die Maus, Strg+Alt+G gibt sie frei. Rechtsklick geht
mit der rechten Maustaste oder mit Strg+Klick. Ende: das Spiel beenden, dann im Finder
*Spezial > Ausschalten*. So landet alles auf der Platte. Das Fenster einfach zu schließen
geht auch, dann fehlen aber evtl. die letzten Logzeilen.

Während des Spiels, in einem zweiten Terminal:

```bash
tools/playtest.sh shot bauplatz-falsch
```

Das macht einen Screenshot der VM nach `.playtest/<session>/shots/` (Uhrzeit im Namen).

Nach dem Ende liegt alles in `.playtest/<datum>-<commit>/` (git-ignoriert, bleibt lokal):

- `info.txt`: Commit, Build, Maschine, Start und Ende
- `S4PPC-Debug.log`: das Log des Ports (u. a. die „unported“-Zeilen)
- `S4INPUT.txt`: **jede deiner Eingaben** als abspielbares Autotest-Skript (Option
  `record_input=1`): Klicks mit Spielkoordinaten, Tasten, Logik-Tick bzw. Wartezeit davor
- `Save/`: die Spielstände der VM, `shots/`: die Screenshots

Hinweise: QEMU emuliert, das Tempo sagt nichts über das PowerBook (Zahlen nur von dort).
Die VM hat keine 3D-Hardware, es läuft immer der Software-Renderer.

## 2. Bugs melden

```bash
tools/playtest.sh report            # zur letzten Session
tools/playtest.sh report <session>  # zu einer älteren (tools/playtest.sh list)
```

Das öffnet eine vorausgefüllte Vorlage im Editor (`$EDITOR`, sonst nano): Titel, was
passiert ist, was hätte passieren sollen, wo und wann, wie oft, Schwere. Version, Session,
Zahl der Eingaben und die letzten Logzeilen trägt das Skript selbst ein. Nach einer
Rückfrage legt es ein **GitHub-Issue** im privaten Repo an (Labels `playtest`, `bug`). Der
Text bleibt in `.playtest/<session>/report.md`. `--dry-run` zeigt nur die Vorlage.
Screenshots kannst du im Browser ins Issue ziehen. Ich finde sie aber auch so über die
Session.

Ohne Skript (z. B. vom Handy): *New issue > Playtest-Bug* auf GitHub, gleiche Felder.

Ein guter Report:

- **Ein Bug pro Issue.** Der Titel sagt, *was* *wo* falsch ist („T3: Bäcker backt nicht,
  obwohl Mehl da ist“).
- **Erwartung:** wie im Original, laut Tutorial-Text oder einfach „sollte nicht abstürzen“.
- **Schwere** (bestimmt die Reihenfolge):
  1. Absturz / Hänger / Spiel geht nicht weiter (Tutorial bleibt stehen)
  2. Spiel falsch (Wirtschaft, Siedler, Kampf, Skript)
  3. Grafik / Ton / Text
  4. Bedienung / Tempo
- Die Session nicht löschen, solange das Issue offen ist (`S4INPUT.txt` und `Save/` sind
  der Weg zum Nachstellen).
- Vorher die Liste **„Bekannt, nicht melden“** unten ansehen.

## 3. Was Claude mit einem Issue macht

1. `gh issue list --label playtest`, die Session `.playtest/<id>` lesen (Log, Eingaben,
   Screenshots, Saves).
2. **Nachspielen:** `tools/playtest.sh replay <id>` spielt `S4INPUT.txt` auf dem Host-Build
   ab. Tutorials sind deterministisch (Seed aus der Karte), Eingaben im Spiel kommen am
   selben Logik-Tick an. Bei Spielen mit Zufallsstart, bei Ziehen mit der Maus (es wird
   nur Drücken/Loslassen aufgenommen) oder wenn der Bug VM-spezifisch ist, geht es nur
   näherungsweise. Dann bleibt QEMU (`EMU_AUTOTEST=<S4INPUT.txt> tools/os9-emu.sh all`)
   oder das PowerBook.
3. **Mit dem Original vergleichen:** dieselben Eingaben in s4ref (`s4ref`-Skill), Bild und
   Logik-Trace vergleichen (`compare_screens.py`, `compare_ticks.py`). Ein Bug ist nur
   dann einer, wenn der Port vom Original abweicht.
4. **Test anlegen:** die Eingaben gekürzt bis kurz nach dem Bug als
   `tests/autotest/bugs/issue-<N>.txt`, mit einer Prüfung in `tests/regress.txt`, die
   *fehlschlägt*, solange der Bug da ist (Logzeile, Trace gegen Referenz oder `file`).
5. Fixen (Original zuerst analysieren, `s4-re`), Regression grün, PowerBook.
6. Issue mit dem Commit schließen (`Fixes #N` in der Commit-Nachricht) und einen Punkt in
   die Prüfliste unten, damit du es beim nächsten Playtest nachprüfst.

## 4. Automatische Tests

```bash
tools/regress.sh          # quick: jeder Commit, ~20 min
tools/regress.sh full     # vor einem Milestone/Release, ~2 h
tools/regress.sh play-t3  # einzelne Fälle
tools/regress.sh --emu    # zusätzlich ein QEMU-Smoke-Test des Mac-Builds
```

Die Fälle stehen in `tests/regress.txt`: ein Autotest-Skript plus eine Prüfung.

- **Bis zum Ende spielen** (`log TUT_END`): T1–T4 werden durchgespielt, bis der Text
  „Beenden!“ kommt. Fängt Hänger, Abstürze und Skripte, die nicht weitergehen.
- **Logik gleich dem Original** (`ticks`/`trace`): das Spiel ist eine Lockstep-Simulation.
  Jeder Tick (Seed, Zähler, Logikzeilen) wird mit einer Aufnahme des Originals unter
  Proton verglichen (T1 967 Ticks, T5 bis zu 30 400 Ticks). Der stärkste Test, den es
  gibt: schon eine einzige Zufallszahl zu viel fällt auf.
- **Bilder** (`compare_screens.py` gegen s4ref-Screenshots): für Menüs und GUI, bei
  Milestones.
- **PowerBook** (`python3 tools/machw.py autotest …`): dieselben Skripte auf der echten
  Hardware, vor jedem Milestone. Dazu die Performance (`s4-profile`).
- **Bug-Tests** (`tests/autotest/bugs/`): aus Playtest-Issues, siehe oben.

Ergebnis pro Fall in `.regress/<name>/`, Zusammenfassung `.regress/summary.txt`.
Exit-Code 0 nur, wenn nichts fehlschlägt. Fehlt eine Referenz (`.s4ref-out/` liegt nur
auf diesem Rechner), steht der Fall auf „skip“.

Regeln: `quick` läuft vor jedem Commit, der Spiellogik ändert. `full` und das PowerBook
laufen vor jedem Milestone-Release. Neue Features bringen ihr Autotest-Skript und ihren
Fall in `regress.txt` mit.

## 5. Bekannt, nicht melden

Stand 2026-11-27, Details in `docs/todo.md` (Block „Tutorial play-through“):

- Nur Einzelspieler. Die Tutorials 1–5 sind spielbar, T6–T12, Kampagnen und freie Spiele
  sind unvollständig (fehlende Lua-Funktionen, KI-Gegner fehlen, Kampf nur teilweise).
- Der Zoom fehlt (Tutorial 3 zoomt leicht heraus, die Siegszene von Tutorial 5 heran);
  kommt in der Polish-Phase.
- Bei einigen Tutorial-Markierungen lehnt der Port den Bauplatz ab (T1 Steinmetz, T3
  Bäckerei, T4 Gold-/Steinmine und Eisenschmelze): ein Feld daneben bauen.
- Esc im Spiel fragt nicht nach, sondern geht gleich ins Hauptmenü.
- Die „Geschenk der Götter“-Funkeleffekte fehlen, ebenso der Pfeil des Jägers.
- Die Zähler auf der Bauseite bleiben 0. Viele Tooltips und Gebäudefenster ziviler
  Gebäude fehlen.
- Priester: laufen ja, zaubern nein. Schiffe fehlen.
- Nach „Beenden!“ kommt die Tutorial-Liste, nicht der Abschlussdialog.

## 6. Playtest-Prüfliste

Was beim nächsten Anspielen geprüft werden soll. Pro Änderung ein Punkt (prüfbar, mit
Commit). Abhaken, wenn es in der VM (oder auf dem PowerBook) wie erwartet war. Wenn
nicht: Issue. Rückwirkend aus Git-Verlauf und Milestones angelegt am 2026-11-27.

### Start und Menüs

- [ ] Start: Logo/Intro-Videos, dann das deutsche Hauptmenü mit Musik (m1.2, m2.2)
- [ ] Mauszeiger: der Siedler-Zeiger, Hover auf Buttons, Klicks (m3.2)
- [ ] Einzelspieler-Menü, Kampagnenauswahl (drei Völker, Dunkles Volk; Missionen gesperrt) (m3.1, m3.3)
- [ ] Freies Spiel: Kartenliste, Sortierung, Vorschau mit Startpositionen (m3.4)
- [ ] Spieleinstellungen, Start, Briefing, Spiel (m3.5, m3.6)
- [ ] Zufallskarte: Code eingeben, Vorschau, Spiel startet (m4.4)
- [ ] Credits, Handbuch/Tipps, Laden-Menü öffnen sich (m3.6)

### Im Spiel allgemein

- [ ] Landschaft scrollen (Maus am Rand / Pfeiltasten), Musik des Volkes (m4.1, m4.3)
- [ ] Nebel des Krieges, Gebiete/Grenzen (m4.3, m4.4)
- [ ] F12 überspringt eine Minute, Numpad 1–6 ändern das Tempo (`e13c3dd`)
- [ ] Minimap: Linksklick setzt die Kamera dorthin, Rechtsklick schickt die ausgewählten Siedler/Soldaten dorthin (`7d2a7c4`; PowerBook: Linksklick und Grenzsteine geprüft 2026-11-27)
- [ ] Grenzsteine in Spielerfarbe an der Gebietsgrenze, wandern mit, wenn ein Turm Land einnimmt (`7d2a7c4`; PowerBook: Linksklick und Grenzsteine geprüft 2026-11-27)
- [ ] Baumenü: Seiten, Gebäude wählen, Bauplatzmarkierungen, Platzieren, Rechtsklick bricht ab (`691af60`, `6b2bc7a`)
- [ ] Baustelle: Planierer, Träger bringen Bretter/Steine, Bauarbeiter bauen (m5.12 `5055555`)
- [ ] Gebäudefenster eines Turms, Abriss mit Bombe und Rückfrage (`db44e5f`)
- [ ] Siedlermenü: Pioniere/Geologen bestellen, Gruppe aufziehen und schicken (`1446eeb`, `dc82020`)
- [ ] Produktionsfenster Werkzeug-/Waffenschmied: Aufträge per Pfeil (`dc82020`)

### Tutorials (bis „Beenden!“ spielen)

- [ ] Tutorial 1 (Grundlagen, Holz und Steine) bis zum Ende, danach wieder die Tutorial-Liste (`dc82020`)
- [ ] Tutorial 2 (Priester/Tempel) bis zum Ende (`dc82020`)
- [ ] Tutorial 3 (Nahrung: Jäger, Bauernhof, Mühle, Bäckerei, Schlachter, Wasser) bis zum Ende (`dc82020`)
- [ ] Tutorial 4 (Geologen, Minen, Schmelzen, Schmiede) bis zum Ende (`dc82020`)
- [ ] Tutorial 5 (Militär: Türme, Soldat zieht ein, Abriss, Pioniere, Aussichtsturm, Augenschmaus) bis zum Sieg (`36aff39`, `b5956a9`)
- [ ] Im Tutorial: der rote Pfeil wippt über dem Bauplatz, der gelbe Pfeil zeigt im Menü auf den nächsten Knopf und verschwindet nach dem Schritt (`04ca51c`)
- [ ] Tutorial 6: Lager bauen und auswählen, im Lagerfenster die Seitenleiste öffnen, „Kohle“ anklicken: Träger bringen Kohle ins Lager, der Text springt zu „Nun sollen Sie eine Kolonie gründen“ (a30f168; PowerBook geprüft 2026-11-27)
- [ ] Tutorial 6: Fahrzeugmanufaktur anklicken: Fenster mit Name, Bild, Brettern und Eisen; runder Knopf öffnet die Fahrzeugleiste (Katapult, Karren mit Zähler und Kosten); „+1“ beim Karren: der Wagenbauer baut einen Karren neben der Halle, der Zähler geht wieder auf 0; Karren anklicken: Fenster „Wagen“; Knopf unten links: Text springt zu „Schicken Sie den Karren zur markierten Stelle“ (dd7173d)
- [ ] Tutorial 6: nach dem Knopf unten links steigen 8 Pioniere und 2 Träger in den Karren, Träger bringen 4 Bretter, 8 Steine, 2 Hämmer (Fenster „Gründungskarren“ 4/4, 8/8, 2/2, 10/10); Karren anklicken, Rechtsklick auf die markierte Stelle im Norden: er fährt hin und dreht sich dabei; das Fähnchen unten im Fenster: Grenzsteine um die Stelle, Pioniere steigen aus und erschließen Land, Waren liegen als Stapel, der Karren wird zu 5 Brettern; Text „Machen Sie Ihre Pioniere zu Trägern!“ (707e2b6; PowerBook geprüft 2026-11-27)
- [ ] Tutorial 6: alle Pioniere auswählen und in die Mitte des neuen Landes schicken, im Siedlermenü bei den Pionieren zweimal den Doppelpfeil nach unten: alle 8 werden Träger, ihre Schaufeln liegen auf Stapeln; Text „Rekrutieren Sie je zwei Planierer und Bauarbeiter!“; im Trägermenü (Figurenleiste) Planierer zweimal „+1“, Bauarbeiter anklicken, zweimal „+1“: Text „Bauen Sie einen Marktplatz auf die markierte Stelle!“ (e39a429; PowerBook geprüft 2026-11-28)
- [ ] Im Tutorial: Tiere laufen, fliehen vor Soldaten; Holzfäller fällt, Förster pflanzt, Bauern säen/ernten (m5.3, m5.10)

- [ ] Farbmodus-Warnung beim Start (1c0f072): Bildschirm im Kontrollfeld Monitore auf „Millionen“, `display_mode=native` in options.cfg, S4 starten → Hinweis „Der Bildschirm steht auf Millionen Farben“ mit „Umschalten“ (Spiel in Tausenden, danach wieder Millionen), „Weiter“ (ohne Umschalten) und „Beenden“ (Programm endet); mit `display_mode=switch` (Standard) und einem Treiber mit Tausenden keine Frage; `color_check=no_thousands` zeigt die Frage für Treiber ohne Tausende („Weiter“/„Beenden“), `color_check=0` schaltet ab (G4: Beenden geprüft)
- [ ] Programmsymbol (e5be77f; PowerBook geprüft 2026-12-08: großes Symbol im Finder): S4PPC.bin frisch auf den Mac kopieren, im Finder zeigt das Programm das Windows-Desktopsymbol (Siedler mit Helm und Schild auf blauem Grund) statt des Standardsymbols, in Groß- und Kleinsymbolansicht und im Programm-Menü oben rechts; bei altem Standardsymbol Schreibtisch neu anlegen (Befehl+Wahl beim Start)

### Playtest-Werkzeuge

- [ ] `tools/playtest.sh` baut, bootet die VM, das Spiel startet von selbst; nach „Ausschalten“ liegt die Session mit Log, `S4INPUT.txt` und Saves in `.playtest/` (`48a21ce`)
- [ ] `tools/playtest.sh shot <name>` während des Spiels legt ein PNG in `shots/` (`48a21ce`)
- [ ] `tools/playtest.sh report --dry-run` zeigt die ausgefüllte Vorlage (`48a21ce`)
- [ ] Ein Spielstand aus einem Playtest ist beim nächsten Playtest noch da (`48a21ce`)
- [ ] Hardware-Tests über macdbg (machw.py autotest auf MacDbgAgent): ein Smoke-Skript (z. B. `tests/autotest/m2-main-menu.txt`) auf dem PowerBook laufen lassen, Ergebnis `result=pass` und PNGs in `.hw-out/` — be7ee5c
