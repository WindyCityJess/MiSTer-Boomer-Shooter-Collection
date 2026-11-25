"""MiSTer hybrid library: rumble for 8BitDo pads in D-input mode.

In D-input mode (the Pro 2 as 2dc8:6006) Linux's generic HID driver gives the
pad no force feedback, so MH_Rumble() had nothing to write to. The pad's HID
report descriptor declares an output report 5 of four bytes 0..100 (left
motor, right motor, left trigger, right trigger; the usage page of physical
interface devices), which SDL 3's 8BitDo driver uses for rumble. The library
now opens the pad's hidraw device when its event device has no force feedback
and its vendor is 8BitDo, and MH_Rumble() writes that report to it. Nothing
else is sent to the pad: SDL's "enhanced report" handshake would change the
input reports to a format the kernel driver does not know, and the pad would
go dead for Main_MiSTer.
usage: patch_hidrumble.py <EDuke32_MiSTer>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'hybrid/hps/mister_triggers.c')
s = open(p, encoding='utf-8').read()

def rep(old, new, what):
    global s
    if new in s:
        return
    assert s.count(old) == 1, f'{what}: {s.count(old)}'
    s = s.replace(old, new)

rep('''    int rumbles; // it can, and was opened for writing
''', '''    int rumbles; // it can, and was opened for writing
    int hid;     // an 8BitDo pad in D-input mode (no force feedback from the
                 // kernel): its hidraw device, rumbled with its output report 5
''', 'struct')

rep('''        for (i = 0; i < MAX_PADS; i++) {
            pads[i].fd = -1;
        }
        pads_ready = 1;
''', '''        for (i = 0; i < MAX_PADS; i++) {
            pads[i].fd = -1;
            pads[i].hid = -1;
        }
        pads_ready = 1;
''', 'init')

rep('''static void scan(void) {
''', '''// The hidraw device of the pad behind /dev/input/<event>, for writing: the
// HID device's folder in sysfs lists it (/sys/class/input/<event>/device/
// device/hidraw/hidrawN). -1 when there is none or it cannot be opened.
static int open_hidraw(const char* event) {
    char path[320];
    DIR* dir;
    struct dirent* e;
    int fd = -1;

    snprintf(path, sizeof path, "/sys/class/input/%s/device/device/hidraw", event);
    dir = opendir(path);
    while (dir != NULL && fd < 0 && (e = readdir(dir)) != NULL) {
        if (strncmp(e->d_name, "hidraw", 6) != 0) {
            continue;
        }
        snprintf(path, sizeof path, "/dev/%s", e->d_name);
        fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    }
    if (dir != NULL) {
        closedir(dir);
    }
    return fd;
}

// 8BitDo's rumble report in D-input mode: id 5, then left and right motor and
// left and right trigger, 0..100 each
static void hid_rumble(pad* p, int strong, int weak) {
    unsigned char report[5] = { 5, 0, 0, 0, 0 };

    report[1] = (unsigned char)(strong * 100 / 255);
    report[2] = (unsigned char)(weak * 100 / 255);
    if (write(p->hid, report, sizeof report) < 0 && errno == ENODEV) {
        close(p->hid);
        p->hid = -1;
        p->rumbles = 0;
    }
}

static void hid_close(pad* p) {
    if (p->hid >= 0) {
        hid_rumble(p, 0, 0);
        if (p->hid >= 0) {
            close(p->hid);
        }
        p->hid = -1;
    }
}

static void scan(void) {
''', 'helpers')

rep('''        {
            struct input_id id;

            pads[free_slot].vendor = ioctl(fd, EVIOCGID, &id) < 0 ? 0 : id.vendor;
        }
''', '''        {
            struct input_id id;

            pads[free_slot].vendor = ioctl(fd, EVIOCGID, &id) < 0 ? 0 : id.vendor;
        }
        // an 8BitDo pad in D-input mode: rumble through its HID report instead
        pads[free_slot].hid = -1;
        if (!pads[free_slot].rumbles && pads[free_slot].vendor == 0x2dc8) {
            pads[free_slot].hid = open_hidraw(e->d_name);
            pads[free_slot].rumbles = pads[free_slot].hid >= 0;
        }
''', 'scan')

rep('''    for (i = 0; i < MAX_PADS; i++) {
        if (pads[i].fd >= 0 && !pads[i].seen) {
            close(pads[i].fd);
            pads[i].fd = -1;
        }
    }
''', '''    for (i = 0; i < MAX_PADS; i++) {
        if (pads[i].fd >= 0 && !pads[i].seen) {
            close(pads[i].fd);
            pads[i].fd = -1;
            hid_close(&pads[i]);
        }
    }
''', 'unplug')

rep('''        if (p->fd < 0 || !p->rumbles) {
            continue;
        }
        any = 1;
        memset(&ev, 0, sizeof ev);
        ev.type = EV_FF;
''', '''        if (p->fd < 0 || !p->rumbles) {
            continue;
        }
        any = 1;
        if (p->hid >= 0) {
            hid_rumble(p, strong, weak);
            continue;
        }
        memset(&ev, 0, sizeof ev);
        ev.type = EV_FF;
''', 'rumble')

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')
