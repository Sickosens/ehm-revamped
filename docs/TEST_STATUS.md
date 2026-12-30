# Test status, December 28 2026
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

## New in 2.79
|---|---|
| A page of the mod (Milestones and others) no longer stays on the screen after it is closed | found in the real game from Steam on a laptop with 2.78 |
| Alt+Tab while a page of the mod is open: the page is there again when you come back | found in the real game with 2.78: the game's own page was drawn over it |
| A fight is over after about half a minute | found in the real game with 2.78, where one went on for nearly two minutes. Test program, two weeks simulated: 14 fights, the longest 32 seconds |

## New in 2.78
|---|---|
| Penalty kill places on the lines page: nobody stands in two units any more | test program, about 2,900 random moves: every man went where he was put, nobody twice |
| Fights, scrums and brawls in a highlight | the scene was missing when it happened while the game was "Simulating"; test program, whole NHL games: the clips have the scene now, with four times as many steps |
| Scrums: mostly everybody holds on to somebody, tougher men step in, small ones are short; also after goals, after the horn and after a shot into the empty net | test program, whole NHL games, pictures looked at |
| Coaches of other NHL clubs can be asked | test program: open or closed for 161 coaches as intended; a whole signing was **not** played through |
| Coaching Staff page (right click on a coach): positions and duties on one page, coaches of all leagues by job | test program: opened, positions changed, a man's profile opened from the list |
| A club in or near a playoff place seldom lets its coach go in the middle of a season | the rule read against one table; **not** shown over a season |
| How a man was hurt, by whom and when, on the card and the profile | test program, one week: practice and games come out; "by whom" was **not** seen on a page yet |
| Goals saved above expected and the other advanced numbers for the whole league in Player Stats | test program, one season |
| Trades by position need, no-move clauses, length of contracts for older free agents | test program, one season and one summer simulated and read |
| Finished games are watched again in the full screen view | test program |
| Minutes Target (right click on a player) | test program, whole NHL games: men set to 14 minutes had between 11:30 and 16:00 after 56 minutes. Penalties, injuries and special teams can keep a man from his number |
| Plan, Tone, Bench and Target when your head coach runs the bench: he acts on it from the next period on, never in the middle of one. He can say no | test program, NHL games: said at 6:00 of the first period, used from 0:00 of the second |
| In a clip a man who comes on or takes up another place skates there instead of jumping | test program, one whole NHL game before and after: jumps of more than nine feet in a fifth of a second went from 107 to 36 of about 160,000 steps |
| Send a Message (in the Tone list): your toughest man asks for a fight at a faceoff | test program, three NHL games: asked, once refused, fought in all three |
| A full staff of assistants: the offer page asks who makes room | test program: the page opened, the list looked at, the change of places tried directly in both ways (he signs, he does not); a whole signing over days was **not** played through |
| Coaches who drive a hard, structured team play the system "pressure" (Ottawa, Carolina); a good coach counts for more, more still when the men believe in him | test program: the numbers of all 32 clubs read; no full season of standings |
| A tough man is dressed when a rough game is coming | test program, two and a half months simulated |
| A man with a broken stick goes to the bench for a new one when the play allows it | test program, whole NHL games |

## New in 2.77
|---|---|
| The game view moves evenly | measured in the real game from Steam on a laptop, 1920 x 1080: pictures in which the men stood still during play went from 9.6% to 0.3%. Clips on Extended 0%, about 70 pictures a second. Key Only only in the test program |
| Draft preview, Watch the Pick | real game from Steam on a laptop: 59 and 62 pictures a second (they waited for the mouse before) |
| Draft clock when the draft is opened from the message | real game from Steam on a laptop: runs for every club, club after club picks by itself, "You are on the clock" at the manager's pick |
| Fights between goalies | test program: 1 in about 1,700 simulated games; never more than two in an NHL season |
| Trades between NHL clubs | the first months of a season simulated three times and every NHL trade read; the rule for a late pick in return for a regular who has to go came last |
| One press of the button is one click | test program: tabs and buttons held for up to a quarter of a second, always once |
| Staff Search crash | reported by a tester, **not** seen here; if it happens again we need ehm_modern_crash.txt |

