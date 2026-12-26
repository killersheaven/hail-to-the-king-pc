# Builds Evil Dead: Hail to the King for Windows (build.bat) or Android (build-android.bat)
# from your own disc image. It:
#   1. asks for your disc's .cue file (Redump .cue + .bin set),
#   2. downloads a compiler and build tools into the .tools folder (about 400 MB, once),
#   3. reads the game's program from your disc and translates it to C,
#   4. compiles it and puts the finished game in the pc-build folder
#      (Android: an .apk in the android-build folder, for your phone).
# -Android -SelfBuilding (build-android-oneclick.bat) skips the disc steps and makes the
# self-building Android app, which holds no game code and translates the disc on the device.
# -OneClick (build-oneclick.bat) does the same for Windows: a small program that holds no game
# code and prepares the game from the player's disc each time it starts, in the oneclick-build folder.
# Nothing from the game is downloaded or included in this project.
param([string]$Cue, [switch]$Android, [switch]$SelfBuilding, [switch]$OneClick, [string]$OutputDir, [string]$BuildDir, [string]$AndroidSdkRoot, [switch]$Offline)
if ($SelfBuilding) { $Android = $true }
if ($Android) { $OneClick = $false }
$NoDisc = $SelfBuilding -or $OneClick
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'          # makes Invoke-WebRequest much faster
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$Root  = Split-Path -Parent $MyInvocation.MyCommand.Path
$Game  = Join-Path $Root 'games\hail-to-the-king'
$Tools = Join-Path $Root '.tools'
$Out   = if ($OutputDir) { [IO.Path]::GetFullPath($OutputDir) } else { Join-Path $Root $(if ($Android) { 'android-build' } elseif ($OneClick) { 'oneclick-build' } else { 'pc-build' }) }
if ($OutputDir -and (Test-Path -LiteralPath $Out)) { throw 'Explicit output directory must not already exist.' }
if ($BuildDir -and (Test-Path -LiteralPath $BuildDir)) { throw 'Explicit build directory must not already exist.' }
New-Item -ItemType Directory -Force -Path $Tools | Out-Null

# ---------- 0. keep this folder up to date (only where it's switched on) ----------
# A folder with a file named .sync-from-github in it is a developer's copy that should always
# build the latest code: each build first downloads the main branch from GitHub and copies it
# over this folder, then starts the updated build script. Your disc, settings, saves, tools and
# builds are not part of the download, so they stay. Folders without the file (release
# downloads) never change on their own, and neither does a git checkout (it may hold commits
# that aren't on GitHub yet). HTTK_SYNCED stops the restarted script syncing again.
$SyncFlag = Join-Path $Root '.sync-from-github'
if ((Test-Path $SyncFlag) -and (Test-Path (Join-Path $Root '.git'))) {
    Write-Host 'This folder is a git checkout, so it is not updated automatically (that would overwrite local work). Use git pull.' -ForegroundColor Yellow
} elseif ((Test-Path $SyncFlag) -and -not $env:HTTK_SYNCED -and -not $Offline) {
    Write-Host ""; Write-Host "== 0/5  Updating this folder to the latest code on GitHub" -ForegroundColor Cyan
    $zip = Join-Path $Tools 'main.zip'; $tmp = Join-Path $Tools 'main-src'
    try {
        Invoke-WebRequest -UseBasicParsing -OutFile $zip 'https://github.com/killersheaven/hail-to-the-king-pc/archive/refs/heads/main.zip'
        if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
        Expand-Archive -Path $zip -DestinationPath $tmp
        $src = Get-ChildItem $tmp -Directory | Select-Object -First 1
        Copy-Item -Path (Join-Path $src.FullName '*') -Destination $Root -Recurse -Force
        Remove-Item -Recurse -Force $tmp, $zip
        Write-Host "Up to date. Starting the updated build script."
        $env:HTTK_SYNCED = '1'
        $again = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $MyInvocation.MyCommand.Path)
        if ($Cue) { $again += @('-Cue', $Cue) }
        if ($Android) { $again += '-Android' }
        if ($SelfBuilding) { $again += '-SelfBuilding' }
        if ($OneClick) { $again += '-OneClick' }
        & powershell @again
        exit $LASTEXITCODE
    } catch {
        Write-Host "Couldn't update from GitHub ($($_.Exception.Message)); building the code already here." -ForegroundColor Yellow
    }
}

function Step($n, $text) { Write-Host ""; Write-Host "== $n/5  $text" -ForegroundColor Cyan }

