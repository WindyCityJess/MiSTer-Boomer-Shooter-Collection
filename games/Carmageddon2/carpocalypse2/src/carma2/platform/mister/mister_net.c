/*
 * The MiSTer platform (mister.h): no network. The game's network menus find no
 * games and cannot host one. WindyCityJess, 2026-12-29.
 */
#include "mister.h"

#include "errors.h"
#include "globvrpb.h"
#include "network.h"
#include "platform.h"

#include <string.h>

int gMsg_header_strlen;
/* common/win95net.c hands out its address */
char gLocal_address[16];

void PDNetObtainSystemUserName(char* pName, int pMax_length) {
    strncpy(pName, "MiSTer", pMax_length - 1);
    pName[pMax_length - 1] = '\0';
}

int PDNetInitialise(void) {
    dr_dprintf("PDNetInitialise(): no network on the MiSTer platform");
    return -1;
}

int PDNetShutdown(void) {
    return 0;
}

int PDNetJoinGame(tNet_game_details* pGame_details, const char* pName) {
    (void)pGame_details;
    (void)pName;
    return -1;
}

void PDNetHostFinishGame(void) {
}

void PDNetLeaveGame(void) {
}

tU32 PDNetExtractGameID(tNet_game_details* pDetails) {
    return pDetails->host_ID;
}

tPlayer_ID PDNetExtractPlayerID(tNet_game_details* pDetails) {
    (void)pDetails;
    return gLocal_net_ID;
}

int PDNetGetNextJoinGame(tNet_game_details* pGame, int pIndex) {
    (void)pGame;
    (void)pIndex;
    return 0;
}

int PDNetGetHeaderSize(void) {
    return 0;
}

tNet_message* PDNetGetNextMessage(tNet_game_details* pDetails, void** pSender_address) {
    (void)pDetails;
    (void)pSender_address;
    return NULL;
}

int PDNetSendMessageToAddress(tNet_game_details* pDetails, tNet_message* pMessage, void* pAddress) {
    (void)pDetails;
    (void)pMessage;
    (void)pAddress;
    return 1;
}

void PDNetStartProducingJoinList(void) {
}

void PDNetEndJoinList(void) {
}
