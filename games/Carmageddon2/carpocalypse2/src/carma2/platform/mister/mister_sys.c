/*
 * The MiSTer platform (mister.h): the game's system functions (PD*), after
 * platform/sdl3/sdl3.c with the C library in SDL3's place. The screen is always
 * BRender's glrend (mister_video.c); there is no software screen.
 * WindyCityJess, 2026-12-29.
 */
#define _GNU_SOURCE
#include "mister.h"

#include "../sdl3/sdl3_ssdx.h"

#include "drmem.h"
#include "errors.h"
#include "globvars.h"
#include "grafdata.h"
#include "graphics2.h"
#include "init.h"
#include "input.h"
#include "platform.h"
#include "utility.h"

#include "carpocalypse2_macros.h"

#include <brender/brender.h>

#include <dirent.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern const char* carpocalypse2_fix_path_case(const char* pPath);
extern br_error MiSTer_OpenScreen(br_pixelmap** screen);

int gDefault_spec_index;
int gDefault_data_index;
tGraf_spec gGraf_specs[2] = {
    { 8, 1, 0, 320, 200, 0, 0, "32X20X8", "320x200 init string", 320, 320, 200, 0 },
    { 8, 1, 0, 640, 480, 0, 0, "64X48X8", "640x480 init string", 640, 640, 480, 0 },
};
int gNbPixelBits;
void* gPDActionReplayBuffer;
int gPDActionReplayBufferSize;
static char gFatalErrorMessage[512];
static int gIsFatalError;
static int gExit_code;
static br_diaghandler gPD_error_handler;
int gGraf_spec_index;
char* gRenderer = "glrend";
int gUnknown_int_0074ca94;
int gUnknown_int_0074cf48;

static char gExtendedAsciiToNormalAscii[128] = {
    ' ', ' ',  ' ',  ' ', ' ',  ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',
    ' ', '\'', '\'', ' ', ' ',  ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',
    ' ', '~',  'c',  '$', '*',  'Y', '|', ' ', '"', 'c', 'a', '<', '-', '-', 'R', '-',
    'o', ' ',  '2',  '3', '\'', 'u', ' ', '.', ',', '1', 'o', '>', ' ', ' ', ' ', '{',
    'A', 'A',  'A',  'A', 'A',  'A', 'A', 'C', 'E', 'E', 'E', 'E', 'I', 'I', 'I', 'I',
    'D', '}',  'O',  'O', 'O',  'O', 'O', 'x', '0', 'U', 'U', 'U', 'U', 'Y', 'b', 'B',
    'a', 'a',  'a',  'a', 'a',  'a', 'a', 'C', 'e', 'e', 'e', 'e', 'i', 'i', 'i', 'i',
    'd', '}',  'o',  'o', 'o',  'o', 'o', '/', '0', 'u', 'u', 'u', 'u', 'y', 'b', 'y',
};

void PDReallyAllocateActionReplayBuffer(void) {
    gPDActionReplayBufferSize = 8000000;
    gPDActionReplayBuffer = malloc(gPDActionReplayBufferSize);
    if (gPDActionReplayBuffer == NULL) {
        gPDActionReplayBufferSize = 0;
    }
}

void PDDisposeActionReplayBuffer(void) {
}

void PDInitialiseSystem(void) {
    gBack_screen = NULL;
    gScreen = NULL;
}

void PDSetFileVariables(void) {
    gDir_separator = "/";
}

void PDBuildAppPath(char* pThe_path) {
    char dir[240];

    if (getcwd(dir, sizeof(dir)) == NULL) {
        strcpy(dir, ".");
    }
    snprintf(pThe_path, 256, "%s/", dir);
    dr_dprintf("Application path '%s'", pThe_path);
}

C2_NORETURN void PDShutdownSystem(void) {
    static int been_here;

    gBack_screen = NULL;
    if (been_here) {
        exit(127);
    }
    been_here = 1;
    dr_dprintf("PDShutdownSystem()");
    SSDXStop();
    SSDXRelease();
    if (gIsFatalError) {
        fprintf(stderr, "mister: Carmageddon fatal error: %s\n", gFatalErrorMessage);
    }
    MiSTer_AudioShutdown();
    MiSTer_VideoShutdown();
    dr_dprintf("End of PDShutdownSystem()");
    CloseDiagnostics();
    exit(gExit_code);
}

