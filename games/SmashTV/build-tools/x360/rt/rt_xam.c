// rt_xam.c: the Xbox 360's "xam" calls of the translated program: the signed-in player, the licence, system
// notifications, the network (there is none), the controller. One local player is signed in and the game is the
// full version; nothing of Xbox Live exists.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <stdlib.h>

#define ERROR_SUCCESS 0u
#define ERROR_NO_MORE_FILES 18u
#define ERROR_DEVICE_NOT_CONNECTED 0x48Fu
#define ERROR_NOT_FOUND 0x490u
#define ERROR_FUNCTION_FAILED 0x65Bu
#define ERROR_NO_SUCH_USER 0x525u

// an overlapped call is finished at once: result at +0, length at +4, the extended error at +0x18
static uint32_t finish(uint32_t overlapped, uint32_t result) {
    if (!overlapped) return result;
    W32(overlapped, result);
    W32(overlapped + 4, 0);
    W32(overlapped + 0x18, result);
    return 997;         // "pending": the caller then reads the overlapped block
}

static void XamUserGetSigninState(PPC* s) { RET(A(0) == 0 ? 1 : 0); }       // the first player, signed in locally
static void XamUserGetXUID(PPC* s) {
    if (A(0) != 0) { RET(ERROR_NO_SUCH_USER); return; }
    W64(A(2), 0xE000000000000001ull);
    RET(ERROR_SUCCESS);
}
static void XamUserGetName(PPC* s) {
    if (A(0) != 0) { RET(ERROR_NO_SUCH_USER); return; }
    const char* name = "Player";
    for (uint32_t i = 0; i <= 6 && i < A(2); i++) W8(A(1) + i, (uint64_t)name[i]);
    RET(ERROR_SUCCESS);
}
static void XamUserCheckPrivilege(PPC* s) { if (A(2)) W32(A(2), 0); RET(ERROR_SUCCESS); }
static void XamUserAreUsersFriends(PPC* s) { RET(ERROR_FUNCTION_FAILED); }
static void XamUserReadProfileSettings(PPC* s) {
    // (title, user, xuid count, xuids, setting count, settings, size*, buffer, overlapped): no profile: no settings
    uint32_t overlapped = M32((uint32_t)s->r[1] + 0x54 + 4);
    RET(finish(overlapped, ERROR_NOT_FOUND));
}
static void XamUserWriteProfileSettings(PPC* s) { RET(finish(A(4), ERROR_SUCCESS)); }
static void XamContentGetLicenseMask(PPC* s) {
    W32(A(0), 0xFFFFFFFFu);         // every licence bit: the full game
    RET(finish(A(1), ERROR_SUCCESS));
}
static void XamGetExecutionId(PPC* s) {
    static uint32_t block;
    if (!block) {
        block = rt_alloc_virtual(32, 16);
        W32(block + 0x0C, 0x584107E1u);     // the title
        W8(block + 0x10, 2);                // platform
        W8(block + 0x11, 1);                // executable type
    }
    W32(A(0), block);
    RET(0);
}
static void XamNotifyCreateListener(PPC* s) { RET(rt_new_plain_handle()); }
static void XNotifyGetNext(PPC* s) { RET(0); }                              // nothing to tell
static void XamEnumerate(PPC* s) { if (A(3)) W32(A(3), 0); RET(finish(A(4), ERROR_NO_MORE_FILES)); }
// The first controller. For now its buttons come from a script, RT_PAD="400:0010,420:0,700:1000,720:0": from that
// swap on, these buttons (the console's bits: 0001 up, 0002 down, 0004 left, 0008 right, 0010 Start, 0020 Back,
// 1000 A, 2000 B, 4000 X, 8000 Y).
extern unsigned rt_frames;
// A front end gives the controllers through rt_pad_hook(user, buttons, sticks[4]: left x, left y, right x, right y,
// up and right positive): 1 = filled in, 0 = use the script (the first controller only), -1 = no such controller.
int (*rt_pad_hook)(unsigned user, uint16_t* buttons, int16_t* sticks);
static void XamInputGetState(PPC* s) {
    static unsigned packet[4];
    static uint16_t last_buttons[4];
    static int16_t last_sticks[4][4];
    unsigned user = A(0);
    uint16_t buttons = 0;
    int16_t sticks[4] = {0, 0, 0, 0};
    int have = user < 4 && rt_pad_hook ? rt_pad_hook(user, &buttons, sticks) : 0;
    if (user > 3 || have < 0 || (!have && user != 0)) { RET(ERROR_DEVICE_NOT_CONNECTED); return; }
    if (!have) {
        const char* script = getenv("RT_PAD");
        for (const char* q = script; q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : "") {
            unsigned frame = 0, value = 0;
            if (sscanf(q, "%u:%x", &frame, &value) == 2 && rt_frames >= frame) buttons = (uint16_t)value;
        }
    }
    if (buttons != last_buttons[user] || memcmp(sticks, last_sticks[user], sizeof sticks)) {
        last_buttons[user] = buttons; memcpy(last_sticks[user], sticks, sizeof sticks); ++packet[user];
    }
    uint32_t p = A(2);
    memset(HOSTP(p), 0, 16);
    W32(p, packet[user]);
    W16(p + 4, buttons);
    for (int i = 0; i < 4; i++) W16(p + 8 + (uint32_t)i * 2, (uint16_t)sticks[i]);
    RET(ERROR_SUCCESS);
}
static void XamShowUI(PPC* s) { RET(ERROR_FUNCTION_FAILED); }
static void XamVoiceHeadsetPresent(PPC* s) { RET(0); }
static void fail(PPC* s) { RET(ERROR_FUNCTION_FAILED); }
static void zero(PPC* s) { RET(0); }
static void XamAllocFail(PPC* s) { RET(0x80004005u); }
static void net_fail(PPC* s) { RET(0xFFFFFFFFu); }
static void NetDll_WSAGetLastError(PPC* s) { RET(10050); }                 // the network is down
static void NetDll_XNetGetEthernetLinkStatus(PPC* s) { RET(0); }
static void NetDll_XNetGetTitleXnAddr(PPC* s) { memset(HOSTP(A(1)), 0, 36); RET(4); }   // XNET_GET_XNADDR_NONE

