#!/bin/sh
# Unreal Tournament on the Pinedra GPU core (the GL1 render device, games/UnrealTournament/PINEDRA.md), started by
# Pinedra Collection's daemon through pinedra/cores.d/boomer_shooter_collection.txt. The game data and settings are
# the hybrid set's (jfSW_UT), as its launcher sets them. WindyCityJess, 2026-12-08.
G=/media/fat/games/dnk/jfSW_UT
cd "$G/pinedra" || exit 1
export HOME="$G" XDG_CONFIG_HOME="$G/config" XDG_DATA_HOME="$G/config"
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
# the ARM at 1000 MHz while the game runs (the driver sets it back at the end; 1200 was not stable on the SS1)
export PND_CPU_MHZ=${PND_CPU_MHZ:-1000}
export SURREAL_MISTER_MODE=${SURREAL_MISTER_MODE:-640x480}
[ -f "$G/pinedra/env.sh" ] && . "$G/pinedra/env.sh"
exec nice -n -20 taskset 0x03 ./surrealengine ${SURREAL_ARGS:-} "$G" > /tmp/surrealengine_pinedra.log 2>&1