void PDFatalError(const char* pThe_str) {
    dr_dprintf("FATAL ERROR: %s", pThe_str);
    if (pThe_str == NULL) {
        pThe_str = "NULL str1";
    }
    gIsFatalError = 1;
    snprintf(gFatalErrorMessage, sizeof(gFatalErrorMessage), "%s", pThe_str);
    gExit_code = 700;
    if (gBr_initialized) {
        DRBrEnd();
    }
    PDShutdownSystem();
}

void PDNonFatalError(const char* pThe_str) {
    dr_dprintf("*** ERROR...");
    dr_dprintf(pThe_str);
}

int PDIsWindowInactive(void) {
    return 0;
}

char PDConvertToASCIILessThan128(char pChar) {
    if ((unsigned char)pChar > 0x7f) {
        return gExtendedAsciiToNormalAscii[(unsigned char)pChar - 128];
    }
    return pChar;
}

void PDLockRealBackScreen(void) {
}

void PDUnlockRealBackScreen(void) {
}

int PDCheckDriveExists2(const char* pThe_path, const char* pFile_name, tU32 pMin_size) {
    char the_path[256];
    struct stat st;

    if (pFile_name != NULL) {
        PathCat(the_path, pThe_path, pFile_name);
    } else {
        strcpy(the_path, pThe_path);
    }
    if (the_path[0] && the_path[1] == ':' && the_path[2] == '\0') {
        strcat(the_path, gDir_separator);
    }
    if (stat(carpocalypse2_fix_path_case(the_path), &st) != 0) {
        return 0;
    }
    return S_ISREG(st.st_mode) && (tU32)st.st_size >= pMin_size;
}

int PDReadSourceLocation(tPath_name pPath) {
    (void)pPath;
    return 0;
}

int PDGetRegisterSourceLocation(char* buffer, int* buffer_size) {
    (void)buffer;
    (void)buffer_size;
    return 0;
}

int PDDoWeLeadAnAustereExistance(void) {
    return 0;
}

void PDSetPaletteEntries(br_pixelmap* pPalette, int pFirst_colour, int pCount) {
    br_colour entries[256];
    tU32* pixels = pPalette->pixels;
    int i;

    /* glrend converts 8-bit textures with the device's palette when they are drawn */
    if (pCount > 256) {
        pCount = 256;
    }
    for (i = 0; i < pCount; i++) {
        tU32 c = pixels[pFirst_colour + i];
        entries[i] = BR_COLOUR_RGB(c >> 16, c >> 8, c);
    }
    BrPixelmapPaletteEntrySetMany(gScreen, pFirst_colour, pCount, entries);
}

void PDSetPalette(br_pixelmap* pixelmap) {
    BrPixelmapPaletteSet(gScreen, pixelmap);
}

void PDSaveOriginalPalette(void) {
}

void PDRevertPalette(void) {
}

int PDServiceSystem(tU32 pTime_since_last_call) {
    (void)pTime_since_last_call;
    MiSTer_PumpEvents();
    MiSTer_CheckQuit();
    return 0;
}

void carpocalypse2_PresentFrame(void) {
    MiSTer_PumpEvents();
    if (gScreen != NULL && gBack_screen != NULL) {
        BrPixelmapDoubleBuffer(gScreen, gBack_screen);
    } else {
        MiSTer_SleepUs(16000);
    }
}

void PDScreenBufferSwap(int pRendering_area_only) {
    (void)pRendering_area_only;
    MiSTer_PumpEvents();
    MiSTer_CheckQuit();
    BrPixelmapDoubleBuffer(gScreen, gBack_screen);
}

void carpocalypse2_LoadingScreenHold(int pMilliseconds) {
    uint32_t start = MiSTer_Millis();

    while (MiSTer_Millis() - start < (uint32_t)pMilliseconds && !MiSTer_QuitRequested()) {
        carpocalypse2_PresentFrame();
        MiSTer_SleepUs(16000);
    }
}

void PDInitTimer(void) {
}

tU32 PDGetTotalTime(void) {
    return MiSTer_Millis();
}

int PDGetMicroseconds(void) {
    return (int)(tU32)MiSTer_Micros();
}

void PDEnterDebugger(const char* pStr) {
    dr_dprintf("PDEnterDebugger(): %s", pStr);
}

int PDFileUnlock(const char* pThe_path) {
    struct stat s;

    if (stat(pThe_path, &s) != 0) {
        return 1;
    }
    if (chmod(pThe_path, s.st_mode | S_IWUSR | S_IRGRP) != 0) {
        return 1;
    }
    return 0;
}