# A CMake build folder remembers the full path it was made in. If this folder has been
# moved or copied (say from Downloads to another drive), start that build folder over.
function Reset-IfMoved($dir) {
    $cache = Join-Path $dir 'CMakeCache.txt'
    if (-not (Test-Path $cache)) { return }
    $line = Select-String -Path $cache -Pattern '^CMAKE_CACHEFILE_DIR:INTERNAL=(.*)$' | Select-Object -First 1
    $was = if ($line) { $line.Matches[0].Groups[1].Value } else { '' }
    if (($was -replace '\\', '/') -ne ((Resolve-Path $dir).Path -replace '\\', '/')) {
        Write-Host "This folder was moved; starting the compile over in $dir"
        Remove-Item -Recurse -Force $dir
    }
}

# ---------- 1. the disc ----------
Step 1 $(if ($SelfBuilding) { 'Self-building app: no disc needed here (the device reads it)' } elseif ($OneClick) { 'One-click program: no disc needed here (it asks for the disc when it starts)' } else { 'Finding your disc' })
if (-not $Cue -and -not $NoDisc) {
    $near = @($Root, (Split-Path $Root -Parent)) | Where-Object { $_ } |
            ForEach-Object { Get-ChildItem -Path $_ -Filter *.cue -Recurse -Depth 2 -ErrorAction SilentlyContinue } |
            Where-Object { $_.Name -like '*Hail to the King*' } | Select-Object -First 1
    if ($near) { $Cue = $near.FullName; Write-Host "Found $Cue" }
}
if (-not $Cue -and -not $NoDisc) {
    Add-Type -AssemblyName System.Windows.Forms
    $dlg = New-Object System.Windows.Forms.OpenFileDialog
    $dlg.Title = 'Pick your Evil Dead: Hail to the King disc (.cue)'
    $dlg.Filter = 'Disc image (*.cue)|*.cue'
    if ($dlg.ShowDialog() -ne 'OK') { throw 'No disc picked.' }
    $Cue = $dlg.FileName
}
if (-not $NoDisc) { $Cue = (Resolve-Path $Cue).Path }

