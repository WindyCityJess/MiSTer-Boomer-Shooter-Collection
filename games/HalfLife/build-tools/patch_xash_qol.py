"""Half-Life (Xash3D) on the MiSTer, the collection's house layout (QOL.txt; WindyCityJess, written with AI
assistance, 2026-12-14):
  - L4 quick save, R4 quick load: the paddles press F6 and F7, the engine's own "savequick" and "loadquick" keys,
    read every frame from MiSTer_WaitFrame(). Danik's hybrid library in this tree has no MH_ReadPaddles, so the
    8BitDo's event device is read here, as the collection's library does (D-input: BTN_Z is L4, BTN_C R4).
  - R3 centers the view ("centerview"; the flashlight stays on Y, where Danik's layout also has it).
The pad layout number goes to 3, so a config written with layout 2 gets the pad's new defaults once (the player's
own pad bindings after that are kept, as Key_MiSTerPadLayout does).
Idempotent. usage: patch_xash_qol.py <Xash3D_MiSTer tree, e.g. ~/xash3d-mister>"""
import os, sys
root = os.path.join(sys.argv[1], 'xash3d', 'engine')

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new in pairs:
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

PADDLES = r'''// L4 quick save, R4 quick load (the house layout, 2026-12-14): the paddles press the engine's F6 / F7 keys
// ("savequick" / "loadquick"), read once a frame. Danik's hybrid library here has no MH_ReadPaddles: the 8BitDo's
// event device is read directly (D-input: BTN_Z is L4, BTN_C R4), as the collection's library does.
void Key_Event(int key, int down);
static void MiSTer_ReadPaddles(int *l4, int *r4)
{
    static int fd = -1;
    static unsigned tries;
    unsigned long keys[KEY_MAX / (8 * sizeof(long)) + 1];
    *l4 = *r4 = 0;
    if (fd < 0 && (tries++ % 300) == 0) {   // look for the pad now and then (it may be plugged in later)
        for (int i = 0; i < 16 && fd < 0; i++) {
            char name[32];
            struct input_id id;
            snprintf(name, sizeof name, "/dev/input/event%d", i);
            int f = open(name, O_RDONLY | O_NONBLOCK);
            if (f < 0)
                continue;
            if (ioctl(f, EVIOCGID, &id) == 0 && id.vendor == 0x2dc8)
                fd = f;
            else
                close(f);
        }
    }
    if (fd < 0)
        return;
    memset(keys, 0, sizeof keys);
    if (ioctl(fd, EVIOCGKEY(sizeof keys), keys) < 0) {
        close(fd);
        fd = -1;
        return;
    }
    *l4 = (keys[BTN_Z / (8 * sizeof(long))] >> (BTN_Z % (8 * sizeof(long)))) & 1;
    *r4 = (keys[BTN_C / (8 * sizeof(long))] >> (BTN_C % (8 * sizeof(long)))) & 1;
}

static void MiSTer_Paddles(void)
{
    static int l4Was, r4Was;
    int l4 = 0, r4 = 0;
    MiSTer_ReadPaddles(&l4, &r4);
    if (l4 != l4Was)
        Key_Event(K_F6, l4);
    if (r4 != r4Was)
        Key_Event(K_F7, r4);
    l4Was = l4;
    r4Was = r4;
}

unsigned MiSTer_WaitFrame(void)
{
    if (MH_IsOpen())
        MiSTer_Paddles();
'''

edit('client/input/in_keys.c', [
    ('{ "STICK2",         K_RSTICK,              "impulse 100"     }, // flashlight',
     '{ "STICK2",         K_RSTICK,              "centerview"      }, // MiSTer: R3 centers the view (the flashlight is on Y)'),
    ('#define MISTER_PAD_LAYOUT 2 // 2: d-pad weapons and spray, stick clicks walk and flashlight (2026-10-14)',
     '#define MISTER_PAD_LAYOUT 3 // 2: d-pad weapons and spray, stick clicks walk and flashlight (2026-10-14); 3: R3 centers the view (2026-12-14)'),
])
edit('platform/mister/mister_port.c', [
    ('unsigned MiSTer_WaitFrame(void)\n{\n', PADDLES),
    ('#include "mister_port.h"\n',
     '#include "mister_port.h"\n#include "keydefs.h"   // K_F6, K_F7 (the paddles)\n#include <fcntl.h>\n#include <linux/input.h>\n#include <sys/ioctl.h>\n'),
])
