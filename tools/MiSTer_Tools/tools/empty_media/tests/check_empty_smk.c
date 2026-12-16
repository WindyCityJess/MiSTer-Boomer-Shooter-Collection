/* check_empty_smk.c <file.smk>: opens a Smacker film with libsmacker, reads every frame and closes it.
 * build: gcc -I<libsmacker dir> -o check_empty_smk check_empty_smk.c <libsmacker dir>/smacker.c <libsmacker dir>/smk_bitstream.c <libsmacker dir>/smk_hufftree.c
 * (libsmacker is in games/Carmageddon/dethrace/dethrace/lib/libsmacker of this repository) */
#include <stdio.h>
#include "smacker.h"

int main(int argc, char **argv) {
    unsigned long w, h, frames; double usf; char r; unsigned long n = 0;
    smk s;
    if (argc < 2) { puts("usage: check_empty_smk <file.smk>"); return 2; }
    s = smk_open_file(argv[1], SMK_MODE_MEMORY);
    if (!s) { puts("libsmacker did not open the file"); return 1; }
    smk_info_all(s, NULL, &frames, &usf);
    smk_info_video(s, &w, &h, NULL);
    smk_enable_video(s, 1);
    r = smk_first(s);
    while (r == SMK_MORE || r == SMK_LAST) { n++; if (r == SMK_LAST) break; r = smk_next(s); }
    printf("%lu x %lu, %lu frame(s), %.0f microseconds a frame, %lu read, last result %d\n", w, h, frames, usf, n, (int)r);
    smk_close(s);
    return (r == SMK_ERROR || n != frames) ? 1 : 0;
}