## New in 2.76
|---|---|
| "Quit to Start Screen" on a game day, after Continue and before the game | crashed until December 27, fixed; tried by hand at two moments, the career loaded again afterwards |
| Highlights: the clips are recorded from the game itself, not looked up by a second run of it | test program, whole NHL games: Extended and Key Only show every goal and fight; None shows none. Changing Highlights during a clip keeps the goal. All Game not looked at for long, shoot-outs **not** tested |
| Commentary to read again, Watch Again, the time left of a power play, the lines that are on the ice | test program, whole games in full screen and in the normal view |
| Who takes a faceoff: the man chosen on Special Teams does | test program: right in about 95 of 100 draws, the rest is a man waved out of the circle |
| Lines page: moves on the power play and penalty kill units | test program, 3,000 random moves; only men who are not dressed are refused, with a message |
| Save / Load on the lines page | real game from Steam on a laptop: lines saved under a name, three places changed and a man swapped in, loaded: all back, the hurt man named; tactics saved and loaded |
| Classic and modern view | the same lines in both, looked at after changes and after a load. Tactics set in the classic view and for one line in the modern view: each line played exactly that in the next game |
| Tactics saved for all careers | saved, everything changed, loaded: the same; also loaded into another save with another club |
| All pages of the mod | test program: every tab opened and about 30,000 random clicks on 20 pages, no crash, every page closes with X, Done or Esc. "Odds" and the draft pages not in this run |
| Trades between NHL clubs: a regular never goes for next to nothing, a star in his best years costs a real package | the summers of 2026 and 2027 and one deadline simulated and read |
| Highlights: a clip plays until its play is over and both sides stand for the next faceoff, a "Simulating" screen in between, the last two minutes within two goals always | real game from Steam on a laptop, Extended, several NHL periods; test program, whole games |
| Highlights of a finished game again, from the results page and from the box score | real game from Steam on a laptop |
| Tactics of both teams, expected goals and the men's numbers of every line during a game | real game from Steam on a laptop |
| Notes for new players as cards, 25 of them clicked through on six pages | done by hand |
| Heights and weights of young players | 425 simulated days over two summers with an earlier form of the height rules, saved and loaded in between, no crash, nobody shrinks, grown men unchanged. The final rules (the height in the database is the height he ends with, under 18 never below 5 ft 5) were checked on all 49,863 listed men and in about two weeks of play; the size curve also asked for 15 years ahead. **Not** several full seasons in one go; the September letter about prospects who have grown was never seen |
| Junior clubs keep 3 overage players | two autumns simulated, 61 clubs: about 3.0 a club on average. In late September 1 club was still over the limit in each autumn; on October 10 none was (2 in an earlier run) |
| The staff of a manager's European club renews contracts in time | two summers simulated at one Swedish club, with jumps in the calendar: 7 of 10 and 9 of 16 men whose contracts ended stayed. One man was overpaid, and one good young player left without an offer. Other European leagues **not** tested |

## Everything else
|---|---|
| Private test version: Philadelphia 3 seasons, a Swedish club 2, Ottawa (OHL) 1 | done, partly on vacation |
| Build from this source in two different folders | see CHECK_IT_YOURSELF.md |
| Build by somebody outside the project, compared with the download | **not done** |
| VirusTotal, a link for each file | done for 2.76, all 32 files: 28 without a flag; the zip 1 of 65, the setup program 2 of 70 (one of them Microsoft), `ehm_modern.dll` 1 of 70, `d3d9.dll` 2 of 70, all links in [VIRUSTOTAL.md](VIRUSTOTAL.md) |
| Relaxed and Classic settings over a whole season | **not done** |
| More than 15 seasons in one career | **not done** |
| Network games | not tested; most pages of the mod are switched off there |
