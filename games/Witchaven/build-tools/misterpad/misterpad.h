// MiSTer (2026-11-19): the Game Controller Setup menu shared by the jfbuild ports (TekWar,
// Witchaven, Witchaven II, Corridor 8, Skilander), after EDuke32's: Use Controller, the two
// sensitivities, Inverted Aiming, Button Assignment, Advanced (Weighted Aiming, View
// Centering, Aim Assist, Edit Analog Inputs). The engine layer (sdlayer2.c) feeds it the pad
// and takes the pad the game sees from it, so every game gets the same behaviour without
// code of its own. Opened with Select + Start together, or by the game (misterpad_open()).
// Settings in misterpad.cfg of the game's folder.
#ifndef MISTERPAD_H
#define MISTERPAD_H

#define MISTERPAD_NUMBUTTONS 10   // A B X Y L R Select Start L3 R3 (physical)
#define MISTERPAD_NUMACTIONS 8    // the core's J1 actions the game reads (joyb bits)
#define MISTERPAD_NUMAXES 6       // Left Stick X/Y, Right Stick X/Y, L2, R2

// the names of the game's 8 actions (NULL keeps the core's: Fire, Open, Jump, ...), in
// the order of the core's J1 list = the SDL joystick's buttons 0..7
void misterpad_setactions(const char *const names[MISTERPAD_NUMACTIONS]);
// at input init: loads misterpad.cfg from the current folder
void misterpad_init(void);
// the raw pad: SDL joystick axis 0..3 (-32768..32767); the buttons as the SDL joystick's
// bit mask (bit i = core button i, 28/29 = Menu OK/Back); the hat
void misterpad_rawaxis(int axis, int value);
int misterpad_rawaxisvalue(int axis);
void misterpad_rawbuttons(unsigned int buttons);
void misterpad_rawhat(int hat);
// every update: the game's 8 action bits from the physical buttons through the
// assignment (0 while Use Controller is No or the menu is open)
unsigned int misterpad_actions(void);
// the 4 axes the game reads (strafe, move, turn, look; 0 while off or the menu is open)
void misterpad_axes(int out[4]);
// the view of the last frame (drawrooms), for view centering and aim assist
void misterpad_view(int x, int y, int ang, int horiz);
// the menu: open from the game, whether it is open, and its drawing into the 8-bit
// frame (w x h, row pitch) just before the frame is shown
void misterpad_open(void);
int misterpad_menuopen(void);
void misterpad_draw(unsigned char *frame, int pitch, int w, int h);
// the hat (d-pad) bits while the menu is open must not reach the game either
int misterpad_blockdpad(void);

#endif
