#!/usr/bin/env python3
"""OSD settings of the hybrid ports saved as they change (Jess, 2026-11-19: "all OSD changes
should be saved and preserved for next load"). Main_MiSTer keeps a core's OSD state in
/media/fat/config/<CORENAME>.CFG (the 128-bit status word, little-endian, 16 bytes) and writes
it only on "Save settings". This daemon polls the status the hybrid core publishes (shared
memory at 0x30000040, words 8..10 = status bits 0..95) every 3 s while a hybrid port is loaded
(/tmp/CORENAME names a folder under games/dnk) and rewrites the file when the state has been
different for two polls. Bit 0 (reset) and the trigger bits (16 Save Diagnostic Report,
56..59 the Cheats page's actions) are left as the file has them; bytes 12..15 are kept from the
file (Main writes 02 at byte 15). Log: /tmp/dnk_osd_autosave.log.
Started from /media/fat/linux/user-startup.sh."""
import mmap, os, struct, time

CFG = '/media/fat/config'
LOG = '/tmp/dnk_osd_autosave.log'
MASK = ~((1 << 0) | (1 << 16) | (0xF << 56)) & ((1 << 96) - 1)

def log(s):
    with open(LOG, 'a') as f:
        f.write(time.strftime('%H:%M:%S ') + s + '\n')

def core_name():
    try:
        n = open('/tmp/CORENAME').read().strip()
    except OSError:
        return None
    return n if n and os.path.isdir('/media/fat/games/dnk/' + n) else None

def live_status(m):
    st = struct.unpack_from('<32I', m, 0x40)
    return st[8] | (st[9] << 32) | (st[10] << 64), st[1]

def main():
    log('started')
    fd = os.open('/dev/mem', os.O_RDONLY | os.O_SYNC)
    m = mmap.mmap(fd, 0x1000, mmap.MAP_SHARED, mmap.PROT_READ, offset=0x30000000)
    last_core, pending, last_field = None, None, -1
    while True:
        time.sleep(3)
        core = core_name()
        if core != last_core:
            last_core, pending, last_field = core, None, -1
            if core:
                log('core %s' % core)
            continue
        if not core:
            continue
        status, field = live_status(m)
        if field == last_field:      # the core is not running fields: nothing to trust
            continue
        last_field = field
        path = '%s/%s.CFG' % (CFG, core)
        try:
            old = open(path, 'rb').read()
        except OSError:
            old = b''
        old = old + b'\0' * (16 - len(old)) if len(old) < 16 else old[:16]
        old_status = int.from_bytes(old[:12], 'little')
        if (status & MASK) == (old_status & MASK):
            pending = None
            continue
        if pending != status:        # new: wait for a second poll with the same state
            pending = status
            continue
        new_status = (status & MASK) | (old_status & ~MASK & ((1 << 96) - 1))
        data = new_status.to_bytes(12, 'little') + old[12:16]
        if old[12:16] == b'\0\0\0\0':
            data = data[:12] + b'\0\0\0\x02'
        tmp = path + '.tmp'
        with open(tmp, 'wb') as f:
            f.write(data)
        os.replace(tmp, path)
        log('%s: %024x -> %024x' % (core, old_status, new_status))
        pending = None

if __name__ == '__main__':
    main()
