#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
"${CC:-i686-w64-mingw32-gcc}" -std=c11 -Wall -Wextra -Werror -O2 -shared -static-libgcc \
    -o build/RERev.SteamThrottle.asi src/steam_throttle.c -lkernel32
cp build/RERev.SteamThrottle.asi build/RERev2.SteamThrottle.asi
printf '[SteamCallbacks]\n; Calls per second the main loop may make to SteamAPI_RunCallbacks. 0 = no limit.\nMaxPerSecond = 120\n; Milliseconds the main loop sleeps on a pass that skips the call. 0 = keep the game'\''s busy loop.\nIdleSleepMs = 2\n' > build/RERev.SteamThrottle.ini
cp build/RERev.SteamThrottle.ini build/RERev2.SteamThrottle.ini
