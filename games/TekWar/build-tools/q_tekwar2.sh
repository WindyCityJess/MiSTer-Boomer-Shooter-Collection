. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
S=$SCRATCH
export PATH=~/ionfury/bin:$PATH
T=~/ionfury/tier2/jftekwar
cp "$S/tier2/tekwar/CMakeLists.txt" $T/; cp "$S/tier2/tekwar/mister_port.c" $T/src/
cmake --build $T/build -j"$(nproc)" > $T/build.log 2>&1; echo "build exit $?"; grep -n "undefined reference\|error" $T/build.log | head -10; ls -la $T/build/jftekwar 2>/dev/null && cp $T/build/jftekwar "$S/tier2/tekwar/jftekwar" && file $T/build/jftekwar | cut -c1-100
