# Check it yourself
Nobody can prove that a program is safe. These steps let you check it without trusting the author.

There are two ways to see that the download was made from this source. The first one is the stronger one, because the author has no part in it.
- **Build it on your own computer**: step 1 below.
- **Look at GitHub's build**: under [Actions, "Build check"](../../../actions), GitHub's own computers build the two DLLs and the setup app after every change to the code and compare them with the zip in `download/`. The log shows every line. The recipe is `.github/workflows/build-check.yml`.

## 1. Build it and compare
    pip install ziglang==0.17.1
    sh build.sh
    sha256sum out/ehm_modern.dll out/d3d9.dll

Expected for 2.76 (also in SHA256SUMS.txt):

| File | SHA-256 |
|---|---|
| `ehm_modern.dll` | `818acfe13f083dc98e95c852e183ab678956a5d424e51e1d4a51d94f14fdb2ed` |
| `d3d9.dll` | `47a35c7e5de1e28719c20e08d2ac81777ac28850878496b1efc85c17fbea9d3e` |

Two builds in two different folders with separate compiler caches gave exactly these files. GitHub's own computers get the same files too (Actions, "Build check"). A build on Windows or with another compiler version has not been compared yet. **If yours differs, please say so and name your system and `python3 -m ziglang version`.**

The version checked here is 2.76. For the release we ask somebody outside the project to do the same with the released version.

## 2. Compare a download
`SHA256SUMS.txt` lists every file of the 2.76 package. Windows: `certutil -hashfile FILE SHA256`.

## 3. Look at the rest
- installer: `installer/Installer.ps1` is plain text. `Installer.ps1 -CheckOnly` only shows what it would do; to see whether Windows allows writing there it makes and deletes one empty file in the game folder.
- skin: `python3 tools/unpack_skin.py mod-files/ehm_modern_skin.pak skin_out` writes out its 862 files: 858 pictures, one font with its licence, a colour file and a skin description.
- trophy photos: `python3 tools/unpack_skin.py mod-files/ehm_modern_trophies.pak trophies_out` writes out 57 pictures and CREDITS.txt.
- lists: `mod-files/*.csv` open in any text editor.

## 4. Check the game afterwards
Steam: Properties, Installed Files, Verify integrity of game files. `ehm.exe` should be found unchanged.
