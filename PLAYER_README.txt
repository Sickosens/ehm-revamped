EHM REVAMPED
An unofficial, free fan mod for Eastside Hockey Manager 1.5.0 (Steam, Windows).
Version 2.79.

NOTICE
EHM Revamped is an unofficial fan mod. It is free. It is not affiliated with or
endorsed by Sports Interactive, SEGA, the original creator of the game, the NHL, or
any other league or club. All names and marks belong to their owners. No club logos,
player photos or files of the game are in this download. You must own Eastside Hockey Manager on
Steam.

WHAT IT IS
The mod keeps the game and its engine and adds to it: contracts, trades and the salary
cap closer to today's NHL, managers, coaches and players who think for themselves,
more to see during games, new pages for lines, tactics, history, media and national
teams, and a new look. It works for all leagues that you run in full detail. Nothing is
scripted: what happens comes from your own league. Nearly every part has a switch.

FIRST: BACK UP YOUR SAVES, AND START A NEW CAREER
Copy the folder Documents\Sports Interactive\EHM\games to a safe place before you
install the mod. Then start a new career with it. Older careers can be opened, but they
are tested much less, and going on without the mod with a career that was played with it
has not been tested.

WHAT YOU NEED
- Eastside Hockey Manager in your own Steam library, version 1.5.0. Steam gives this
  version only as a public beta: right click on the game, Properties, Game Versions & Betas,
  choose "public-beta", and wait for the download
- Windows 10 or 11
- a screen of 1280 x 768 or more
- a roster database with the 2026-27 season gives the most, because the lists of real
  captains, contracts, records and coaches fit that season (see DATABASE). Other
  databases work too

INSTALL
1. Right click on the zip, Extract All.
2. Double-click "EHM Revamped Setup.exe". A window opens. It finds the game in your Steam
   libraries and says what it is going to do. Press Install.
3. Start Eastside Hockey Manager in Steam, as always.
4. The new look comes on by itself at the first start. To change it: Preferences, Display, Skins.
Files are only added to the folder of the game. No file of the game is changed or
replaced, and your saves and databases are not touched. The one preference the mod
changes is the skin, once, at the first start. "Details" in the
window shows every step.
Windows may say that the publisher is not known (SmartScreen), because the files are not
signed. An antivirus program can warn about the small file d3d9.dll or about the setup
program, because mods work in a similar way to things it watches for. Leave your antivirus
on. If it stops a file, tell Celtic (see below) what it says.
You do not want to start the setup program? The folder "without the app" has Install.bat,
Uninstall.bat and "Mod on or off.bat". They do the same in a text window. What they do can
be read with Notepad in files\Installer.ps1.

NEW 2.79, OFF, REMOVE
- A newer version: extract it, start its setup program and press Update. The settings you
  have changed stay, and so do your careers. Lists you have edited (the ehm_modern_*.csv files) stay
  too; a newer one is put beside yours with .new at the end of its name.
- Turn off, in the setup program: the game starts as it came from Steam.
- Uninstall, in the setup program, takes everything out again. First choose the skin
  "Traditional" in Preferences. What the mod remembers of your careers is moved to the folder
  "EHM Revamped career files" in Documents.

BY HAND
Copy everything from files\mod except commentary_lines.txt into the folder of the game
(in Steam: right click on the game, Manage, Browse local files). If there is a d3d9.dll
already, stop: another tool uses this name. By hand the extra commentary is missing. To
remove: delete the same files.

DATABASE
The mod brings no roster database and copies none. It works with the one you use. The
lists of real captains, contracts, records and coaches are for the 2026-27 season, so a
database of that season gives the most. People who are not in your database are skipped.
To use a database, put its folder into data\database in the folder of the game and choose
it when you start a new career. The installer only tells you which ones it has found.

Player ratings: when you start a career in 2026, the mod changes the rating of about 300
players a little, so that they are nearer to how they play in 2026-27. Your database file
is not changed. A player whose rating in your database is not the one the list was made
for is left alone, and so are careers that begin in another year. If you want the ratings
of your database exactly as they are, switch off "Players in the form of 2026-27" in
GM Options, League (or set real_form=0 in ehm_modern.ini) before you start the career.
Careers that have begun do not change.

YOUR OWN CHANGES
A second, separate download, the EHM Revamped Editor, changes players, contracts,
clauses, captains, families, rivalries and the other lists of the mod.