const ImportEntry rt_xam_imports[] = {
    {"XamUserGetSigninState", XamUserGetSigninState}, {"XamUserGetXUID", XamUserGetXUID}, {"XamUserGetName", XamUserGetName},
    {"XamUserCheckPrivilege", XamUserCheckPrivilege}, {"XamUserAreUsersFriends", XamUserAreUsersFriends},
    {"XamUserReadProfileSettings", XamUserReadProfileSettings}, {"XamUserWriteProfileSettings", XamUserWriteProfileSettings},
    {"XamContentGetLicenseMask", XamContentGetLicenseMask}, {"XamGetExecutionId", XamGetExecutionId},
    {"XamNotifyCreateListener", XamNotifyCreateListener}, {"XNotifyGetNext", XNotifyGetNext}, {"XamEnumerate", XamEnumerate},
    {"XamInputGetState", XamInputGetState},
    {"XamShowSigninUI", XamShowUI}, {"XamShowAchievementsUI", XamShowUI}, {"XamShowMarketplaceUI", XamShowUI},
    {"XamShowGamerCardUIForXUID", XamShowUI}, {"XamShowMessageBoxUIEx", XamShowUI},
    {"XamUserCreateAchievementEnumerator", fail}, {"XamUserCreateStatsEnumerator", fail},
    {"XamVoiceCreate", XamAllocFail}, {"XamVoiceHeadsetPresent", XamVoiceHeadsetPresent}, {"XamVoiceSubmitPacket", fail},
    {"XamVoiceClose", zero}, {"XamSessionCreateHandle", fail}, {"XamSessionRefObjByHandle", fail},
    {"XMsgInProcessCall", fail}, {"XMsgStartIORequest", fail}, {"XMsgCancelIORequest", zero},
    {"NetDll_WSAStartup", zero}, {"NetDll_WSACleanup", zero}, {"NetDll_XNetStartup", zero}, {"NetDll_XNetCleanup", zero},
    {"NetDll_socket", net_fail}, {"NetDll_closesocket", zero}, {"NetDll_ioctlsocket", net_fail}, {"NetDll_setsockopt", net_fail},
    {"NetDll_bind", net_fail}, {"NetDll_recv", net_fail}, {"NetDll_recvfrom", net_fail}, {"NetDll_sendto", net_fail},
    {"NetDll_WSAGetLastError", NetDll_WSAGetLastError}, {"NetDll_XNetGetEthernetLinkStatus", NetDll_XNetGetEthernetLinkStatus},
    {"NetDll_XNetGetTitleXnAddr", NetDll_XNetGetTitleXnAddr}, {"NetDll_XNetXnAddrToInAddr", fail},
    {"NetDll_XNetInAddrToXnAddr", fail}, {"NetDll_XNetUnregisterInAddr", zero}, {"NetDll_XNetGetConnectStatus", fail},
    {"NetDll_XNetQosListen", fail}, {"NetDll_XNetQosLookup", fail}, {"NetDll_XNetQosRelease", zero},
    {NULL, NULL}};
