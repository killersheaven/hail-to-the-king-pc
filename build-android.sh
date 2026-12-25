#!/bin/sh
# Builds the Android app (.apk) of Evil Dead: Hail to the King on Linux (or macOS).
# The Windows equivalent is build-android.bat. Two kinds of app:
#   ./build-android.sh "/path/to/Evil Dead - Hail to the King (USA).cue"
#       The PC-built app: the game's program is read from your disc and translated and
#       compiled here, ahead of time. Fastest on the device. -> android-build/hail-to-the-king.apk
#   ./build-android.sh --self-building
#       The self-building app: holds no game code and needs no disc to build. On the device,
#       at every launch, it translates the program on your disc and compiles it with its
#       built-in compiler (TinyCC), in a few seconds. -> android-build/hail-to-the-king-oneclick.apk
#       It installs next to the PC-built app (its own app id, ...hailtotheking.oneclick).
# Needs: python3, cmake, ninja, a JDK 17+ (javac, jar, keytool), curl, unzip, and the
# Android SDK pieces below. Point ANDROID_HOME at an SDK that has them, or leave it unset
# and this script installs them into .tools/android-sdk (about 3 GB, once).
#   platforms;android-34  build-tools;34.0.0  ndk;30.0.16248370
# ABIS picks the CPU types to build for (default: arm64-v8a, every current phone and
# handheld). ABIS="arm64-v8a x86_64" adds a build for x86_64 emulators and Chromebooks.
# The result goes to android-build/. No game data is downloaded or included.
set -e
[ -n "$1" ] || { echo "usage: $0 <your disc .cue> | --self-building"; exit 1; }
if [ "$1" = "--self-building" ]; then
  SELF=1; JIT=ON; APK=hail-to-the-king-oneclick.apk
else
  SELF=0; JIT=OFF; APK=hail-to-the-king.apk
  CUE=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
fi
cd "$(dirname "$0")"; ROOT=$(pwd); G=$ROOT/games/hail-to-the-king; TOOLS=$ROOT/.tools
OUT=$ROOT/android-build; A=$G/build/android
ABIS=${ABIS:-arm64-v8a}
NDK_VER=30.0.16248370; BT_VER=34.0.0; API=34; MIN_API=24
SDL_VER=2.30.9
mkdir -p "$TOOLS"

echo "== 1/5 getting the Android tools (first time only)"
SDK=${ANDROID_HOME:-$TOOLS/android-sdk}
if [ ! -f "$SDK/ndk/$NDK_VER/build/cmake/android.toolchain.cmake" ] || [ ! -x "$SDK/build-tools/$BT_VER/aapt2" ] \
   || [ ! -f "$SDK/platforms/android-$API/android.jar" ]; then
  SM=$SDK/cmdline-tools/latest/bin/sdkmanager
  if [ ! -x "$SM" ]; then
    case "$(uname -s)" in Darwin) os=mac;; *) os=linux;; esac
    curl -fsSL -o "$TOOLS/clt.zip" "https://dl.google.com/android/repository/commandlinetools-$os-11076708_latest.zip"
    rm -rf "$TOOLS/clt"; unzip -q "$TOOLS/clt.zip" -d "$TOOLS/clt"; rm "$TOOLS/clt.zip"
    mkdir -p "$SDK/cmdline-tools"; rm -rf "$SDK/cmdline-tools/latest"; mv "$TOOLS/clt/cmdline-tools" "$SDK/cmdline-tools/latest"
  fi
  yes | "$SM" --sdk_root="$SDK" --licenses >/dev/null || true
  "$SM" --sdk_root="$SDK" "platforms;android-$API" "build-tools;$BT_VER" "ndk;$NDK_VER"
fi
NDK=$SDK/ndk/$NDK_VER; BT=$SDK/build-tools/$BT_VER; AJAR=$SDK/platforms/android-$API/android.jar
# Java 17, as in the Windows build. d8 from build-tools 34 stops with an internal error
# (NullPointerException) on SDL's classes when they are compiled by javac 21, so a
# newer system JDK is not used; Temurin 17 is downloaded into .tools/jdk instead.
jmajor() { "$1/bin/javac" -version 2>&1 | sed -n 's/^javac \([0-9]*\).*/\1/p'; }
JDK=${JAVA_HOME:-}
if [ -z "$JDK" ] || [ "$(jmajor "$JDK")" != 17 ]; then
  JDK=$(ls -d "$TOOLS"/jdk/jdk-17* 2>/dev/null | head -1)
  if [ -z "$JDK" ]; then
    case "$(uname -s)" in Darwin) jos=mac;; *) jos=linux;; esac
    case "$(uname -m)" in arm64|aarch64) jarch=aarch64;; *) jarch=x64;; esac
    curl -fsSL -o "$TOOLS/jdk.tgz" \
      "https://github.com/adoptium/temurin17-binaries/releases/download/jdk-17.0.13%2B11/OpenJDK17U-jdk_${jarch}_${jos}_hotspot_17.0.13_11.tar.gz"
    rm -rf "$TOOLS/jdk"; mkdir -p "$TOOLS/jdk"; tar xzf "$TOOLS/jdk.tgz" -C "$TOOLS/jdk"; rm "$TOOLS/jdk.tgz"
    JDK=$(ls -d "$TOOLS"/jdk/jdk-17* | head -1)
  fi
  [ -d "$JDK/Contents/Home" ] && JDK=$JDK/Contents/Home
