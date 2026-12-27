# Check it yourself
Nobody can prove that a program is safe. These steps let you check it without trusting the author.

## 1. Build it and compare
    pip install ziglang==0.17.1
    sh build.sh
    sha256sum out/ehm_modern.dll out/d3d9.dll

Expected for 2.63 (also in SHA256SUMS.txt):

| File | SHA-256 |
|---|---|
| `ehm_modern.dll` | `c02d5a0d45d4b9b7063fcef71e2c81c0df92831b3f8c9a87d3723e8bf328f969` |
| `d3d9.dll` | `eb9a72e5e27286d22c4629985cc01b4c53dd1b5d4e0e1b44c3a9c12eea218c47` |

Two builds in two different folders with separate compiler caches gave exactly these files. Both were made on the same Linux machine. A build on Windows, on another computer or with another compiler version has not been compared yet. **If yours differs, please say so and name your system and `python3 -m ziglang version`.**

The version checked here is 2.63. For the release the same is done again with the released version, by somebody outside the project.

## 2. Compare a download
`SHA256SUMS.txt` lists every file of the 2.63 package. Windows: `certutil -hashfile FILE SHA256`.

## 3. Look at the rest
- installer: `installer/Installer.ps1` is plain text. `Installer.ps1 -CheckOnly` only shows what it would do; to see whether Windows allows writing there it makes and deletes one empty file in the game folder.
- skin: `python3 tools/unpack_skin.py mod-files/ehm_modern_skin.pak skin_out` writes out its 862 files: 858 pictures, one font with its licence, a colour file and a skin description.
- trophy photos: `python3 tools/unpack_skin.py mod-files/ehm_modern_trophies.pak trophies_out` writes out 57 pictures and CREDITS.txt.
- lists: `mod-files/*.csv` open in any text editor.

## 4. Check the game afterwards
Steam: Properties, Installed Files, Verify integrity of game files. `ehm.exe` should be found unchanged.
