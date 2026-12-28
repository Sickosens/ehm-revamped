# EHM Revamped - installer. Unofficial, free fan mod for Eastside Hockey Manager 1.5.0. Not affiliated with or endorsed by Sports Interactive, SEGA,
# the original creator, the NHL or any league or club. Names and marks belong to their owners. You must own the game on Steam.
#
# What this script does, in this order:
#   1. checks that this download is complete (list and check sums in files.txt)
#   2. looks for Eastside Hockey Manager in all your Steam libraries and checks that it is the original program 1.5.0
#   3. looks for logo packs, photo packs and roster databases that you have already (it only reads them)
#   4. tells you what it is going to do and asks
#   5. adds the files of the mod to the folder of the game. No file of the game is changed, replaced, copied or removed
#   6. only after a separate yes: copies a roster database into a new folder of data\database
# It needs no administrator rights, downloads nothing, changes no registry entry and no Windows setting. Your saves, databases and preferences are not touched.
#
# -Uninstall takes the files of the mod out again. -Switch turns the mod off or on without removing it.
# Help and bug reports: direct message to Celtic on the EHM community Discord.
[CmdletBinding()]
param(
    [string]$GameFolder = "",      # the folder with ehm.exe, only if it is not found
    [switch]$Uninstall,
    [switch]$Switch,
    [switch]$CheckOnly,            # points 1 to 4, then stop
    [switch]$Quiet                 # asks nothing and takes the answer in brackets
)
Set-StrictMode -Version 2
$ErrorActionPreference = "Stop"

$AppId   = "301120"
$ExeSize = 12959048
$ExeSha  = "D62935F241959BBF6417D1A4A07C6748343138BD6B87793ECBFEC4298656509B"     # ehm.exe 1.5.0 as Steam delivers it
$DbSha   = "9FA6FC853E1F233DB06B8FDDFB206DFDA4908D1A7F76E09DFC68F6CC6D1CC2C9"     # to say which found database is the version the lists of the mod fit exactly
$DbVer   = "11.2"
$DbMark  = "ehm_revamped_database.txt"                                            # list of the database files this script has copied, with check sums
$Marker  = "ehm_revamped_files.txt"                                               # list of what this script has added, with check sums
$Package = Split-Path -Parent $PSScriptRoot
$Mod     = Join-Path $PSScriptRoot "mod"
$Sep     = [System.IO.Path]::DirectorySeparatorChar
$SkinOwn = @("data${Sep}skins${Sep}rinkside.skn", "data${Sep}skins${Sep}rinkside.col", "data${Sep}fonts${Sep}SairaCondensed-Bold.otf", "data${Sep}fonts${Sep}SairaCondensed-LICENSE.txt")

