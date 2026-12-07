# Performance

Target: 59.6 frames a second with 0% frames shown twice at 640x200 (15 kHz), without trading picture quality.
Witchaven and TekWar reach it. Ion Fury measured 52.6 fps before the render thread and PGO build. Electric
Highways went from 7.7 to 32 fps and is still CPU-bound in its scripts. Rise of the Triad measured 8 fps on
11/24 (before later fixes; to be measured again). Turok's software rasterizer does the title screen's 270,000
shaded pixels in 160 ms (6 fps): the pixel path is the whole frame, and specialised combiner loops and
span-wise interpolation are the next step. An LTO build of the EDuke32 engine is prepared but not installed,
pending an A/B test. The table of every report is in `tools/MiSTer_Tools/tools/perf/PERF.md`.

---

Part of the [MiSTer Boomer Shooter Collection](../README.md). This project was developed with the assistance of AI.
