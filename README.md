# EHM Revamped

Unofficial, free fan mod for **Eastside Hockey Manager 1.5.0** (Steam, beta branch "public-beta"). No ties to Sports Interactive, SEGA, the NHL or any league or club.

**State: 2.77, a beta for testers.** Expect bugs, some of them serious. Don't plan on a long save with this version.

**Download:** [download/EHM_Revamped_2.77.zip](download/EHM_Revamped_2.77.zip) (open the link, then the download button). Check sums: [SHA256SUMS.txt](SHA256SUMS.txt). Scan results: [docs/VIRUSTOTAL.md](docs/VIRUSTOTAL.md).

**Install:** Steam beta branch `public-beta` (version 1.5.0), extract the zip, close the game, open `EHM Revamped Setup.exe`, press Install. Then start the game in Steam.

> **Before you try it: back up your saves** (Documents\Sports Interactive\EHM\games) **and start a new career.** Older careers can be opened, but they are tested much less. It has not been tested what happens when a career played with the mod is continued without it.

## What you should know first
- **The code was written with AI** (Claude, by Anthropic), directed and play-tested by Celtic.
- **It was developed on an unpacked private copy of the game.** That copy is not here and is not given to anybody. The public build does not contain it, does not need it and refuses to run on it: it accepts only the original Steam `ehm.exe`, compared by size and SHA-256.
- **The mod is loaded by a DLL and changes the game's code in memory.** No file of the game is replaced. See [docs/HOW_IT_LOADS.md](docs/HOW_IT_LOADS.md).
- **The public build has been installed, updated, played, switched off and removed with the Steam game on two PCs.** What is done and what is open: [docs/TEST_STATUS.md](docs/TEST_STATUS.md).
- **No roster database is included**, and the installer copies none. The lists were made next to xECK29x's Premier Pivot Database (version 11.2). They use its id numbers to find people, `src/realform_list.inc` holds the ratings it expects to find there, and some club records in `mod-files/ehm_modern_clubrecords.csv` come from its data (source column `db` or `db_rows`).

## What is here
| Folder or file | What it is |
|---|---|
| `download/` | the package players get, ready to install |
| `src/` | the mod, `ehm_modern.dll`. `ehm_modern.c` is the main file and includes the `.inc` modules |
| `loader/` | `d3d9.dll`, the small file that loads the mod |
| `installer/` | installer, on/off switch and uninstaller, plain text (batch and PowerShell) |
| `mod-files/` | every other file a player gets: data lists (`.csv`), added commentary lines, settings, skin, trophy photos (`ehm_modern_trophies.pak`, Wikimedia Commons, credits inside and in the game folder) |
| `tools/unpack_skin.py` | takes the skin file or the trophy file apart into its pictures, to look at them |
| `ehm_modern.ini` | all settings, one line of explanation each |
| `build.sh` | builds both DLLs |
| `docs/` | how it loads, how to check it, test status |
| `PLAYER_README.txt` | the README players get |

## Logos and photos
- **Trophy photos: here and in the download.** 57 pictures, all from Wikimedia Commons, each photographer named with licence and link.
- **AI-made faces: not here. They will be put on the Steam Workshop.** They are for made-up players and staff, show nobody real, and were made with the open image model FLUX.2 klein 4B (Apache 2.0). The mod works without them.
- **Club and league logos: not here.** The mod shows the logo pack you have installed. Subscribe to [Logo Mega Pack - Premier Pivot Rosters](https://steamcommunity.com/sharedfiles/filedetails/?id=1720743334) by dani9 on the Steam Workshop.
- **Photos of real players: not here.** The mod shows the facepack you have installed.

## Credits
| Who | For what |
|---|---|
| Celtic | EHM Revamped: idea, direction, testing |
| Claude, by Anthropic | the code, written with AI |
| Risto "Riz" Remes and Sports Interactive | Eastside Hockey Manager itself |
| xECK29x | [Premier Pivot Database](https://steamcommunity.com/sharedfiles/filedetails/?id=1428241604), which the mod was made and tested with. Some club records come from it |
| dani9 | Logo Mega Pack on the Steam Workshop, the logos the mod was tested with |
| archibalduk | EHM Editor, EHM_DAL and the site [The Blue Line](https://www.ehmtheblueline.com) |
| garfild | [EHM Assistant](https://ehmtheblueline.com/assistant) |
| Photographers on Wikimedia Commons | trophy photos, all named in `modern_trophies\CREDITS.txt` of the game folder |
| The Saira Project Authors | the font Saira Condensed (SIL Open Font License) |
| The EHM community Discord | ideas and reports |

Being named here does not mean that someone has checked or approved this mod. Logos, names and trophies belong to their clubs, leagues and owners. All sources: [THIRD_PARTY.txt](THIRD_PARTY.txt).

## Is this everything?
Everything that goes into the public build is here. The private test version has two more parts, and they are not compiled into the public build: a link for a separate editor on the author's PC, and a research data file. They were cut out where the source says `#ifndef MOD_PUBLIC`. Some comments name notes and test folders (`out/...`, `bench/...`) that are not here.

## Build
Needs Python 3 and the Zig compiler as a Python package. Version used here: 0.17.1.

    pip install ziglang==0.17.1
    sh build.sh

Both DLLs land in `out/`. Compare them with [SHA256SUMS.txt](SHA256SUMS.txt); how and what to expect is in [docs/CHECK_IT_YOURSELF.md](docs/CHECK_IT_YOURSELF.md).

## Where to start reading
1. `loader/d3d9.c`: how the mod gets into the game
2. `src/genuine.h`: when it refuses to run
3. `src/ehm_modern.c`: `DllMain`, `patch_call`, `patch_imm8`, `patch_imm32`, how game code is changed in memory
4. `src/savefile.inc`: what is written next to a career
5. `installer/Installer.ps1`: what is copied and removed

Data sources and the font licence: [THIRD_PARTY.txt](THIRD_PARTY.txt). Questions and bugs: Celtic, EHM community Discord.
