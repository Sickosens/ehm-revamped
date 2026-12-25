EHM REVAMPED 1.99 - SOURCE CODE FOR REVIEW

Unofficial, free fan mod for Eastside Hockey Manager 1.5.0 (Steam). Not released yet.
This copy is for review. Please don't pass it on or publish it. Questions: Celtic, EHM community Discord.


WHAT IS HERE
  src/            the mod itself (ehm_modern.dll). ehm_modern.c is the main file and includes the .inc modules
  src/genuine.h   the check that the game is the original Steam file, started by Steam
  loader/         d3d9.dll, the small file that loads the mod
  installer/      the installer and uninstaller, plain text (PowerShell)
  ehm_modern.ini  every setting
  build.sh        builds both DLLs

It is the code of the public version. Parts that only exist in the private test version are taken out:
a link for the outside editor and a research data file. Not included: the data files (.csv), the skin
and any DLL. Comments name notes (out/..., bench/...) that are not included either. The code is still
being changed, so a released DLL will not match this copy exactly.


WHERE TO START
  1. loader/d3d9.c              how the mod gets into the game
  2. src/genuine.h              when it refuses to run
  3. src/ehm_modern.c           DllMain, patch_call, patch_imm8, patch_imm32: how game code is changed in memory
  4. src/savefile.inc           what is written next to a career
  5. installer/Installer.ps1    what is copied and removed


HOW IT LOADS
  Steam starts the player's own ehm.exe. When the game asks Windows for d3d9.dll, it gets the loader, which
  passes every graphics call on to the real Windows file. At that moment the loader checks ehm.exe (size,
  SHA-256, Steam folder, Steam app number). If all fits, it loads ehm_modern.dll. ehm.exe on the disk is
  never changed. Code is only changed in memory, and most places compare the old bytes first.


WHAT IT CAN AND CAN'T DO ON A PC
  Both DLLs import only KERNEL32, USER32 and the C runtime. No network library, no registry functions, and no
  function that starts a program. You can check this in the built files with any import viewer.

  Calls a reviewer or an antivirus may ask about:
  VirtualProtect            makes game code writable to change it. This is how the mod works. In nearly every module
  GetProcAddress/LoadLibrary  loader: the real d3d9.dll and ehm_modern.dll. speed_wait.inc: one kernel32 function
  AddVectoredExceptionHandler  crashlog.inc: writes a crash report to a text file on this PC
  GetAsyncKeyState          benchcalls_ui.inc (Ctrl + number), livegame.inc (F11), view2d_draw.inc (space bar).
                            Asked only while the game window is in front. Nothing is stored
  CreateThread, SuspendThread, ReadProcessMemory
                            profile.inc: a speed measuring tool. Off unless [research] profile=1 is set.
                            It only looks at the game's own process
  DeleteFile, remove        live_edit.inc, advstats.inc: the mod's own files
  SetFileAttributes         savefile.inc: takes read-only off the mod's own file before replacing it

  It writes its settings, log and crash report, its skin files, and ehm_modern_..._<career>.dat files.


BUILD
  Needs Python 3 and:  pip install ziglang
  Then:                sh build.sh      (the two DLLs land in out/)


DATA AND FONT
  See THIRD_PARTY.txt.