LOGOS AND PHOTOS
The mod shows the club logos and player photos that you have installed yourself. The
installer tells you what it has found. Have none? Open the Steam Workshop of Eastside
Hockey Manager and subscribe to a logo pack, for example "Logo Mega Pack - Premier
Pivot Rosters" by dani9, and to a player photo pack (facepack). Steam puts them in the right
place, and the game and the mod use them by themselves. Without packs clubs have their
letters on their colours instead.
Trophies: photos from Wikimedia Commons where there is a free one, drawings of our own for
the others. The names of the photographers are in modern_trophies\CREDITS.txt. Your own
pictures: put them as .png files with the name of the trophy into the same folder.
AI-made faces for made-up players and staff are not in this download. They will be put on
the Steam Workshop. They are computer-made people. A real person never gets one unless you switch that on.

WHERE TO FIND WHAT
Start screen     EHM Revamped Options
Gear menu        EHM Revamped Options, Tactics, Special Teams
World menu       Media, National Teams, Rivalries, Season in Review, All-Star
                 Weekend, Outdoor and Overseas Games, Odds (only when switched on)
League button    To-Do List, Media, Rivalries, Season in Review, the shows
League page      Information, View: Season Recap, Awards Voting, Three Stars
                 History: Seasons, Records
                 Player Stats, Filter: Advanced, Per 60 Minutes
Team page        Actions or right click: Power Rankings, Rivalries, Trade Trees,
                 Trophies, Banners
Player           right click on the name: Player Card, contract, Compare Players,
                 Talk to Him, Talk to His Agent, Trade Tree, Trophies, Milestones,
                 Minutes Target (your own players)
Coach            Actions: Position And Duties, Find a Coach
Your team        Manager menu, Board Confidence: set the team status (Contend, Playoffs,
                 Retool, Rebuild) and see what the owner thinks of it
Lines            the page Set Lines is new; the old one is in More Actions
                 Save / Load: keep lines and tactics under a name of your own and
                 load them in another season or another career
Tactics          button menu of the tactics page: Tactics, Special Teams
A game you watch F11 or Full Screen, Large Rink, Choose Stats; Plan, Tone, Bench and
                 Target. If your head coach runs the bench he hears it between the
                 periods. Tone has Send a Message: somebody drops the gloves
Draft            All Staff, the clock, Watch the Pick
New career       Add General Manager: Create a GM, Existing GM
Gold button      in the menu bar when something can be watched: draft lottery, draft
                 preview, awards show. Nothing starts by itself.

OPTIONS
Gear menu, "EHM Revamped Options": about 130 settings on seven pages and three ready-made
sets, Realistic (as delivered), Relaxed and Classic EHM. Gold text means that a change
counts after a restart. The file ehm_modern.ini in the folder of the game has all
settings with one line of explanation each. Do not delete it: the numbers that keep
scoring right are in it. Two parts are off until you want them: the odds page (League
and Display) and children of players (Realism, "Players become fathers").

OLD CAREERS
- Careers from before the mod can be opened. Copy the .sav file first.
- Seasons, trades and statistics from before are shown as far as the game has kept
  them. Playoff brackets, grades of old trades and advanced stats begin with the mod.
- Real captains are set only on the first day of a new career.
- What the mod remembers of a career is in files ehm_modern_..._<save>.dat in the folder
  of the game. Without them the career still opens, but the mod starts from nothing.
- Going on without the mod with a career that was played with it has not been tested.

KNOWN LIMITS
- The newest pages have had little time in real careers. If one looks wrong or a button
  does nothing, please report it.
- Tested in NHL and Swedish careers over several seasons, not with every database,
  language or screen size. The texts of the mod are in English.
- Network games: most pages of the mod are switched off there, and they are untested.
- Some trades between other clubs are still uneven.
- Relaxed and Classic have been checked setting by setting, not over a whole season.
- Choose the growth of the salary cap before 2030.

BUG REPORTS
Send a direct message to Celtic on the EHM community Discord. Please say:
  - the version of the mod (start screen, at the bottom)
  - what you were doing
  - the date in the game
and add these two files from the folder of the game:
  ehm_modern.log          the last session (after a new start: ehm_modern_prev.log)
  ehm_modern_crash.txt    if the game closed by itself
The log holds folder paths, and these can contain your Windows user name. It also holds
the names of your saves and of people in the game. Have a look and change what you do
not want to send. If the mod did not start at all, send ehm_modern_loader.txt too.
