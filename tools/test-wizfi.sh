#!/usr/bin/env bash
# Run after make sdk. MIT licence (see LICENSE).
set -eu
cd "$(dirname "$0")/.."
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH
cl65 -t sim65c02 -O -I build/sdk/include -I sdk/lib -o build/test-wizfi tests/wizfi.c sdk/lib/net/vrhttp.c
sim65 build/test-wizfi

# Reserve X16 bank registers $00/$01. Otherwise sim65 puts its C stack
# pointer at $00 and SerIrq corrupts it when it maps the receive bank.
sed 's/start = \$0000, size = \$0100/start = $0002, size = $00fe/' "$CC65_HOME/cfg/sim65c02.cfg" > build/flow.cfg
grep -q 'start = \$0002' build/flow.cfg
cl65 -t sim65c02 -C build/flow.cfg -O -I sdk/lib -o build/test-flow tests/wizfi_flow.c sdk/lib/vrser.s sdk/lib/vrserc.s
sim65 -x 250000000 build/test-flow
