/* xntool: the XnGine data of The Terminator: Future Shock and SkyNET (Bethesda, 1995/1996) on the PC
 * (WindyCityJess, written with AI assistance, 2026-12-04). Phase 1 of the MiSTer port: the data tools, checked
 * against the real game data before any engine code. The formats follow nautilusbits/skynet-godot (GPL-3.0),
 * godot_project/scripts/loaders/bsa_reader.gd: a BSA archive is a u16 entry count, the entries' data back to back
 * from offset 2, and a table of contents at the end of the file, 18 bytes an entry: a 13-byte NUL-padded name, a
 * flags byte (1 = encrypted) and a u32 size. An encrypted entry is decoded as data[i] -= key[i % 21], the 21-byte key
 * derived from the game's passphrase by 28 rounds of base-62 accumulation.
 *
 *   xntool list <archive.bsa>                        the entries: name, size, flags
 *   xntool extract <archive.bsa> <entry> <out file>  one entry, decoded
 *   xntool extractall <archive.bsa> <out dir>        every entry, decoded
 *   -v skynet | fsfull | fsdemo                       the game (default: skynet; Future Shock = fsfull)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <sys/stat.h>

#define KEY_LEN 21
#define NAME_LEN 13
#define ENTRY_SIZE 18
#define FLAG_ENCRYPTED 1

static const char *PASSPHRASES[] = { "d1mOforVIrring", "moRt1nErDej7lig", "kaJogANDrea" };
static const char *VARIANTS[] = { "fsdemo", "fsfull", "skynet" };

typedef struct { char name[NAME_LEN + 1]; uint8_t flags; uint32_t size; uint32_t offset; } entry_t;

static int derive_key(const char *pass, uint8_t key[KEY_LEN]) {
    size_t n = strlen(pass), i; int r;
    uint8_t digits[64];
    if (n == 0 || n > sizeof digits) return 0;
    for (i = 0; i < n; i++) {
        int c = (unsigned char)pass[i];
        if (c >= 'a' && c <= 'z') digits[i] = c - 'a';
        else if (c >= '0' && c <= '9') digits[i] = c - '0' + 26;
        else if (c >= 'A' && c <= 'Y') digits[i] = c - 'A' + 36;
        else return 0;
    }
    memset(key, 0, KEY_LEN);
    for (r = 0; r < 28; r++) {
        unsigned carry = digits[r % n];
        for (i = 0; i < KEY_LEN; i++) {
            unsigned v = (unsigned)key[i] * 62u + carry;
            key[i] = v & 0xFF;
            carry = v >> 8;
        }
    }
    return 1;
}

static void decrypt(uint8_t *data, size_t n, const uint8_t key[KEY_LEN]) {
    size_t i;
    for (i = 0; i < n; i++) data[i] = (uint8_t)(data[i] - key[i % KEY_LEN]);
}

static entry_t *read_toc(FILE *f, int *count) {
    uint8_t hdr[2], *toc; long size; unsigned n, i; uint32_t cursor = 2; entry_t *list;
    if (fread(hdr, 1, 2, f) != 2) return NULL;
    n = hdr[0] | (hdr[1] << 8);
    fseek(f, 0, SEEK_END); size = ftell(f);
    if (n == 0 || (long)n * ENTRY_SIZE + 2 > size) { fprintf(stderr, "bad entry count %u\n", n); return NULL; }
    toc = malloc((size_t)n * ENTRY_SIZE);
    fseek(f, size - (long)n * ENTRY_SIZE, SEEK_SET);
    if (fread(toc, ENTRY_SIZE, n, f) != n) { free(toc); return NULL; }
    list = calloc(n, sizeof *list);
    for (i = 0; i < n; i++) {
        const uint8_t *e = toc + i * ENTRY_SIZE;
        memcpy(list[i].name, e, NAME_LEN); list[i].name[NAME_LEN] = 0;
        list[i].flags = e[NAME_LEN];
        list[i].size = e[14] | (e[15] << 8) | (e[16] << 16) | ((uint32_t)e[17] << 24);
        list[i].offset = cursor;
        cursor += list[i].size;
        if ((long)list[i].offset + list[i].size > size) list[i].flags |= 0x80;   /* past the end: skipped */
    }
    free(toc);
    *count = (int)n;
    return list;
}

