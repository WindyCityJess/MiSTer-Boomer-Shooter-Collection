// rt_video.c: the Xbox 360's video, sound, input and "xam" (system user interface) calls of the translated
// program. So far: only what start-up needs to be told about the console (language, region, video mode).
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"

static void XGetLanguage(PPC* s) { RET(1); }                 // English
static void XGetGameRegion(PPC* s) { RET(0x00FF); }          // North America, all
static void fill_video_mode(uint32_t p) {
    memset(HOSTP(p), 0, 48);
    W32(p, 1280); W32(p + 4, 720);      // display width and height
    W32(p + 8, 0);                      // not interlaced
    W32(p + 12, 1);                     // widescreen
    W32(p + 16, 1);                     // high definition
    W32(p + 20, 0x42700000);            // 60.0 Hz
    W32(p + 24, 1);                     // NTSC-M
}
static void XGetVideoMode(PPC* s) { fill_video_mode(A(0)); }
static void VdQueryVideoMode(PPC* s) { fill_video_mode(A(0)); }
static void VdQueryVideoFlags(PPC* s) { RET(3); }            // widescreen, high definition

const ImportEntry rt_video_imports[] = {
    {"XGetLanguage", XGetLanguage}, {"XGetGameRegion", XGetGameRegion}, {"XGetVideoMode", XGetVideoMode},
    {"VdQueryVideoMode", VdQueryVideoMode}, {"VdQueryVideoFlags", VdQueryVideoFlags},
    {NULL, NULL}};
