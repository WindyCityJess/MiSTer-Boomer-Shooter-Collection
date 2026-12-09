// Rumble test on the MiSTer: finds the first /dev/input/event* with a rumble
// effect, plays a 1-second strong rumble, prints what happened.
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int found = 0;
    for (int i = 0; i < 32; i++)
    {
        char path[32], name[128] = "?";
        snprintf(path, sizeof(path), "/dev/input/event%d", i);
        int fd = open(path, O_RDWR);
        if (fd < 0) continue;
        unsigned long ffbits[(FF_MAX + 1) / (8 * sizeof(long)) + 1] = { 0 };
        ioctl(fd, EVIOCGNAME(sizeof(name)), name);
        if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(ffbits)), ffbits) < 0 || !(ffbits[FF_RUMBLE / (8 * sizeof(long))] & (1UL << (FF_RUMBLE % (8 * sizeof(long))))))
        {
            printf("%s: %s, no rumble\n", path, name);
            close(fd);
            continue;
        }
        found = 1;
        int effects = 0;
        ioctl(fd, EVIOCGEFFECTS, &effects);
        printf("%s: %s, rumble, %d effect slots\n", path, name, effects);
        struct ff_effect effect;
        memset(&effect, 0, sizeof(effect));
        effect.type = FF_RUMBLE;
        effect.id = -1;
        effect.u.rumble.strong_magnitude = 0xc000;
        effect.u.rumble.weak_magnitude = 0x8000;
        effect.replay.length = 1000;
        if (ioctl(fd, EVIOCSFF, &effect) < 0) { perror("  EVIOCSFF"); close(fd); continue; }
        struct input_event ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = EV_FF;
        ev.code = effect.id;
        ev.value = 1;
        if (write(fd, &ev, sizeof(ev)) < 0) perror("  play");
        else printf("  playing 1 s\n");
        sleep(2);
        ioctl(fd, EVIOCRMFF, effect.id);
        close(fd);
    }
    if (!found) printf("no device with rumble\n");
    return 0;
}
