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
| Steam's "Verify integrity" with the mod in the folder (2.76, laptop) | done: all 2390 files of the game valid, and none of the mod's files changed by it |
| A second PC that never had the mod (Windows 11 laptop, 2.76) | done by hand: setup app refuses the older game version with an explanation; update from 2.75; remove (the folder is as Steam made it); fresh install; two starts; new career with NHL and OHL, August to October 2026; one NHL game; save, quit, load; a career started on 2.75 loaded. It found that the notes for new players ("Tutorial Screens", on in a fresh install) hid the page and could block the lines page, and that the new look had to be chosen by hand; both fixed in 2.76 |

## New in 2.76
| Test | State |
|---|---|
| "Quit to Start Screen" on a game day, after Continue and before the game | crashed until December 27, fixed; tried by hand at two moments, the career loaded again afterwards |
| Notes for new players as cards, 25 of them clicked through on six pages | done by hand |
| Heights and weights of young players | 425 simulated days over two summers with an earlier form of the height rules, saved and loaded in between, no crash, nobody shrinks, grown men unchanged. The final rules (the height in the database is the height he ends with, under 18 never below 5 ft 5) were checked on all 49,863 listed men and in about two weeks of play; the size curve also asked for 15 years ahead. **Not** several full seasons in one go; the September letter about prospects who have grown was never seen |
| Junior clubs keep 3 overage players | two autumns simulated, 61 clubs: about 3.0 a club on average. In late September 1 club was still over the limit in each autumn; on October 10 none was (2 in an earlier run) |
| The staff of a manager's European club renews contracts in time | two summers simulated at one Swedish club, with jumps in the calendar: 7 of 10 and 9 of 16 men whose contracts ended stayed. One man was overpaid, and one good young player left without an offer. Other European leagues **not** tested |

## Everything else
| Test | State |
|---|---|
| Private test version: Philadelphia 3 seasons, a Swedish club 2, Ottawa (OHL) 1 | done, partly on vacation |
| Build from this source in two different folders | see CHECK_IT_YOURSELF.md |
| Build by somebody outside the project, compared with the download | **not done** |
| VirusTotal, a link for each file | done for 2.76, all 32 files: 28 without a flag; the zip 1 of 65, the setup program 2 of 70 (one of them Microsoft), `ehm_modern.dll` 1 of 70, `d3d9.dll` 2 of 70, all links in [VIRUSTOTAL.md](VIRUSTOTAL.md) |
| Relaxed and Classic settings over a whole season | **not done** |
| More than 15 seasons in one career | **not done** |
| Network games | not tested; most pages of the mod are switched off there |
