# Turok: Dinosaur Hunter on the Turok core: the switches the launcher exports before every start.
# MISTER_HYBRID_PACE=1: the hybrid library logs the frame pacing every 300 frames.
# TUROK_SOFT_STATS=1: the software rasterizer logs triangles and pixels every 300 frames.
# TUROK_FPS: 0 = the core's field rate paces the frames (vsync); 30 = a timer at 30. TUROK_TICK_FPS: the
# game logic's rate (30, the N64's). TUROK_MISTER_MODE=320x200 for the 200-line mode; TUROK_MISTER_VSYNC=0
# to present without waiting for the field. TUROK_CAPTURE_FRAME=N + TUROK_CAPTURE_PATH=file.ppm: a
# screenshot of render frame N, then exit. TUROK_SOFT_LOG=1: every combiner compiled. TUROK_NOAUDIO=1: no sound.
export MISTER_HYBRID_PACE=1
export TUROK_SOFT_STATS=1
export TUROK_FPS=0
