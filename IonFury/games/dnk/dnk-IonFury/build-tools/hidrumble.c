// Rumble test for an 8BitDo pad in D-input mode: its HID output report 5
// (four bytes 0..100: left motor, right motor, left trigger, right trigger)
// written to its hidraw device. usage: hidrumble [pulses] [ms]
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char** argv) {
    int pulses = argc > 1 ? atoi(argv[1]) : 3, ms = argc > 2 ? atoi(argv[2]) : 600;
    DIR* dir = opendir("/sys/class/hidraw");
    struct dirent* e;
    int done = 0;
    while (dir && (e = readdir(dir))) {
        char path[300], line[300];
        FILE* f;
        int fd, k, is8bitdo = 0;
        unsigned char on[5] = { 5, 100, 100, 0, 0 }, off[5] = { 5, 0, 0, 0, 0 };
        if (strncmp(e->d_name, "hidraw", 6)) continue;
        snprintf(path, sizeof path, "/sys/class/hidraw/%s/device/uevent", e->d_name);
        if (!(f = fopen(path, "r"))) continue;
        while (fgets(line, sizeof line, f)) {
            if (strstr(line, "HID_ID=") && strstr(line, "00002DC8:")) is8bitdo = 1;
        }
        fclose(f);
        if (!is8bitdo) continue;
        snprintf(path, sizeof path, "/dev/%s", e->d_name);
        fd = open(path, O_RDWR | O_NONBLOCK);
        printf("%s: 8BitDo, open %s\n", path, fd < 0 ? "failed" : "ok");
        if (fd < 0) continue;
        for (k = 0; k < pulses; k++) {
            int w = write(fd, on, sizeof on);
            printf("  on: wrote %d\n", w);
            usleep(ms * 1000);
            w = write(fd, off, sizeof off);
            printf("  off: wrote %d\n", w);
            usleep(ms * 1000);
        }
        close(fd);
        done = 1;
    }
    if (dir) closedir(dir);
    if (!done) printf("no 8BitDo hidraw device\n");
    return 0;
}