/* a folder's entries in name order (any case), `want` choosing among them; the caller frees each and the list */
static int list_dir(const char* dir, int (*want)(const char* name), char*** out) {
    struct dirent** entries;
    char** names;
    int n, i, count = 0;

    *out = NULL;
    n = scandir(dir, &entries, NULL, alphasort);
    if (n < 0) {
        return 0;
    }
    names = malloc(sizeof(*names) * (n > 0 ? n : 1));
    for (i = 0; i < n; i++) {
        const char* name = entries[i]->d_name;

        if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0 && (want == NULL || want(name))) {
            names[count++] = strdup(name);
        }
        free(entries[i]);
    }
    free(entries);
    *out = names;
    return count;
}

static void free_list(char** names, int count) {
    int i;

    for (i = 0; i < count; i++) {
        free(names[i]);
    }
    free(names);
}

/* "*.*" */
static int has_dot(const char* name) {
    return strchr(name, '.') != NULL;
}

/* "*.???" */
static int has_ext3(const char* name) {
    size_t l = strlen(name);

    return l >= 4 && name[l - 4] == '.';
}

static const char* resolve_dir(const char* pThe_path) {
    static char resolved[256];

    snprintf(resolved, sizeof(resolved), "%s", carpocalypse2_fix_path_case(pThe_path));
    return resolved;
}

int PDEnumPath(const char* path, tEnumPathCallback pCallback, void* data) {
    char dir[256];
    char** files;
    int count, i, callback_res = 0;

    snprintf(dir, sizeof(dir), "%s", carpocalypse2_fix_path_case(path));
    count = list_dir(dir, has_dot, &files);
    for (i = 0; i < count; i++) {
        tPath_name found_path;
        struct stat st;
        size_t l = strlen(files[i]);

        if (l >= 4 && strcasecmp(files[i] + l - 4, ".lnk") == 0) {
            continue;
        }
        PathCat(found_path, dir, files[i]);
        if (stat(found_path, &st) != 0 || !S_ISREG(st.st_mode)) {
            continue;
        }
        callback_res = pCallback(found_path, data);
        if (callback_res != 0) {
            break;
        }
    }
    free_list(files, count);
    return callback_res;
}

int PDmkdir(const char* path) {
    return mkdir(path, S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH);
}

void MAMSUnlock(void** pPtr) {
    void* mem = *pPtr;

    if (mem == NULL) {
        FatalError(kFatalError_OOM_S, "NULL POINTER BEING FREED");
    }
    free(mem);
    *pPtr = NULL;
}

void MAMSLock(void** pPtr) {
    (void)pPtr;
}

