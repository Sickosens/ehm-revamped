# How the mod gets into the game
The method is a proxy DLL, a form of DLL injection.

1. Steam starts the player's own `ehm.exe`. Steam's start code does its work first. The mod does not touch it.
2. The game asks Windows for `d3d9.dll`. Windows looks in the game's folder first and finds the loader. The game folder has no file of this name of its own, so nothing is overwritten; if another tool has put one there, the installer stops.
3. When the game asks for its picture (`Direct3DCreate9`), the loader looks whether this call really comes from the game (it reads its own thread's stack, because Steam's overlay may stand between the two). Then it opens the real `d3d9.dll` of Windows and passes every graphics call on to it.
4. The loader checks `ehm.exe`: size, SHA-256, a folder inside `steamapps\common`, and the app number that Steam gave it (301120). If something does not fit, a message appears and the mod stays off. No setting skips this.
5. It loads `ehm_modern.dll`, which makes the same check again and then changes the game's code **in memory**. Most places compare the old bytes first.

Never changed on disk: `ehm.exe`, Steam's files, `steam_api.dll`, Windows' own `d3d9.dll`.

## What it writes
- in the game folder: its settings, its lists, a log, a crash report, its skin (`data\skins\rinkside`), its font, trophy photos (`modern_trophies`), a commentary file of its own, and files `ehm_..._<career>.dat`
- the career file itself is written by the game

## Calls a reviewer or an antivirus may ask about
| Call | Where and why |
|---|---|
| `VirtualProtect` | makes game code writable to change it. This is how the mod works, nearly every module |
| `LoadLibrary`, `GetProcAddress` | loader: the real `d3d9.dll` and `ehm_modern.dll`. `speed_wait.inc`: one kernel32 function |
| `AddVectoredExceptionHandler` | `crashlog.inc`: writes a crash report to a text file on this PC |
| `GetAsyncKeyState` | `benchcalls_ui.inc` (Ctrl + number), `livegame.inc` (F11), `view2d_draw.inc` (space bar). Asked only while the game window is in front. Nothing is stored |
| `CreateThread`, `SuspendThread`, `ReadProcessMemory` | `profile.inc`: a speed measuring tool, off unless `[research] profile=1`. It looks only at the game's own process |
| `DeleteFile`, `remove` | `live_edit.inc`, `advstats.inc`: the mod's own files |
| `SetFileAttributes` | `savefile.inc`: takes read-only off the mod's own file before replacing it |

Both DLLs import only `KERNEL32`, `USER32` and the C runtime: no network library, no registry functions, no function that starts a program. The import list alone proves little, because a program can look functions up while it runs. The table shows where that is done.
