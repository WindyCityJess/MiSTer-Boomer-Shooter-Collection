S=/mnt/c/Users/Jess/AppData/Local/Temp/claude/d3c88340bd34ded3/877f9e48-85c9-4030-aad6-fabad4d7e72d/scratchpad
export PATH=~/ionfury/bin:$PATH
T=~/ionfury/tier2/jftekwar
cp "$S/tier2/tekwar/CMakeLists.txt" $T/; cp "$S/tier2/tekwar/mister_port.c" $T/src/
cmake --build $T/build -j"$(nproc)" > $T/build.log 2>&1; echo "build exit $?"; grep -n "undefined reference\|error" $T/build.log | head -10; ls -la $T/build/jftekwar 2>/dev/null && cp $T/build/jftekwar "$S/tier2/tekwar/jftekwar" && file $T/build/jftekwar | cut -c1-100
