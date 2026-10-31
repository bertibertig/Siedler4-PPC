# Text databases (game.lib `Txt\S4_Texts.datN`)

Status 2026-10-31: verified (CStringEngineEx, S4_Main 0x004F5090; the
main menu texts match the original). N is the language index of
`Config/MiscData1.cfg` (`Language`): 0 English, 1 German, ...

Little-endian: u32 version (0x15), then for each of the 3836 (0xEFC) texts
a u32 length and that many bytes (Latin-1 or the language's code page, no
terminator). The text id is the position. "???" marks unused ids.

Loading (0x004F4ED0): German is read alone; any other language is read
first in fill mode (empty texts left out), then English and German fill
what it lacks. A missing id returns "".
