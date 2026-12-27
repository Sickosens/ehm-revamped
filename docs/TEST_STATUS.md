# Test status, December 27 2026
"Done" means done on the author's PC (Windows 10, 1920 x 1080) unless a line says otherwise.

## Public build with the Steam game
| Test | State |
|---|---|
| Installer: look only, install, update over an older version | done |
| Start from Steam with the Steam overlay on | done, after a fix: in 2.50 the overlay kept the mod from loading |
| New look, options page, new career from xECK29x's Workshop database (11.2) | done |
| Play a game, save, quit, load; a career saved with the version before | done |
| Mod off (the plain game starts), mod on again | done |
| Uninstall: game folder and `data\skins` as before, career files moved to Documents, saves untouched | done |
| Install again: career files put back, new look there at the first start | done |
| Seasons on the Steam version, played by hand and on vacation | OHL (Ottawa) from August 2026 to the playoffs of 2028, 6 games by hand; SHL (Frölunda) one whole season and the summer after it, August 2026 to September 2027, 3 games by hand; NHL (Ottawa) to December 2026. **Not** several full seasons with every game played |
| Crashes seen there on December 27 | one, in a development version between 2.63 and 2.72 (a speed-up that read past the end of a staff record). It was never in a version published here and is fixed |
| Memory test: guard pages around the memory blocks of the game, random clicks, days of November and February | done in a test program; it found one real fault (a click on a name on the history, previous drafts and recap pages), fixed and tried by hand |
| Match page outside the full screen (2.74): the large rink fills the page, benches and boxes included, menus lie over it, the ring marks the man at the puck | done, one game by hand |
| Real first years of the captains in a new career (2.73) | done, read on the pages |
| League rules: 3 overage players and 25 men in the OHL, also after a vacation | done |
| Captains: years with the C count for loyalty and influence | read and tested for some days only. **Not** shown over several seasons |
| Steam's "Verify integrity" with the mod in the folder | **not done** |
| A second PC that never had the mod (Windows 11 laptop) | installer done: refuses the older game version with an explanation, installs on 1.5.0, installs again. It found that the extra commentary was left out on an untouched game; fixed in 2.75. Playing, switching off and uninstalling there: **not done yet** |

## Everything else
| Test | State |
|---|---|
| Private test version: Philadelphia 3 seasons, a Swedish club 2, Ottawa (OHL) 1 | done, partly on vacation |
| Build from this source in two different folders | see CHECK_IT_YOURSELF.md |
| Build by somebody outside the project, compared with the download | **not done** |
| VirusTotal | the 2.74 zip was flagged by 9 of 67 scanners on December 27 (seven of them with the same BitDefender name "Gen:Variant.Babar"), its small loader d3d9.dll too. We take it for a false alarm, that is not confirmed by the makers yet. Links for each file of the current version: **not done** |
| Relaxed and Classic settings over a whole season | **not done** |
| More than 15 seasons in one career | **not done** |
| Network games | not tested; most pages of the mod are switched off there |
