#!/usr/bin/env bash
# Build beside the normal SDK and apps. Use a separate output per app.
set -eu
cd "$(dirname "$0")/.."
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH
make api
WIZFI360=1 bash tools/mksdk.sh build/sdk-wizfi
if [ "$#" = 0 ]; then
    set -- about term gopher irc ftp web gemini update shop maps ask claude radio
fi
for app in "$@"; do
    out="$PWD/build/wizfi/$app"
    mkdir -p "$out"
    make -B -C "apps/$app" SDK="$PWD/build/sdk-wizfi" OUT="$out"
done