# ---------- 2. build tools ----------
Step 2 $(if ($Android) { 'Getting the build tools, Java and Android tools (first time only, about 3 GB)' } else { 'Getting the build tools (first time only)' })
$downloads = @(
    @{ Name = 'llvm-mingw'; Url = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20241217/llvm-mingw-20241217-ucrt-x86_64.zip'; Check = 'bin\x86_64-w64-mingw32-clang.exe' },
    @{ Name = 'cmake';      Url = 'https://github.com/Kitware/CMake/releases/download/v3.30.5/cmake-3.30.5-windows-x86_64.zip';        Check = 'bin\cmake.exe' },
    @{ Name = 'ninja';      Url = 'https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip';                       Check = 'ninja.exe' },
    @{ Name = 'python';     Url = 'https://www.python.org/ftp/python/3.12.7/python-3.12.7-embed-amd64.zip';                            Check = 'python.exe' },
    @{ Name = 'sdl2';       Url = 'https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-devel-2.30.9-mingw.zip';    Check = 'x86_64-w64-mingw32\lib\libSDL2.dll.a' }
)
if ($Android) {
    $downloads = @($downloads | Where-Object { $_.Name -ne 'llvm-mingw' -and $_.Name -ne 'sdl2' }) + @(
        @{ Name = 'jdk';           Url = 'https://github.com/adoptium/temurin17-binaries/releases/download/jdk-17.0.13%2B11/OpenJDK17U-jdk_x64_windows_hotspot_17.0.13_11.zip'; Check = 'bin\javac.exe' },
        @{ Name = 'cmdline-tools'; Url = 'https://dl.google.com/android/repository/commandlinetools-win-11076708_latest.zip'; Check = 'bin\sdkmanager.bat' },
        @{ Name = 'sdl2-src';      Url = 'https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.zip'; Check = 'android-project\app\src\main\java\org\libsdl\app\SDLActivity.java' }
    )
}
$dirs = @{}
foreach ($d in $downloads) {
    $dest = Join-Path $Tools $d.Name
    # zips that hold a single top folder: find the folder that contains the file we need
    $found = $null
    if (Test-Path $dest) {
        $found = Get-ChildItem -Path $dest -Directory -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName } |
                 Where-Object { Test-Path (Join-Path $_ $d.Check) } | Select-Object -First 1
        if (-not $found -and (Test-Path (Join-Path $dest $d.Check))) { $found = $dest }
    }
    if (-not $found) {
        Write-Host "Downloading $($d.Name)..."
        $zip = Join-Path $Tools "$($d.Name).zip"
        if ($Offline) { throw "Offline build: missing cached tool $($d.Name)" }
        Invoke-WebRequest -Uri $d.Url -OutFile $zip -UseBasicParsing
        if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
        New-Item -ItemType Directory -Force -Path $dest | Out-Null
        & tar.exe -xf $zip -C $dest
        if ($LASTEXITCODE -ne 0) { Expand-Archive -Path $zip -DestinationPath $dest -Force }
        Remove-Item $zip
        $found = Get-ChildItem -Path $dest -Directory | ForEach-Object { $_.FullName } |
                 Where-Object { Test-Path (Join-Path $_ $d.Check) } | Select-Object -First 1
        if (-not $found -and (Test-Path (Join-Path $dest $d.Check))) { $found = $dest }
        if (-not $found) { throw "Download of $($d.Name) did not contain $($d.Check)" }
    }
    $dirs[$d.Name] = $found
}
# the embedded Python ignores the script's folder unless its ._pth file is removed
Get-ChildItem -Path $dirs['python'] -Filter 'python*._pth' | Remove-Item -Force
$py    = Join-Path $dirs['python'] 'python.exe'
$cmake = Join-Path $dirs['cmake'] 'bin\cmake.exe'
$ninja = Join-Path $dirs['ninja'] 'ninja.exe'
if (-not $Android) { $llvm = $dirs['llvm-mingw']; $sdl = Join-Path $dirs['sdl2'] 'x86_64-w64-mingw32' }
else {
    # Android SDK pieces through Google's sdkmanager: the platform library, build tools and the NDK
    $env:JAVA_HOME = $dirs['jdk']; $env:PATH = "$($dirs['jdk'])\bin;$env:PATH"
    $sdk = if ($AndroidSdkRoot) { [IO.Path]::GetFullPath($AndroidSdkRoot) } else { Join-Path $Tools 'android-sdk' }; $ndkVer = '30.0.16248370'
    $ndk = Join-Path $sdk "ndk\$ndkVer"; $bt = Join-Path $sdk 'build-tools\34.0.0'; $ajar = Join-Path $sdk 'platforms\android-34\android.jar'
    if (-not ((Test-Path (Join-Path $ndk 'build\cmake\android.toolchain.cmake')) -and (Test-Path (Join-Path $bt 'aapt2.exe')) -and (Test-Path $ajar))) {
        if ($Offline) { throw 'Offline build: required pinned Android SDK/NDK not installed.' }
        $sm = Join-Path $dirs['cmdline-tools'] 'bin\sdkmanager.bat'
        Write-Host 'Accepting the Android SDK licences and downloading the NDK (this is the big one)...'
        ("y`n" * 40) | & $sm "--sdk_root=$sdk" --licenses | Out-Null
        & $sm "--sdk_root=$sdk" 'platforms;android-34' 'build-tools;34.0.0' "ndk;$ndkVer"
        if ($LASTEXITCODE -ne 0) { throw 'The Android tools could not be installed.' }
    }
}

# ---------- 3. program from the disc -> C ----------
if (-not $NoDisc) {
    Step 3 'Reading the game program from your disc'
    & $py (Join-Path $Game 'tools\extract_disc.py') $Cue (Join-Path $Game 'orig')
    if ($LASTEXITCODE -ne 0) { throw 'Could not read the disc.' }
    & $py (Join-Path $Game 'tools\make_overlay.py') (Join-Path $Game 'orig\1ST_READ.BIN')
    if ($LASTEXITCODE -ne 0) { throw 'Could not rebuild the start-up code.' }

    Step 4 'Translating the program to C (a few minutes)'
    Push-Location (Join-Path $Game 'tools')
    try { & $py recomp.py ..\orig\1ST_READ.BIN ..\build\gen | Out-Null; if ($LASTEXITCODE -ne 0) { throw 'Translation failed.' } }
    finally { Pop-Location }
}