function Say($t) { Write-Host $t }
function Stop-Here($t) { throw ("STOP: " + $t) }
function Sha($file) { return (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToUpperInvariant() }
function Ask($question, $default) {
    if ($Quiet) { return $default }
    $a = Read-Host ($question + " [" + $default + "]")
    if ([string]::IsNullOrWhiteSpace($a)) { return $default }
    return $a.Trim().Trim('"')
}
function Yes($a) { return $a -match '^(y|yes)$' }
function Game-Running { return @(Get-Process -Name "ehm" -ErrorAction SilentlyContinue).Count -gt 0 }
function Docs { $d = [Environment]::GetFolderPath("MyDocuments"); if (-not $d) { $d = $HOME }; return $d }

# ---------- the download ----------
function Check-Package {
    $list = Join-Path $PSScriptRoot "files.txt"
    if (-not (Test-Path -LiteralPath $list)) { Stop-Here "Files are missing. Right click on the zip, Extract All, then start this again in the new folder." }
    $names = @()
    foreach ($line in (Get-Content -LiteralPath $list)) {
        if ($line -notmatch '^([0-9A-Fa-f]{64})\s+(\S.*)$') { continue }
        $sum = $Matches[1]; $name = $Matches[2].Trim()
        if ($name -match '[\\/:]') { Stop-Here "files.txt holds a wrong name: $name" }
        $file = Join-Path $Mod $name
        if (-not (Test-Path -LiteralPath $file)) { Stop-Here "A file is missing: $name. Your antivirus may have moved it. Please tell Celtic on the EHM community Discord; do not switch your antivirus off." }
        if ((Sha $file) -ne $sum.ToUpperInvariant()) { Stop-Here "This file is damaged or was changed: $name. Please download the mod again." }
        $names += $name
    }
    if ($names.Count -lt 5) { Stop-Here "files.txt is damaged. Please download the mod again." }
    $d = Join-Path $PSScriptRoot "database.txt"                 # only in packages that bring a database
    if (Test-Path -LiteralPath $d) { foreach ($line in (Get-Content -LiteralPath $d)) {
        if ($line -notmatch '^([0-9A-F]{64})\s+(\S.*)$') { continue }
        $sum = $Matches[1]; $f = Join-Path (Join-Path $PSScriptRoot "database") $Matches[2].Trim()
        if (-not (Test-Path -LiteralPath $f) -or (Sha $f) -ne $sum) { Stop-Here "A file of the database is missing or damaged. Please download the mod again." }
    } }
    return $names
}

# ---------- Steam (only read) ----------
function Steam-Libraries {
    $steam = @()
    foreach ($k in @(@("HKCU:\Software\Valve\Steam", "SteamPath"), @("HKLM:\SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"), @("HKLM:\SOFTWARE\Valve\Steam", "InstallPath"))) {
        try { $steam += [string](Get-ItemProperty -Path $k[0] -Name $k[1] -ErrorAction Stop).($k[1]) } catch { }
    }
    if (${env:ProgramFiles(x86)}) { $steam += Join-Path ${env:ProgramFiles(x86)} "Steam" }
    $libs = @()
    foreach ($s in $steam) {
        if (-not $s -or -not (Test-Path -LiteralPath $s)) { continue }
        $libs += $s
        $vdf = Join-Path (Join-Path $s "steamapps") "libraryfolders.vdf"
        if (Test-Path -LiteralPath $vdf) { foreach ($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw -Encoding UTF8), '"path"\s+"([^"]+)"')) { $libs += $m.Groups[1].Value.Replace('\\', '\') } }
    }
    $out = @(); foreach ($l in $libs) { $f = [System.IO.Path]::GetFullPath($l).TrimEnd('\', '/'); if ([System.IO.Directory]::Exists($f) -and $out -notcontains $f) { $out += $f } }     # a library on a drive that is not there any more is left out (Join-Path would stop)
    return ,$out
}
function Find-Game($libs) {
    if ($GameFolder) { return $GameFolder }
    foreach ($l in $libs) {
        $apps = Join-Path $l "steamapps"; $acf = Join-Path $apps "appmanifest_$AppId.acf"; $dir = "Eastside Hockey Manager"
        if (Test-Path -LiteralPath $acf) { $m = [regex]::Match((Get-Content -LiteralPath $acf -Raw -Encoding UTF8), '"installdir"\s+"([^"]+)"'); if ($m.Success) { $dir = $m.Groups[1].Value } }
        $g = Join-Path (Join-Path $apps "common") $dir
        if (Test-Path -LiteralPath (Join-Path $g "ehm.exe")) { return $g }
    }
    return ""
}
function Need-Game($libs) {
    $g = Find-Game $libs
    if (-not $g) { Say "The game was not found in your Steam libraries."; $g = Ask "Folder with ehm.exe (in Steam: right click on the game, Manage, Browse local files)" "" }
    if (-not $g) { Stop-Here "Eastside Hockey Manager was not found. You must own it on Steam and have it installed." }
    $g = [System.IO.Path]::GetFullPath($g).TrimEnd('\', '/'); $exe = Join-Path $g "ehm.exe"
    if (-not (Test-Path -LiteralPath $exe)) { Stop-Here "There is no ehm.exe in: $g" }
    if ($g -notmatch '[\\/]steamapps[\\/]common[\\/][^\\/]+$') { Stop-Here "This is not the folder of a Steam game: $g. The mod works only with the game in your Steam library." }
    return $g
}
function Check-Exe($g) {
    $exe = Join-Path $g "ehm.exe"
    if ((Get-Item -LiteralPath $exe).Length -ne $ExeSize -or (Sha $exe) -ne $ExeSha) {
        $old = Join-Path (Split-Path -Parent (Split-Path -Parent $g)) "appmanifest_$AppId.acf"; $beta = (Test-Path -LiteralPath $old) -and ((Get-Content -LiteralPath $old -Raw) -match '"BetaKey"\s+"public-beta"')
        if (-not $beta) { Stop-Here "This is not Eastside Hockey Manager 1.5.0. Steam gives version 1.5.0 only as a public beta. In Steam: right click on the game, Properties, Game Versions & Betas, choose public-beta, wait for the download, then start this again. The mod works only with the original program from Steam." }
        Stop-Here "This is not the original Eastside Hockey Manager 1.5.0 from Steam. The mod works only with that. If you own the game: in Steam right click on it, Properties, Installed Files, Verify, then start this again."
    }
}

# ---------- logo and photo packs (only read) ----------
function Count-Pack($folder) {
    $logos = 0; $photos = 0
    foreach ($d in @($folder, (Join-Path $folder "logos"))) {
        $c = Join-Path $d "clubs"
        if (Test-Path -LiteralPath $c) { $logos += @(Get-ChildItem -LiteralPath $c -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -match '^\.(png|jpg|ehg)$' }).Count }
    }
    foreach ($d in @($folder, (Join-Path $folder "players"), (Join-Path $folder "nonplayers"))) {
        if (Test-Path -LiteralPath $d) { $photos += @(Get-ChildItem -LiteralPath $d -File -ErrorAction SilentlyContinue | Where-Object { $_.Name -match '_\d{1,2}_\d{1,2}_\d{4}\.(png|jpg|ehg)$' }).Count }
    }
    return @($logos, $photos)
}
function Look-Packs($libs, $g) {
    $where = @()
    foreach ($l in $libs) {
        $w = Join-Path (Join-Path (Join-Path (Join-Path $l "steamapps") "workshop") "content") $AppId
        if (Test-Path -LiteralPath $w) { foreach ($d in (Get-ChildItem -LiteralPath $w -Directory)) { $where += ,@($d.FullName, ("Steam Workshop item " + $d.Name)) } }
    }
    $where += ,@((Join-Path (Join-Path $g "data") "pictures"), "folder of the game")
    $si = Join-Path (Docs) "Sports Interactive"
    if (Test-Path -LiteralPath $si) { foreach ($d in (Get-ChildItem -LiteralPath $si -Directory -Filter "*EHM*")) { foreach ($p in @("pictures", (Join-Path "data" "pictures"))) { $where += ,@((Join-Path $d.FullName $p), "Documents") } } }
    $l = 0; $p = 0
    foreach ($x in $where) {
        if (-not (Test-Path -LiteralPath $x[0])) { continue }
        $n = Count-Pack $x[0]; $l += $n[0]; $p += $n[1]
        if ($n[0]) { Say ("  logos:   {0,6}  {1}" -f $n[0], $x[1]) }
        if ($n[1]) { Say ("  photos:  {0,6}  {1}" -f $n[1], $x[1]) }
    }
    if ($l -or $p) { Say "  The game uses these packs by itself, and so does the mod. They stay where they are." }
    if (-not $l) { Say "  No club logos found. The pages work without them. For real logos open the Steam Workshop of the game and subscribe to a logo pack, for example ""Logo Mega Pack - Premier Pivot Rosters""; Steam puts it in the right place." }
    if (-not $p) { Say "  No player photos found. For photos subscribe to a player photo pack (facepack) in the same Workshop." }
}

# ---------- roster databases ----------
# The game takes a database from a folder of its own in data\database. Found ones are only read. A database is copied only after a yes, always into a new
# folder, never over a file that is there. What was copied is written down with its check sum, and only unchanged copies are removed again.
function Db-List($libs, $g) {
    $r = @(); $places = @()
    foreach ($l in $libs) {
        $w = Join-Path (Join-Path (Join-Path (Join-Path $l "steamapps") "workshop") "content") $AppId
        if (Test-Path -LiteralPath $w) { foreach ($d in @(Get-ChildItem -LiteralPath $w -Directory)) { $places += ,@($d.FullName, "workshop", $d.Name); foreach ($e in @(Get-ChildItem -LiteralPath $d.FullName -Directory)) { $places += ,@($e.FullName, "workshop", $d.Name) } } }
    }
    $own = @(Join-Path (Join-Path $g "data") "database"); $si = Join-Path (Docs) "Sports Interactive"
    if (Test-Path -LiteralPath $si) { foreach ($d in @(Get-ChildItem -LiteralPath $si -Directory -Filter "*EHM*")) { $own += (Join-Path $d.FullName "databases") } }
    foreach ($o in $own) { if (Test-Path -LiteralPath $o) { foreach ($d in @(Get-ChildItem -LiteralPath $o -Directory)) { $places += ,@($d.FullName, "game", $d.Name) } } }
    foreach ($p in $places) { $f = Join-Path $p[0] "database.db"; if (Test-Path -LiteralPath $f) { $r += ,@($p[0], $p[1], $p[2], (Sha $f)) } }
    return ,$r
}
# What to do: @(source folder, name of the new folder, question, answer without a question) or nothing
function Db-Plan($libs, $g) {
    $all = Db-List $libs $g; $there = @(); Say "Databases:"
    foreach ($x in $all) {
        $t = $(if ($x[3] -eq $DbSha) { "  (version $DbVer, the one the lists of the mod fit exactly)" } else { "" })
        if ($x[1] -eq "game") { $there += $x[3]; Say ("  in the game:     " + $x[2] + $t) } else { Say ("  Steam Workshop:  item " + $x[2] + $t) }
    }
    $list = Join-Path $PSScriptRoot "database.txt"
    if (Test-Path -LiteralPath $list) {
        $name = ""; $credit = ""; foreach ($l in (Get-Content -LiteralPath $list)) { if ($l -match '^name=(.+)$') { $name = $Matches[1].Trim() } elseif ($l -match '^credit=(.+)$') { $credit = $Matches[1].Trim() } }
        $src = Join-Path $PSScriptRoot "database"; Say "  in this package: $name. $credit"
        if ($there -contains (Sha (Join-Path $src "database.db"))) { Say "  The game has this database already."; return $null }
        return @($src, $name, "Copy the database of the package into the game, as a new one beside yours?", "y")
    }
    if ($there.Count -eq 0) { Say "  None in the game besides its own. The mod works with any database; its lists of real people fit one of the 2026-27 season best." }
    return $null
}
function Db-Marker($g) {
    $r = @(); $f = Join-Path $g $DbMark
    if (Test-Path -LiteralPath $f) { foreach ($l in (Get-Content -LiteralPath $f)) { if ($l -match '^([0-9A-F]{64})\s+(data\\database\\[^\\/:]+\\[^/:]+)$' -and $l -notmatch '\.\.') { $r += ,@($Matches[1], $Matches[2]) } } }
    return ,$r
}
function Db-Copy($g, $src, $name) {
    $to = Join-Path (Join-Path (Join-Path $g "data") "database") $name; $files = @(Get-ChildItem -LiteralPath $src -Recurse -File); $sum = 0; $todo = @()
    if (Test-Path -LiteralPath $to) { Say "Database: there is already a folder data\database\$name. It was left as it is, nothing was copied."; return }
    foreach ($f in $files) { $sum += $f.Length }
    try { $free = (New-Object System.IO.DriveInfo ([System.IO.Path]::GetPathRoot($g))).AvailableFreeSpace } catch { $free = $sum * 2 }
    if ($free -lt $sum + 100MB) { Say "Database: not enough free space on the drive of the game, nothing was copied."; return }
    foreach ($f in $files) { $rel = $f.FullName.Substring($src.Length).TrimStart('\', '/'); $todo += ,@($f.FullName, $rel, (Sha $f.FullName)) }
    $list = @("EHM Revamped: database files copied by its installer, with check sums. Uninstall.bat removes them only if they are unchanged.")
    foreach ($o in (Db-Marker $g)) { $list += ($o[0] + "  " + $o[1]) }
    foreach ($t in $todo) { $list += ($t[2] + "  data\database\$name\" + $t[1].Replace('/', '\')) }
    Set-Content -LiteralPath (Join-Path $g $DbMark) -Value $list -Encoding UTF8
    foreach ($t in $todo) {
        $d = Join-Path $to $t[1]; $dir = Split-Path -Parent $d; if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }
        [System.IO.File]::Copy($t[0], $d, $false)                # false = never over a file that is there
        (Get-Item -LiteralPath $d).IsReadOnly = $false
        if ((Sha $d) -ne $t[2]) { Remove-Item -LiteralPath $d -Force; Say "Database: this file could not be copied: $($t[1])"; return }
    }
    Say "Database: copied to data\database\$name. Choose it when you start a new career. Careers you have are not changed."
}
function Db-Remove($g) {
    $n = 0; $left = 0; $dirs = @{}
    foreach ($o in (Db-Marker $g)) {
        $f = Join-Path $g ($o[1].Replace('\', [string]$Sep)); $dirs[(Join-Path (Join-Path (Join-Path $g "data") "database") $o[1].Split('\')[2])] = 1
        if (-not (Test-Path -LiteralPath $f)) { continue }
        if ((Sha $f) -eq $o[0]) { Remove-Item -LiteralPath $f -Force; $n++ } else { $left++ }
    }
    foreach ($d in @($dirs.Keys)) { if (Test-Path -LiteralPath $d) {
        foreach ($e in @(Get-ChildItem -LiteralPath $d -Recurse -Directory | Sort-Object { $_.FullName.Length } -Descending)) { if (@(Get-ChildItem -LiteralPath $e.FullName -Force).Count -eq 0) { Remove-Item -LiteralPath $e.FullName } }
        if (@(Get-ChildItem -LiteralPath $d -Force).Count -eq 0) { Remove-Item -LiteralPath $d } } }
    $m = Join-Path $g $DbMark; if (Test-Path -LiteralPath $m) { Remove-Item -LiteralPath $m -Force }
    if ($n) { Say "Database files copied by the installer and removed: $n" }
    if ($left) { Say "Database files that you have changed since then stay: $left" }
}

# ---------- the list of what was added ----------
function Read-Marker($g) {
    $h = @{}; $f = Join-Path $g $Marker
    if (Test-Path -LiteralPath $f) { foreach ($l in (Get-Content -LiteralPath $f)) { if ($l -match '^([0-9A-F]{64})\s+(\S.*)$') { $h[$Matches[2].Trim()] = $Matches[1] } } }
    return $h
}
# d3d9.dll is also the name that ReShade and similar tools use: only a file that is really ours is renewed or removed.
function Is-Ours($f) { return ([System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($f)) -replace "`0", "").Contains("The file ehm_modern.dll of EHM Revamped") }
# A file goes first under another name into the folder and takes its place only when it is complete, so a broken-off installation leaves no half file. A read-only mark, for example of a downloaded file, is taken off.
function Unlock($f) { if (Test-Path -LiteralPath $f) { $i = Get-Item -LiteralPath $f -Force; if ($i.IsReadOnly) { $i.IsReadOnly = $false } } }
function Swap($part, $to) { Unlock $part; Unlock $to; if (Test-Path -LiteralPath $to) { [System.IO.File]::Delete($to) }; [System.IO.File]::Move($part, $to) }
function Put($from, $to) { $part = $to + ".part"; Unlock $part; [System.IO.File]::Copy($from, $part, $true); Swap $part $to }
function Can-Write($g) {
    $t = Join-Path $g ("ehm_revamped_test_" + [guid]::NewGuid().ToString("N") + ".tmp")
    try { [System.IO.File]::WriteAllText($t, "x"); [System.IO.File]::Delete($t); return $true } catch { return $false }
}

# The game's own text file is only read. A new file beside it holds its lines and the mod's: "@ 1310" = the next lines stand behind line 1310.
function Make-Text($g, $out) {
    $file = Join-Path (Join-Path (Join-Path $g "data") "match events") "events_eng.cfg"
    if (-not (Test-Path -LiteralPath $file)) { return $false }; $have = Sha $file; $mine = $false
    $enc = [System.Text.Encoding]::GetEncoding(28591)          # one byte = one letter, so nothing is changed on the way
    $old = $enc.GetString([System.IO.File]::ReadAllBytes($file)) -split "`r`n"
    $new = $enc.GetString([System.IO.File]::ReadAllBytes((Join-Path $Mod "commentary_lines.txt"))) -split "`r`n"
    $at = @{}; $where = -1; $want = ""; $cut = @{}; $found = $false
    foreach ($l in $new) {
        if ($l -match '^# sha256 of the result: ([0-9A-Fa-f]{64})') { $want = $Matches[1].ToUpperInvariant(); continue }
        if ($l -match '^# base: ([0-9A-Fa-f]{64})') { $mine = $Matches[1].ToUpperInvariant() -eq $have; if ($mine) { $found = $true }; $where = -1; continue }
        if (-not $mine -or $l.StartsWith("#")) { continue }
        if ($l -match '^- (\d+)$') { $cut[[int]$Matches[1] - 1] = 1; continue }
        if ($l -match '^@ (\d+)$') { $where = [int]$Matches[1]; $at[$where] = New-Object System.Collections.Generic.List[string]; continue }
        if ($where -ge 0) { if ($l -match '^& (\d+)$') { $l = $old[[int]$Matches[1] - 1] }; $at[$where].Add($l) }
    }
    if (-not $found) { return $false }
    $r = New-Object System.Collections.Generic.List[string]
    for ($i = 0; $i -le $old.Length; $i++) {
        if ($at.ContainsKey($i)) { foreach ($l in $at[$i]) { $r.Add($l) } }
        if ($i -lt $old.Length -and -not $cut.ContainsKey($i)) { $r.Add($old[$i]) }
    }
    Unlock $out; [System.IO.File]::WriteAllBytes($out, $enc.GetBytes([string]::Join("`r`n", $r.ToArray())))
    if ((Sha $out) -ne $want) { Remove-Item -LiteralPath $out; return $false }
    return $true
}

# An update keeps what you have changed yourself: a value that differs from the delivered file of the last version is taken over.
function Read-Ini($file) {
    $h = @{}; $sec = ""
    foreach ($l in (Get-Content -LiteralPath $file)) {
        if ($l -match '^\s*\[(.+?)\]') { $sec = $Matches[1]; continue }
        if ($l -match '^\s*([^;=\s][^=]*?)\s*=\s*([^;]*?)\s*(;.*)?$') { $h["$sec|$($Matches[1])"] = $Matches[2] }
    }
    return $h
}
function Update-Ini($g) {
    $new = Join-Path $Mod "ehm_modern.ini"; $now = Join-Path $g "ehm_modern.ini"; $was = Join-Path $g "ehm_modern_delivered.ini"; $n = 0
    if ((Test-Path -LiteralPath $now) -and (Test-Path -LiteralPath $was)) {
        $a = Read-Ini $now; $b = Read-Ini $was; $c = Read-Ini $new; $sec = ""; $out = @(); $more = @{}
        foreach ($k in @($a.Keys)) {                          # what the mod itself or the player has added and no delivered file holds, for example the choice of the classic pages
            if ($b.ContainsKey($k) -or $c.ContainsKey($k) -or $k -notmatch '^([^|]+)\|(.+)$') { continue }
            $s = $Matches[1]; $v = $Matches[2] + "=" + $a[$k]; if (-not $more.ContainsKey($s)) { $more[$s] = @() }; $more[$s] += $v
        }
        foreach ($l in (Get-Content -LiteralPath $new)) {
            if ($l -match '^\s*\[(.+?)\]') { $sec = $Matches[1]; $out += $l; if ($more.ContainsKey($sec)) { $out += $more[$sec]; $more.Remove($sec) }; continue }
            elseif ($l -match '^([^;=\s][^=]*)=(.*)$') {
                $name = $Matches[1]; $k = "$sec|$name"
                if ($a.ContainsKey($k) -and $b.ContainsKey($k) -and $a[$k] -ne $b[$k]) { $l = "$name=" + $a[$k]; $n++ }
            }
            $out += $l
        }
        foreach ($s in @($more.Keys)) { $out += ""; $out += ("[" + $s + "]"); $out += $more[$s] }
        Set-Content -LiteralPath ($now + ".part") -Value $out -Encoding Default -Force; Swap ($now + ".part") $now      # Default = as Get-Content has read it and as the game reads it
    } else { Put $new $now }
    Put $new $was
    return $n
}
# lists of the mod (csv, cfg) that are not as this installer has put them there: the player has edited them, for example with the EHM Revamped Editor
function Own-Lists($g, $had) {
    foreach ($n in @($had.Keys)) { if ($n -match '^ehm_modern_.+\.(csv|cfg)$' -and $n -ne "ehm_modern_events.cfg") {
        $f = Join-Path $g $n; $m = Join-Path $Mod $n; if (-not (Test-Path -LiteralPath $f)) { continue }; $x = Sha $f
        if ($x -ne $had[$n] -and -not ((Test-Path -LiteralPath $m) -and (Sha $m) -eq $x)) { $n } } }      # the same as in this package: put there by an update that was broken off, not edited
}
function Career-Files($folder) { return @(Get-ChildItem -LiteralPath $folder -File | Where-Object { $_.Name -match '^ehm_.+_.+\.dat$' }) }
function Career-Folder { return (Join-Path (Docs) "EHM Revamped career files") }

# ---------- install ----------
function Install-Mod {
    Say "EHM Revamped - unofficial, free fan mod for Eastside Hockey Manager 1.5.0"
    Say "Not affiliated with or endorsed by Sports Interactive, SEGA, the original creator, the NHL or any league or club."; Say ""
    $names = Check-Package; Say "Download:  complete, $($names.Count) files"
    $libs = Steam-Libraries; $g = Need-Game $libs
    Say "Game:      $g"; Check-Exe $g; Say "Version:   1.5.0, the original from Steam"
    if (Game-Running) { Stop-Here "Eastside Hockey Manager is running. Close it first." }
    $had = Read-Marker $g; $update = $had.Count -gt 0
    foreach ($n in $names) {                                   # never over something that is not ours
        $f = Join-Path $g $n
        if ((Test-Path -LiteralPath $f) -and (-not $had.ContainsKey($n) -or ($n -eq "d3d9.dll" -and -not (Is-Ours $f)))) {
            if ($n -eq "d3d9.dll") { Stop-Here "There is already a d3d9.dll of another program in the folder of the game (ReShade and similar tools use this name). Both cannot work together. Nothing was changed." }
            Stop-Here "There is already a file $n in the folder of the game that this installer has not put there. Nothing was changed."
        }
    }
    if (-not (Can-Write $g)) { Stop-Here "Windows does not allow writing in the folder of the game. Nothing was changed." }
    Say "Packs:"; Look-Packs $libs $g
    $db = Db-Plan $libs $g
    Say ""
    if ($update) { Say "EHM Revamped is there already. Its files will be renewed. Careers and the settings you have changed stay." }
    else { Say "What happens now: $($names.Count + 3) files are added to the folder of the game. No file of the game is changed. The new look goes into data\skins\rinkside, the trophy pictures into modern_trophies." }
    if ($CheckOnly) { Say "Check only: nothing was changed."; return }
    Say "IMPORTANT: copy your saves (Documents\Sports Interactive\EHM\games) to a safe place first, and start a new career with the mod."
    if (-not (Yes (Ask "Go on? (y/n)" "y"))) { Say "Nothing was changed."; return }
    if ($db -and -not (Yes (Ask ($db[2] + " (y/n)") $db[3]))) { $db = $null }
    $list = @("EHM Revamped: files added by its installer, with check sums. Uninstall.bat needs this list.")
    $mine0 = @(Own-Lists $g $had)
    foreach ($n in $names) { $list += ($(if ($mine0 -contains $n) { $had[$n] } else { Sha (Join-Path $Mod $n) }) + "  " + $n) }      # an edited list keeps the sum of the delivered one, so that it is still known as edited
    foreach ($n in @("ehm_modern_events.cfg", "ehm_modern_delivered.ini")) { $list += (("0" * 64) + "  " + $n) }
    $mk = Join-Path $g $Marker; Set-Content -LiteralPath ($mk + ".part") -Value $list -Encoding ASCII -Force; Swap ($mk + ".part") $mk      # first, so that a broken-off installation can be repeated or removed
    $mine = @(Own-Lists $g $had)
    foreach ($n in $names) {
        if ($n -eq "ehm_modern.ini" -or $n -eq "commentary_lines.txt" -or $n -eq "d3d9.dll") { continue }
        if ($mine -contains $n) {                              # a list he has edited stays; the new one lies beside it
            if ((Sha (Join-Path $Mod $n)) -ne $had[$n]) { Put (Join-Path $Mod $n) (Join-Path $g ($n + ".new")) }
            continue
        }
        Put (Join-Path $Mod $n) (Join-Path $g $n)
        if ((Sha (Join-Path $g $n)) -ne (Sha (Join-Path $Mod $n))) { Stop-Here "This file could not be copied: $n. Start Install.bat again." }
    }
    if ($mine.Count) { Say "Lists you have edited yourself stay as they are: $($mine -join ', '). Where this version brings a newer one, it lies beside yours with .new at the end." }
    $kept = Update-Ini $g; if ($kept) { Say "Your own settings kept: $kept" }
    if (-not (Make-Text $g (Join-Path $g "ehm_modern_events.cfg"))) { Say "The commentary file of your game was changed by you or by another mod, so the extra commentary is left out. Everything else works." }
    $c = Career-Folder
    if (Test-Path -LiteralPath $c) { $k = 0; foreach ($f in @(Career-Files $c)) { $t = Join-Path $g $f.Name; if (-not (Test-Path -LiteralPath $t)) { Put $f.FullName $t; $k++ } }; if ($k) { Say "Career files of an earlier installation put back: $k" } }
    if ($db) { try { Db-Copy $g $db[0] $db[1] } catch { Say "Database: not copied ($($_.Exception.Message)). The mod itself is not affected." } }
    Unpack-Pak $g "ehm_modern_skin.pak" "data\skins\rinkside\version.txt" $false "The new look"
    Unpack-Pak $g "ehm_modern_trophies.pak" "modern_trophies\version.txt" $true "Trophy pictures"
    Put (Join-Path $Mod "d3d9.dll") (Join-Path $g "d3d9.dll")      # last: from now on the mod is on
    Say ""; Say "Done. Start Eastside Hockey Manager in your Steam library, as always."
    Say "The new look comes on by itself at the first start. To change it: Preferences, Display, Skins."
    Say "To play without the mod: 'Mod on or off.bat'. To remove it: Uninstall.bat. Questions: direct message to Celtic on the EHM community Discord."
}

# The new look and the trophy pictures: the same files, the same names and the same stamps as the mod itself uses, so that the skin is in the list at the first start already.
# If anything goes wrong here nothing is lost: the mod does it at its first start. A trophy picture that is there already from the player himself stays.
function Pak-Read($file, $act) {
    $r = New-Object System.IO.BinaryReader([System.IO.File]::OpenRead($file))
    try {
        if ([System.Text.Encoding]::ASCII.GetString($r.ReadBytes(8)) -ne "EHMSKIN1") { throw "not readable" }
        $v = $r.ReadUInt32(); $cnt = $r.ReadUInt32(); if ($cnt -gt 5000) { throw "not readable" }
        for ($i = 0; $i -lt $cnt; $i++) {
            $nl = $r.ReadUInt16(); $size = $r.ReadUInt32(); $name = [System.Text.Encoding]::ASCII.GetString($r.ReadBytes($nl)); $data = $r.ReadBytes([int]$size)
            if ($name.Contains("..") -or $name.Contains(":") -or -not ($name.StartsWith("data\skins\rinkside") -or $name.StartsWith("data\fonts\SairaCondensed") -or $name.StartsWith("modern_trophies\"))) { throw "a name that does not belong there" }
            & $act $name $data
        }
        return $v
    } finally { $r.Close() }
}
function Unpack-Pak($g, $pak, $stamp, $keep, $what) {
    try {
        $script:PakN = 0; $t = Join-Path $g ($stamp.Replace("\", [string]$Sep)); $own = $keep -and -not (Test-Path -LiteralPath $t)
        $v = Pak-Read (Join-Path $Mod $pak) {
            param($name, $data)
            $f = Join-Path $g ($name.Replace("\", [string]$Sep)); $d = Split-Path -Parent $f
            if (-not (Test-Path -LiteralPath $d)) { New-Item -ItemType Directory -Path $d -Force | Out-Null }
            if (-not ($own -and (Test-Path -LiteralPath $f))) { [System.IO.File]::WriteAllBytes($f, $data) }; $script:PakN++
        }
        [System.IO.File]::WriteAllText($t, ("" + $v + "`r`n"))
        Say "${what}: $script:PakN files in place."
    } catch { Say "$what will be put in place at the first start of the game ($($_.Exception.Message))." }
}
# takes out the trophy pictures that are still the ones of the mod; others stay
function Remove-Trophies($g) {
    $d = Join-Path $g "modern_trophies"; $pak = Join-Path $g "ehm_modern_trophies.pak"; if (-not (Test-Path -LiteralPath $d) -or -not (Test-Path -LiteralPath $pak)) { return }
    if ((Get-Item -LiteralPath $d -Force).Attributes -band [System.IO.FileAttributes]::ReparsePoint) { return }
    try {
        $null = Pak-Read $pak { param($name, $data) $f = Join-Path $g ($name.Replace("\", [string]$Sep)); if ((Test-Path -LiteralPath $f) -and (Get-Item -LiteralPath $f).Length -eq $data.Length) { Remove-Item -LiteralPath $f -Force } }
        $t = Join-Path $d "version.txt"; if (Test-Path -LiteralPath $t) { Remove-Item -LiteralPath $t -Force }
        if (@(Get-ChildItem -LiteralPath $d -Force).Count -eq 0) { Remove-Item -LiteralPath $d -Force } else { Say "Your own pictures in modern_trophies stay." }
    } catch { Say "The folder modern_trophies could not be taken out: $($_.Exception.Message)" }
}

# ---------- on and off ----------
function Switch-Mod {
    $g = Need-Game (Steam-Libraries); $ini = Join-Path $g "ehm_modern.ini"
    if ((Read-Marker $g).Count -eq 0 -or -not (Test-Path -LiteralPath $ini)) { Stop-Here "EHM Revamped is not installed." }
    if (Game-Running) { Stop-Here "Eastside Hockey Manager is running. Close it first." }
    $on = (Read-Ini $ini)["mod|enabled"] -ne "0"; $sec = ""; $out = @()
    foreach ($l in (Get-Content -LiteralPath $ini)) { if ($l -match '^\s*\[(.+?)\]') { $sec = $Matches[1] } elseif ($sec -eq "mod" -and $l -match '^enabled=') { $l = "enabled=" + $(if ($on) { "0" } else { "1" }) }; $out += $l }
    Set-Content -LiteralPath ($ini + ".part") -Value $out -Encoding Default -Force; Swap ($ini + ".part") $ini
    if ($on) { Say "The mod is now OFF. The game starts as it came from Steam. Careers started with the mod are best left alone until it is on again." } else { Say "The mod is now ON." }
}

# ---------- uninstall ----------
function Uninstall-Mod {
    $g = Need-Game (Steam-Libraries); $had = Read-Marker $g
    if ($had.Count -eq 0) { Stop-Here "EHM Revamped is not installed in: $g" }
    if (Game-Running) { Stop-Here "Eastside Hockey Manager is running. Close it first." }
    Say "This takes EHM Revamped out of: $g"; Say "The game, your saves, databases and preferences stay as they are. A database that Install.bat has copied is removed, but only if it is unchanged."
    if (-not (Yes (Ask "Go on? (y/n)" "n"))) { Say "Nothing was changed."; return }
    $skin = Yes (Ask "Is the skin in Preferences, Display set to Traditional or another one than Rinkside? With n the files of Rinkside stay, so that the game finds them. (y/n)" "n")
    $c = @(Career-Files $g)
    if ($c.Count) { $to = Career-Folder; if (-not (Test-Path -LiteralPath $to)) { New-Item -ItemType Directory -Path $to | Out-Null }
        foreach ($f in $c) { Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $to $f.Name) -Force; if ((Sha $f.FullName) -eq (Sha (Join-Path $to $f.Name))) { Remove-Item -LiteralPath $f.FullName -Force } }
        Say "What the mod remembers of your careers: $($c.Count) files moved to $to" }
    $e = @(Own-Lists $g $had) + @(Get-ChildItem -LiteralPath $g -File | Where-Object { $_.Name -match '^ehm_modern.*\.bak$' -or $_.Name -match '^ehm_modern_situations\.csv$' } | ForEach-Object { $_.Name })
    if ($e.Count) { $to = Join-Path (Career-Folder) ("lists " + (Get-Date -Format "yyyy-MM-dd HHmmss")); New-Item -ItemType Directory -Path $to -Force | Out-Null
        foreach ($k in $e) { $f = Join-Path $g $k; if (Test-Path -LiteralPath $f) { Copy-Item -LiteralPath $f -Destination (Join-Path $to $k); if ((Sha $f) -eq (Sha (Join-Path $to $k))) { Remove-Item -LiteralPath $f -Force } } }
        Say "Lists you have edited and their backups: moved to $to" }
    foreach ($k in @(Get-ChildItem -LiteralPath $g -File | Where-Object { $_.Name -match '^ehm_modern_.+\.(csv|cfg)\.new$' })) { Remove-Item -LiteralPath $k.FullName -Force }
    foreach ($k in @(Get-ChildItem -LiteralPath $g -File | Where-Object { $_.Name -match '^(ehm_modern.*|ehm_revamped_files\.txt|commentary_lines\.txt|d3d9\.dll|ehm_.+\.dat)\.part$' })) { Remove-Item -LiteralPath $k.FullName -Force }      # left by a broken-off installation
    Remove-Trophies $g
    $n = 0
    foreach ($k in @($had.Keys) + @("ehm_modern.log", "ehm_modern_prev.log", "ehm_modern_second.log", "ehm_modern_crash.txt", "ehm_modern_crash_tail.txt", "ehm_modern_loader.txt")) {
        if ($k -match '[\\/:]' -or $k -notmatch '^(ehm_modern|commentary_lines|d3d9\.dll$)') { continue }
        $f = Join-Path $g $k; if (-not (Test-Path -LiteralPath $f)) { continue }
        if ($k -eq "d3d9.dll" -and -not (Is-Ours $f)) { Say "The d3d9.dll in the folder is from another program and stays."; continue }
        Remove-Item -LiteralPath $f -Force; $n++
    }
    if ($skin) { $d = Join-Path (Join-Path (Join-Path $g "data") "skins") "rinkside"
        if ((Test-Path -LiteralPath $d) -and -not ((Get-Item -LiteralPath $d -Force).Attributes -band [System.IO.FileAttributes]::ReparsePoint)) { Remove-Item -LiteralPath $d -Recurse -Force }
        foreach ($k in $SkinOwn) { $f = Join-Path $g $k; if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force; $n++ } } }
    Db-Remove $g
    Remove-Item -LiteralPath (Join-Path $g $Marker) -Force
    try { Check-Exe $g; Say "Done, $n files removed. The game is as it was before." }
    catch { Say "Done, $n files removed. The ehm.exe is not the original 1.5.0 any more, for example because Steam has changed the version; this script has not touched it." }
}

try { if ($Uninstall) { Uninstall-Mod } elseif ($Switch) { Switch-Mod } else { Install-Mod }; exit 0 }
catch { Write-Host ""; Write-Host $_.Exception.Message -ForegroundColor Yellow; exit 1 }