fi
export JAVA_HOME=$JDK PATH=$JDK/bin:$PATH
SDL_SRC=$TOOLS/sdl2-src/SDL2-$SDL_VER
if [ ! -f "$SDL_SRC/android-project/app/src/main/java/org/libsdl/app/SDLActivity.java" ]; then
  curl -fsSL -o "$TOOLS/sdl2-src.zip" "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VER/SDL2-$SDL_VER.zip"
  rm -rf "$TOOLS/sdl2-src"; mkdir -p "$TOOLS/sdl2-src"; unzip -q "$TOOLS/sdl2-src.zip" -d "$TOOLS/sdl2-src"; rm "$TOOLS/sdl2-src.zip"
fi

if [ $SELF = 0 ]; then
  echo "== 2/5 reading the program from your disc"
  python3 "$G/tools/extract_disc.py" "$CUE" "$G/orig"
  python3 "$G/tools/make_overlay.py" "$G/orig/1ST_READ.BIN"
  echo "== 3/5 translating it to C (a few minutes)"
  (cd "$G/tools" && python3 recomp.py ../orig/1ST_READ.BIN ../build/gen >/dev/null)
else
  echo "== 2-3/5 self-building app: no disc needed here (the device reads and translates it)"
  A=$G/build/android-oneclick
fi

echo "== 4/5 compiling for Android ($ABIS)"
LIBS=""
for abi in $ABIS; do
  cmake -S "$G/android" -B "$A/native-$NDK_VER-$abi" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-$MIN_API -DCMAKE_BUILD_TYPE=Release -DSDL_SRC="$SDL_SRC" -DKH_DEVELOPER_TESTS=OFF -DJIT=$JIT >/dev/null
  cmake --build "$A/native-$NDK_VER-$abi" -j"$(nproc 2>/dev/null || echo 4)"
  LIBS="$LIBS lib/$abi/libmain.so=$A/native-$NDK_VER-$abi/libmain.so lib/$abi/libSDL2.so=$A/native-$NDK_VER-$abi/SDL/libSDL2.so"
done

echo "== 5/5 packaging the app"
# Java: SDL's activity classes + ours -> classes.dex
rm -rf "$A/classes" "$A/dex" "$A/assets"; mkdir -p "$A/classes" "$A/dex" "$A/assets/textures"
find "$SDL_SRC/android-project/app/src/main/java" "$G/android/java" -name '*.java' > "$A/javac-files.txt"
javac -nowarn -source 8 -target 8 -encoding UTF-8 -classpath "$AJAR" -d "$A/classes" @"$A/javac-files.txt"
jar cf "$A/classes.jar" -C "$A/classes" .
"$BT/d8" --release --min-api $MIN_API --lib "$AJAR" --output "$A/dex" "$A/classes.jar"
# resources, manifest and the bundled textures -> APK; then code and libraries
cp -r "$G/textures/prompts" "$A/assets/textures/"
if find "$G/android/res" -type f -path '*/mipmap-*/*' | grep -q .; then
  echo "Use a clean source-review tree: old Android icon resources still exist." >&2; exit 1
fi
"$BT/aapt2" compile --dir "$G/android/res" -o "$A/res.zip"
LINK_EXTRA=""
if [ $SELF = 1 ]; then
  # its own app id and name, so it installs next to the PC-built app
  "$BT/aapt2" compile --dir "$G/android/res-oneclick" -o "$A/res-oneclick.zip"
  LINK_EXTRA="--rename-manifest-package com.killersheaven.hailtotheking.oneclick -R $A/res-oneclick.zip"
fi
# shellcheck disable=SC2086
"$BT/aapt2" link -o "$A/base.apk" -I "$AJAR" --manifest "$G/android/AndroidManifest.xml" \
  --min-sdk-version $MIN_API --target-sdk-version $API -A "$A/assets" "$A/res.zip" $LINK_EXTRA
# shellcheck disable=SC2086
python3 "$G/tools/apk_add.py" "$A/base.apk" "$A/unsigned.apk" "classes.dex=$A/dex/classes.dex" $LIBS
"$BT/zipalign" -f -p 4 "$A/unsigned.apk" "$A/aligned.apk"
KS=$TOOLS/android-signing.keystore      # your own signing key, made once and kept for updates
# Its password is never in this script: it comes from HTTK_ANDROID_STOREPASS or from a file in your home folder.
PASSFILE=${HTTK_ANDROID_PASSFILE:-$HOME/.killersheaven-signing/hail-to-the-king-password.txt}
if [ -z "${HTTK_ANDROID_STOREPASS:-}" ]; then
  if [ ! -s "$PASSFILE" ]; then
    if [ -f "$KS" ]; then
      echo "Set HTTK_ANDROID_STOREPASS to the password of $KS, or put it in $PASSFILE." >&2
      echo "A key made by an earlier version of this script has the password written in that version." >&2
      exit 1
    fi
    mkdir -p "$(dirname "$PASSFILE")"
    (umask 077; python3 -c 'import secrets; print(secrets.token_hex(16))' > "$PASSFILE")
    echo "Made a password for your signing key: $PASSFILE  (keep a copy, updates need it)"
  fi
  HTTK_ANDROID_STOREPASS=$(tr -d '\r\n' < "$PASSFILE")
fi
export HTTK_ANDROID_STOREPASS
[ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -alias httk -keyalg RSA -keysize 2048 -validity 10000 \
  -storepass:env HTTK_ANDROID_STOREPASS -keypass:env HTTK_ANDROID_STOREPASS -dname 'CN=Hail to the King PC build'
mkdir -p "$OUT"
"$BT/apksigner" sign --ks "$KS" --ks-pass env:HTTK_ANDROID_STOREPASS --key-pass env:HTTK_ANDROID_STOREPASS \
  --out "$OUT/$APK" "$A/aligned.apk"
rm -f "$OUT/$APK.idsig"
cp "$G/dist/README-android.txt" "$OUT/"
echo "Done: $OUT/$APK  (see README-android.txt there to install it)"
