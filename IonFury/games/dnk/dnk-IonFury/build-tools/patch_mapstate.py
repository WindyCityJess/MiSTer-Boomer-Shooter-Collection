"""Ion Fury memory (2026-11-17): the per-actor CON variables that a map state
snapshot keeps (mapstate_t::vars, written by CON's savemapstate, which Ion Fury
runs at every level start) are stored LZ4-packed instead of raw. Ion Fury has
~480 per-actor variables of MAXSPRITES * 4 = 64 KB each, so one snapshot held
30+ MB of mostly zeros (39 MB measured for level 1), one per visited level.
Packed they take ~1 KB each. The savegame format is unchanged: the file still
carries the raw arrays (unpacked on write, packed on read).
usage: patch_mapstate.py <eduke32 tree>   (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)

edit('source/duke3d/src/gamevars.h', [
    ('''void Gv_ResetVars(void);
''', '''void Gv_ResetVars(void);

// Per-actor variable copies held in a map state (mapstate_t::vars) are stored
// LZ4-packed: an int32 packed length (0 = raw copy follows), then the block.
// Ion Fury keeps a snapshot per visited level with ~480 such copies of 64 KB,
// nearly all zeros: 30+ MB raw a level, ~0.5 MB packed. (MiSTer, 2026-11-17)
intptr_t *Gv_PackActorVars(intptr_t *packed, intptr_t const *values);
void Gv_UnpackActorVars(intptr_t *values, intptr_t const *packed);
'''),
])

edit('source/duke3d/src/gamevars.cpp', [
    ('''#include "gamestructures.h"
''', '''#include "gamestructures.h"
#include "lz4.h"
'''),
    # helpers, placed before Gv_ReadSave's definition marker (the "Gv_ReadSave" function starts after this comment block)
    ('''// XXX: This function is very strange.
void Gv_ResetVars(void) /* this is called during a new game and nowhere else */
''', '''intptr_t *Gv_PackActorVars(intptr_t *packed, intptr_t const *values)
{
    int const rawSize = MAXSPRITES * sizeof(intptr_t);
    int const bound   = LZ4_compressBound(rawSize);
    auto      tmp     = (char *)Xmalloc(bound);
    int const len     = LZ4_compress_default((char const *)values, tmp, rawSize, bound);

    if (packed)
        Xaligned_free(packed);

    if (len <= 0)
    {
        packed = (intptr_t *)Xaligned_alloc(ACTOR_VAR_ALIGNMENT, sizeof(int32_t) + rawSize);
        ((int32_t *)packed)[0] = 0;
        Bmemcpy((char *)packed + sizeof(int32_t), values, rawSize);
    }
    else
    {
        packed = (intptr_t *)Xaligned_alloc(ACTOR_VAR_ALIGNMENT, sizeof(int32_t) + len);
        ((int32_t *)packed)[0] = len;
        Bmemcpy((char *)packed + sizeof(int32_t), tmp, len);
    }

    Xfree(tmp);
    return packed;
}

void Gv_UnpackActorVars(intptr_t *values, intptr_t const *packed)
{
    int const     rawSize = MAXSPRITES * sizeof(intptr_t);
    int32_t const len     = ((int32_t const *)packed)[0];
    char const   *src     = (char const *)packed + sizeof(int32_t);

    if (len == 0)
    {
        Bmemcpy(values, src, rawSize);
        return;
    }

    int const got = LZ4_decompress_safe(src, (char *)values, len, rawSize);

    if (got != rawSize)
    {
        LOG_F(ERROR, "Gv_UnpackActorVars: bad packed block (%d of %d bytes)", got, rawSize);
        Bmemset(values, 0, rawSize);
    }
}

// XXX: This function is very strange.
void Gv_ResetVars(void) /* this is called during a new game and nowhere else */
'''),
    # savegame read: the file carries the raw array; pack it for memory
    ('''                    else if (readVar.flags & GAMEVAR_PERACTOR)
                    {
                        sv.vars[index] = (intptr_t *)Xaligned_alloc(ACTOR_VAR_ALIGNMENT, MAXSPRITES * sizeof(sv.vars[0][0]));
                        A_(kdfread_LZ4(sv.vars[index], sizeof(sv.vars[0][0]) * MAXSPRITES, 1, kFile) == 1);
                    }
''', '''                    else if (readVar.flags & GAMEVAR_PERACTOR)
                    {
                        auto raw = (intptr_t *)Xmalloc(MAXSPRITES * sizeof(sv.vars[0][0]));
                        A_(kdfread_LZ4(raw, sizeof(sv.vars[0][0]) * MAXSPRITES, 1, kFile) == 1);
                        sv.vars[index] = Gv_PackActorVars(nullptr, raw);
                        Xfree(raw);
                    }
'''),
    # savegame write: unpack to the raw array the format expects
    ('''                    else if (var.flags & GAMEVAR_PERACTOR)
                        dfwrite_LZ4(sv.vars[idx], sizeof(sv.vars[0][0]) * MAXSPRITES, 1, fil);
''', '''                    else if (var.flags & GAMEVAR_PERACTOR)
                    {
                        auto raw = (intptr_t *)Xmalloc(MAXSPRITES * sizeof(sv.vars[0][0]));
                        Gv_UnpackActorVars(raw, sv.vars[idx]);
                        dfwrite_LZ4(raw, sizeof(sv.vars[0][0]) * MAXSPRITES, 1, fil);
                        Xfree(raw);
                    }
'''),
])

edit('source/duke3d/src/gameexec.cpp', [
    ('''        else if (aGameVars[i].flags & GAMEVAR_PERACTOR)
        {
            if (!save->vars[i])
                save->vars[i] = (intptr_t *)Xaligned_alloc(ACTOR_VAR_ALIGNMENT, MAXSPRITES * sizeof(intptr_t));
            Bmemcpy(&save->vars[i][0], aGameVars[i].pValues, sizeof(intptr_t) * MAXSPRITES);
        }
''', '''        else if (aGameVars[i].flags & GAMEVAR_PERACTOR)
            save->vars[i] = Gv_PackActorVars(save->vars[i], aGameVars[i].pValues);
'''),
    ('''            else if (aGameVars[i].flags & GAMEVAR_PERACTOR)
            {
                if (!pSavedState->vars[i])
                    continue;
                Bmemcpy(aGameVars[i].pValues, pSavedState->vars[i], sizeof(intptr_t) * MAXSPRITES);
            }
''', '''            else if (aGameVars[i].flags & GAMEVAR_PERACTOR)
            {
                if (!pSavedState->vars[i])
                    continue;
                Gv_UnpackActorVars(aGameVars[i].pValues, pSavedState->vars[i]);
            }
'''),
])
print('map state packing OK')
