# Configuration files (.cfg)

Status 2026-10-31: read by the port's CConfigManager (S4_Main 0x005966F0,
ConfigFile.cpp 0x005A2D50/0x00596A70/0x005970A0) for the files the game
loads at start (LoadConfigs 0x004EBF70): game.lib `Config\AINames, Animals,
Balancing, Magic, MainConfig, Network, SoundFX, Soundtracks, Transport,
WarningTypes, Web`, the game's own `Config\GameSettings.cfg` (section
GAMESETTINGS), `MiscData2.cfg` (MISCDATA2), `Video.cfg` (ADVGAMESETTINGS)
and the installer's read-only `Config\MiscData1.cfg` (MISCDATA1:
`Language`, `ManualURL`, `TipsURL`).

Text, line based (the files' own header comments describe it):

```
; comment   // comment
[SECTION]
{
    Name = 12            ; int
    Name = 1.5           ; float
    Name = "text"        ; string
    Name = <SYMBOL>      ; symbolic int (open: the symbol table 0x00597DC0)
    Name = 3             ; array: the count, then the values over the
    1, 2, 3,             ; next lines, separated by ","
}
```

Names are case-insensitive. Reading a missing int creates it with the
default (0x00598270). Language index: 0 English, 1 German (see
`re/formats/texts.md`).