void PDForEveryFileRecurse(const char* pThe_path, tPDForEveryFileRecurse_cbfn pAction_routine) {
    char dir[256];
    char** files;
    int count, i;

    snprintf(dir, sizeof(dir), "%s", resolve_dir(pThe_path));
    count = list_dir(dir, NULL, &files);
    for (i = 0; i < count; i++) {
        tPath_name found_path;
        struct stat st;

        PathCat(found_path, dir, files[i]);
        if (stat(found_path, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            PDForEveryFileRecurse(found_path, pAction_routine);
        } else {
            pAction_routine(found_path);
        }
    }
    free_list(files, count);
}

void PDForEveryFile(const char* pThe_path, tPDForEveryFile_cbfn pAction_routine) {
    char dir[256];
    char** files;
    int count, i;

    snprintf(dir, sizeof(dir), "%s", resolve_dir(pThe_path));
    count = list_dir(dir, has_ext3, &files);
    for (i = 0; i < count; i++) {
        tPath_name found_path;

        PathCat(found_path, dir, files[i]);
        pAction_routine(found_path);
    }
    free_list(files, count);
}

void PDGetCurrentDate(char* pTimeStr) {
    time_t now = time(NULL);
    struct tm tm;

    localtime_r(&now, &tm);
    snprintf(pTimeStr, 30, "%d-%d-%d", tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900);
}

void PDGetCurrentTime(char* pTimeStr) {
    time_t now = time(NULL);
    struct tm tm;

    localtime_r(&now, &tm);
    snprintf(pTimeStr, 30, "%d:%d", tm.tm_hour, tm.tm_min);
}

static void OnWarnCallback(char* text) {
    dr_dprintf("*******************************************************************************");
    dr_dprintf("BRender WARNING: '%s'", text);
    dr_dprintf("*******************************************************************************");
}

static void OnErrorCallback(char* text) {
    dr_dprintf("*******************************************************************************");
    dr_dprintf("BRender FAILURE: '%s'", text);
    dr_dprintf("*******************************************************************************");
    gIsFatalError = 1;
    snprintf(gFatalErrorMessage, sizeof(gFatalErrorMessage), "BRender error detected: %s", text != NULL ? text : "NULL str2");
    gExit_code = 700;
    if (gBack_screen != NULL && gBack_screen->pixels != NULL) {
        PossibleUnlock(1);
    }
    if (gBr_initialized) {
        DRBrEnd();
    }
    PDShutdownSystem();
}

void PDInstallErrorHandlers(void) {
    gPD_error_handler.identifier = "LlantisilioBlahBlahBlahOgOgOch";
    gPD_error_handler.warning = OnWarnCallback;
    gPD_error_handler.failure = OnErrorCallback;
    BrDiagHandlerSet(&gPD_error_handler);
}

int PDInitScreenVars(int pArgc, const char** pArgv) {
    (void)pArgc;
    (void)pArgv;
    /* the hardware edition: 640x480 (graf spec 1) */
    gGraf_spec_index = 1;
    gGraf_data_index = gDefault_data_index;
    return 1;
}

void PDInitScreen(void) {
}

void PDAllocateScreenAndBack(void) {
    br_error r;

    dr_dprintf("PDAllocateScreenAndBack() - START...");
    SSDXStart(gHWnd, 0, 1, SSDX_InitDirectSound);

    gNbPixelBits = 16;
    r = MiSTer_OpenScreen(&gScreen);
    dr_dprintf("BrDevBeginVar('%s') -> %d", gRenderer, (int)r);
    if (r != 0 || gScreen == NULL) {
        BrFailure("Unable to allocate Main Front Screen");
    }

    /* as platform/sdl3 sets them for its hardware drivers: the retail game's 3dfx path */
    gLock_often = 1;
    gShadow_workaround = 1;
    gEnable_texture_interpolation = 1;
    gEnable_texture_antialiasing = 1;
    gTexture_power_of_2 = 1;
    gUnknown_int_0074ca94 = 8;
    gUnknown_int_0074cf48 = 256;
    gAdapt_sky_model_for_cockpit = 1;
    gNo_fog = 1;
    gRenderer_fixup_basename = "VOODOO";
    gRenderer_fixup_extension = ".TXT";
    gNo_render_indent = 1;
    gNo_2d_effects = 1;
    gEnable_perspective_maps = 1;
    gNoTransients = 1;
    gDevious_2d = 1;

    gScreen->origin_x = 0;
    gScreen->origin_y = 0;
    gBack_screen = BrPixelmapMatch(gScreen, BR_PMMATCH_OFFSCREEN);
    if (gBack_screen == NULL) {
        BrFailure("Unable to allocate Back Screen");
    }
    gPixelFlags = kPixelFlags_unknown_0x4 | (gNbPixelBits == 16 ? kPixelFlags_16bbp : 0);
    /* (the game itself never uses the second back screen platform/sdl3 makes: none here, the fixed-function glrend
     * has the window's back buffer and nothing else to draw into) */
    gDouble_back_screen = NULL;
    gHas_double_back_screen = 0;

    if (gBack_screen->pixels != NULL) {
        /* the CPU overlay of the back buffer: glrend's key colour where nothing is */
    }
    BrPixelmapDoubleBuffer(gScreen, gBack_screen);
    dr_dprintf("PDAllocateScreenAndBack() - END.");
}

void PDExtractFilename(char* pDest, const char* pPath) {
    tPath_name buffer;

    /* as platform/sdl3: the path as it is */
    snprintf(buffer, sizeof(buffer), "%s", pPath);
    snprintf(pDest, 256, "%s", buffer);
}

void PDExtractDirectory(char* pDest, const char* pPath) {
    tPath_name buffer;

    snprintf(buffer, sizeof(buffer), "%s", pPath);
    dirname(buffer);
    snprintf(pDest, 256, "%s", buffer);
}

void PDPageInProcessMemory(void) {
}

void PDFileDelete(const char* pPath, int pIgnore_read_only) {
    if (pIgnore_read_only) {
        struct stat s;

        if (stat(pPath, &s) == 0 && !(s.st_mode & S_IWUSR)) {
            chmod(pPath, s.st_mode | S_IWUSR);
        }
    }
    remove(pPath);
}

int PDmemicmp(const char* str1, const char* str2, size_t count) {
    return memcmp(str1, str2, count);
}