# ---------- 5 (Android). compile + package an APK ----------
if ($Android) {
    Step 5 'Compiling for Android and packaging the app (15-30 minutes the first time)'
    $env:PATH = "$(Split-Path $ninja);$env:PATH"
    $adir = if ($BuildDir) { [IO.Path]::GetFullPath($BuildDir) } else { Join-Path $Game $(if ($SelfBuilding) { 'build\android-oneclick' } else { 'build\android' }) }
    $jit = if ($SelfBuilding) { 'ON' } else { 'OFF' }
    $fw = { param($p) $p -replace '\\', '/' }
    Reset-IfMoved (Join-Path $adir "native-$ndkVer")
    & $cmake -S (Join-Path $Game 'android') -B (Join-Path $adir "native-$ndkVer") -G Ninja "-DCMAKE_MAKE_PROGRAM=$(& $fw $ninja)" `
        "-DCMAKE_TOOLCHAIN_FILE=$(& $fw (Join-Path $ndk 'build\cmake\android.toolchain.cmake'))" -DANDROID_ABI=arm64-v8a `
        -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release "-DSDL_SRC=$(& $fw $dirs['sdl2-src'])" -DKH_DEVELOPER_TESTS=OFF "-DJIT=$jit"
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration (Android) failed.' }
    & $ninja -C (Join-Path $adir "native-$ndkVer")
    if ($LASTEXITCODE -ne 0) { throw 'Compiling (Android) failed.' }
    $libmain = Get-ChildItem (Join-Path $adir "native-$ndkVer") -Recurse -Filter 'libmain.so' | Select-Object -First 1
    $libsdl  = Get-ChildItem (Join-Path $adir "native-$ndkVer") -Recurse -Filter 'libSDL2.so' | Select-Object -First 1
    if (-not $libmain -or -not $libsdl) { throw 'The native libraries were not built.' }

    # Java: SDL's activity classes + ours -> classes.dex
    $cls = Join-Path $adir 'classes'; if (Test-Path $cls) { Remove-Item -Recurse -Force $cls }; New-Item -ItemType Directory -Path $cls | Out-Null
    $javas = @(Get-ChildItem (Join-Path $dirs['sdl2-src'] 'android-project\app\src\main\java') -Recurse -Filter *.java) +
             @(Get-ChildItem (Join-Path $Game 'android\java') -Recurse -Filter *.java) | ForEach-Object { '"' + ($_.FullName -replace '\\','/') + '"' }
    $argf = Join-Path $adir 'javac-files.txt'; Set-Content -Path $argf -Value $javas -Encoding ASCII
    & javac -nowarn -source 8 -target 8 -encoding UTF-8 -classpath $ajar -d $cls "@$argf"
    if ($LASTEXITCODE -ne 0) { throw 'Compiling the Java part failed.' }
    $jar = Join-Path $adir 'classes.jar'; & jar cf $jar -C $cls .
    $dex = Join-Path $adir 'dex'; if (Test-Path $dex) { Remove-Item -Recurse -Force $dex }; New-Item -ItemType Directory -Path $dex | Out-Null
    & (Join-Path $bt 'd8.bat') --release --min-api 24 --lib $ajar --output $dex $jar
    if ($LASTEXITCODE -ne 0) { throw 'd8 failed.' }

    # resources, manifest and the bundled textures -> APK; then code and libraries
    $assets = Join-Path $adir 'assets'; if (Test-Path $assets) { Remove-Item -Recurse -Force $assets }
    New-Item -ItemType Directory -Force -Path (Join-Path $assets 'textures') | Out-Null
    Copy-Item (Join-Path $Game 'textures\prompts') (Join-Path $assets 'textures') -Recurse -Force
    if (Get-ChildItem (Join-Path $Game 'android\res') -Directory -Filter 'mipmap-*' -ErrorAction SilentlyContinue | Get-ChildItem -File) { throw 'Use a clean source-review tree: old Android icon resources still exist.' }
    $aapt = Join-Path $bt 'aapt2.exe'; $resz = Join-Path $adir 'res.zip'
    & $aapt compile --dir (Join-Path $Game 'android\res') -o $resz
    if ($LASTEXITCODE -ne 0) { throw 'aapt2 compile failed.' }
    $base = Join-Path $adir 'base.apk'
    $linkExtra = @()
    if ($SelfBuilding) {
        # its own app id and name, so it installs next to the PC-built app
        $resoc = Join-Path $adir 'res-oneclick.zip'
        & $aapt compile --dir (Join-Path $Game 'android\res-oneclick') -o $resoc
        if ($LASTEXITCODE -ne 0) { throw 'aapt2 compile failed.' }
        $linkExtra = @('--rename-manifest-package', 'com.killersheaven.hailtotheking.oneclick', '-R', $resoc)
    }
    & $aapt link -o $base -I $ajar --manifest (Join-Path $Game 'android\AndroidManifest.xml') --min-sdk-version 24 `
        --target-sdk-version 34 -A $assets $resz @linkExtra
    if ($LASTEXITCODE -ne 0) { throw 'aapt2 link failed.' }
    $raw = Join-Path $adir 'unsigned.apk'
    & $py (Join-Path $Game 'tools\apk_add.py') $base $raw "classes.dex=$(Join-Path $dex 'classes.dex')" `
        "lib/arm64-v8a/libmain.so=$($libmain.FullName)" "lib/arm64-v8a/libSDL2.so=$($libsdl.FullName)"
    if ($LASTEXITCODE -ne 0) { throw 'Packaging failed.' }
    $aligned = Join-Path $adir 'aligned.apk'
    & (Join-Path $bt 'zipalign.exe') -f -p 4 $raw $aligned
    if ($LASTEXITCODE -ne 0) { throw 'zipalign failed.' }
    $ks = Join-Path $Tools 'android-signing.keystore'     # your own signing key, made once and kept for updates
    # Its password is never in this script: it comes from HTTK_ANDROID_STOREPASS or from a file in your user folder.
    $passFile = if ($env:HTTK_ANDROID_PASSFILE) { $env:HTTK_ANDROID_PASSFILE } else { Join-Path $HOME '.killersheaven-signing\hail-to-the-king-password.txt' }
    $passGiven = -not [string]::IsNullOrEmpty($env:HTTK_ANDROID_STOREPASS)
    if (-not $passGiven) {
        if (-not (Test-Path $passFile)) {
            if (Test-Path $ks) {
                throw "Set HTTK_ANDROID_STOREPASS to the password of $ks, or put it in $passFile. A key made by an earlier version of this script has the password written in that version."
            }
            New-Item -ItemType Directory -Force -Path (Split-Path $passFile) | Out-Null
            $bytes = New-Object byte[] 16
            [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
            [IO.File]::WriteAllText($passFile, -join ($bytes | ForEach-Object { $_.ToString('x2') }))
            Write-Host "Made a password for your signing key: $passFile  (keep a copy, updates need it)"
        }
        $env:HTTK_ANDROID_STOREPASS = ([IO.File]::ReadAllText($passFile)).Trim()
    }
    try {
        if (-not (Test-Path $ks)) {
            & keytool -genkeypair -keystore $ks -alias httk -keyalg RSA -keysize 2048 -validity 10000 `
                -storepass:env HTTK_ANDROID_STOREPASS -keypass:env HTTK_ANDROID_STOREPASS -dname 'CN=Hail to the King PC build'
            if ($LASTEXITCODE -ne 0) { throw 'keytool failed.' }
        }
        New-Item -ItemType Directory -Force -Path $Out | Out-Null
        $apk = Join-Path $Out $(if ($SelfBuilding) { 'hail-to-the-king-oneclick.apk' } else { 'hail-to-the-king.apk' })
        & (Join-Path $bt 'apksigner.bat') sign --ks $ks --ks-pass env:HTTK_ANDROID_STOREPASS --key-pass env:HTTK_ANDROID_STOREPASS --out $apk $aligned
        if ($LASTEXITCODE -ne 0) { throw 'apksigner failed.' }
    } finally {
        if (-not $passGiven) { Remove-Item Env:HTTK_ANDROID_STOREPASS -ErrorAction SilentlyContinue }
    }
    Copy-Item (Join-Path $Game 'dist\README-android.txt') $Out -Force
    Write-Host ""
    Write-Host "Done. Your app is $apk - see README-android.txt in that folder to install it." -ForegroundColor Green
    return
}

# ---------- 5. compile + package ----------
Step 5 $(if ($OneClick) { 'Compiling (a minute or two)' } else { 'Compiling (10-20 minutes the first time)' })
$env:PATH = "$llvm\bin;$(Split-Path $ninja);$env:PATH"
$bdir = if ($BuildDir) { [IO.Path]::GetFullPath($BuildDir) } else { Join-Path $Game $(if ($OneClick) { 'build\win-oneclick' } else { 'build\win' }) }
Reset-IfMoved $bdir
$cc = (Join-Path $llvm 'bin\x86_64-w64-mingw32-clang.exe') -replace '\\', '/'
& $cmake -S $Game -B $bdir -G Ninja "-DCMAKE_MAKE_PROGRAM=$($ninja -replace '\\','/')" "-DCMAKE_C_COMPILER=$cc" `
    -DCMAKE_BUILD_TYPE=Release -DPLATFORM=sdl -DKH_DEVELOPER_TESTS=OFF "-DJIT=$(if ($OneClick) { 'ON' } else { 'OFF' })" "-DEXT_INC=$(($sdl + '\include') -replace '\\','/')" `
    "-DSDL2_LIB=$(($sdl + '\lib\libSDL2.dll.a') -replace '\\','/')" -DCMAKE_EXE_LINKER_FLAGS=-static
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
& $ninja -C $bdir
if ($LASTEXITCODE -ne 0) { throw 'Compiling failed.' }

if ((Test-Path (Join-Path $Out 'textures\33522E637940C0F6_512x256.png')) -or (Test-Path (Join-Path $Out 'icon.png'))) { throw 'Use a fresh output folder: old artwork remains here. Preserve saves.' }
New-Item -ItemType Directory -Force -Path $Out | Out-Null
Copy-Item (Join-Path $bdir 'hail-to-the-king.exe') $Out -Force
Copy-Item (Join-Path $sdl 'bin\SDL2.dll') $Out -Force
Copy-Item (Join-Path $Game $(if ($OneClick) { 'dist\README-oneclick.txt' } else { 'dist\README.txt' })) (Join-Path $Out 'README.txt') -Force
New-Item -ItemType Directory -Force -Path (Join-Path $Out 'textures') | Out-Null
Copy-Item (Join-Path $Game 'textures\prompts') (Join-Path $Out 'textures') -Recurse -Force
Copy-Item (Join-Path $Root 'LICENSE') (Join-Path $Out 'LICENSE.txt') -Force
if ($OneClick) {
    # what a program handed to other people has to carry: the licences of what's inside it
    Copy-Item (Join-Path $Root 'THIRD_PARTY.md') (Join-Path $Out 'THIRD_PARTY.txt') -Force
    foreach ($doc in @('README.md','REBUILD-AND-NOTICES.md','STB-MIT-NOTICES.txt')) { Copy-Item -LiteralPath (Join-Path $Root $doc) -Destination $Out -Force }
    Copy-Item -LiteralPath (Join-Path $Game 'third_party\tinycc\UPSTREAM.txt') -Destination (Join-Path $Out 'TinyCC-UPSTREAM.txt') -Force
    $noticeDir = Join-Path $Out 'licenses'; New-Item -ItemType Directory -Force -Path $noticeDir | Out-Null
    foreach ($group in @('common','windows')) { Copy-Item -LiteralPath (Join-Path $Root "licenses\$group") -Destination $noticeDir -Recurse -Force }
    Copy-Item (Join-Path $Game 'third_party\tinycc\COPYING') (Join-Path $Out 'LICENSE-TinyCC.txt') -Force
    Copy-Item (Join-Path $Game 'tools\fontpack\OFL.txt') (Join-Path $Out 'LICENSE-CourierPrime.txt') -Force
    Copy-Item (Join-Path $Game 'tools\fontpack\EBGaramond-OFL.txt') (Join-Path $Out 'LICENSE-EBGaramond.txt') -Force
    Write-Host ""
    Write-Host "Done. The program is in $Out - start hail-to-the-king.exe and pick your disc." -ForegroundColor Green
    return
}
$bats = @{ 'play.bat' = ''; 'options.bat' = ' --options'; 'launcher.bat' = ' --launcher' }
# The disc path is written relative to pc-build when the disc sits in or next to this
# folder, so the game keeps working if the whole folder is moved to another drive.
$disc = $Cue
foreach ($up in @(@($Root, '..\'), @((Split-Path $Root -Parent), '..\..\'))) {
    if (-not $up[0]) { continue }
    $base = $up[0].TrimEnd('\') + '\'
    if ($Cue.StartsWith($base, [StringComparison]::OrdinalIgnoreCase)) { $disc = '%~dp0' + $up[1] + $Cue.Substring($base.Length); break }
}
foreach ($b in $bats.Keys) {
    $body = "@echo off`r`ncd /d `"%~dp0`"`r`nhail-to-the-king.exe `"$disc`"$($bats[$b]) 2> log.txt`r`n"
    Set-Content -Path (Join-Path $Out $b) -Value $body -Encoding ASCII -NoNewline
}
Write-Host ""
Write-Host "Done. Your game is in $Out - start launcher.bat." -ForegroundColor Green