static uint8_t *read_entry(FILE *f, const entry_t *e, const uint8_t *key) {
    uint8_t *d;
    if (e->flags & 0x80) return NULL;
    d = malloc(e->size ? e->size : 1);
    fseek(f, e->offset, SEEK_SET);
    if (fread(d, 1, e->size, f) != e->size) { free(d); return NULL; }
    if (e->flags & FLAG_ENCRYPTED) {
        if (!key) { fprintf(stderr, "%s is encrypted and no key is known\n", e->name); free(d); return NULL; }
        decrypt(d, e->size, key);
    }
    return d;
}

static int write_file(const char *path, const uint8_t *d, size_t n) {
    FILE *o = fopen(path, "wb");
    if (!o) { perror(path); return 0; }
    fwrite(d, 1, n, o); fclose(o);
    return 1;
}

int main(int argc, char **argv) {
    int variant = 2, a = 1, count, i;
    uint8_t key[KEY_LEN], *keyp = NULL;
    const char *cmd, *path; FILE *f; entry_t *toc;
    while (a < argc && argv[a][0] == '-') {
        if (!strcmp(argv[a], "-v") && a + 1 < argc) {
            for (i = 0; i < 3; i++) if (!strcmp(argv[a + 1], VARIANTS[i])) variant = i;
            a += 2;
        } else { fprintf(stderr, "unknown option %s\n", argv[a]); return 2; }
    }
    if (argc - a < 2) { fprintf(stderr, "usage: xntool [-v skynet|fsfull|fsdemo] list|extract|extractall <archive.bsa> ...\n"); return 2; }
    cmd = argv[a]; path = argv[a + 1];
    if (derive_key(PASSPHRASES[variant], key)) keyp = key;
    f = fopen(path, "rb");
    if (!f) { perror(path); return 1; }
    toc = read_toc(f, &count);
    if (!toc) { fprintf(stderr, "%s: no table of contents\n", path); return 1; }
    if (!strcmp(cmd, "list")) {
        unsigned long total = 0; int enc = 0;
        for (i = 0; i < count; i++) {
            printf("%-13s %10u %s%s\n", toc[i].name, toc[i].size, (toc[i].flags & FLAG_ENCRYPTED) ? "encrypted" : "",
                   (toc[i].flags & 0x80) ? " PAST THE END" : "");
            total += toc[i].size; enc += (toc[i].flags & FLAG_ENCRYPTED) != 0;
        }
        printf("%d entries, %lu bytes, %d encrypted (%s key)\n", count, total, enc, VARIANTS[variant]);
    } else if (!strcmp(cmd, "extract") && argc - a >= 4) {
        for (i = 0; i < count; i++) if (!strcasecmp(toc[i].name, argv[a + 2])) break;
        if (i == count) { fprintf(stderr, "no entry %s\n", argv[a + 2]); return 1; }
        uint8_t *d = read_entry(f, &toc[i], keyp);
        if (!d || !write_file(argv[a + 3], d, toc[i].size)) return 1;
        printf("%s: %u bytes -> %s\n", toc[i].name, toc[i].size, argv[a + 3]);
    } else if (!strcmp(cmd, "extractall") && argc - a >= 3) {
        char out[1024]; int done = 0;
        mkdir(argv[a + 2], 0777);
        for (i = 0; i < count; i++) {
            uint8_t *d = read_entry(f, &toc[i], keyp);
            if (!d) continue;
            snprintf(out, sizeof out, "%s/%s", argv[a + 2], toc[i].name);
            if (write_file(out, d, toc[i].size)) done++;
            free(d);
        }
        printf("%d of %d entries written to %s\n", done, count, argv[a + 2]);
    } else { fprintf(stderr, "usage: xntool list|extract <entry> <out>|extractall <dir>\n"); return 2; }
    fclose(f); free(toc);
    return 0;
}
