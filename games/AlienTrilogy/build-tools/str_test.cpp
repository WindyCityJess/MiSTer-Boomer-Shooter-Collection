// str_test.cpp: the movie decoder (ExplorerStr.h) before and after patch_linux.py's edit 34, on the game's own films:
// every frame of every .STR given must come out the same, pixel for pixel. Also prints the time each took.
// Built and run by str_test.sh (PC). WindyCityJess 2026-12-22. Developed with the assistance of AI.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
namespace before {
#include "str_before/ExplorerStr.h"
}
namespace after {
#include "str_after/ExplorerStr.h"
}

int main(int argc, char** argv) {
    unsigned long frames = 0, different = 0;
    double tb = 0, ta = 0;
    for (int i = 1; i < argc; ++i) {
        before::ExplorerStr b; after::ExplorerStr a;
        if (!b.load(argv[i]) || !a.load(argv[i])) { std::printf("%s: not loaded\n", argv[i]); return 2; }
        if (b.frameCount() != a.frameCount() || b.audio != a.audio) { std::printf("%s: frame count or sound differ\n", argv[i]); return 1; }
        std::vector<unsigned> pb, pa;
        unsigned bad = 0;
        for (unsigned f = 0; f < b.frameCount(); ++f) {
            const auto t0 = std::chrono::steady_clock::now();
            const bool okb = b.decode(f, pb);
            const auto t1 = std::chrono::steady_clock::now();
            const bool oka = a.decode(f, pa);
            const auto t2 = std::chrono::steady_clock::now();
            tb += std::chrono::duration<double>(t1 - t0).count(); ta += std::chrono::duration<double>(t2 - t1).count();
            if (okb != oka || (okb && pb != pa)) ++bad;
        }
        std::printf("%s: %u frames %ux%u, %u differ\n", std::filesystem::path(argv[i]).filename().string().c_str(), b.frameCount(), b.width, b.height, bad);
        frames += b.frameCount(); different += bad;
    }
    std::printf("%lu frames, %lu differ; decoding took %.2f s before, %.2f s after (%.2fx)\n", frames, different, tb, ta, ta > 0 ? tb / ta : 0.);
    return different ? 1 : 0;
}
