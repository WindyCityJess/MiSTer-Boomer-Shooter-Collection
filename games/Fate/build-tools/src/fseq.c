// Fate on the MiSTer: the sprites. The templates (GET_ICON/GET_TYPE), the object sequences
// (start_sequence 0x11fdd, advance_sequences 0x123d6: a tagged sprite runs its tile range,
// spawns debris, ends on a final tile or vanishes), the listed sprites (movable barrels and
// crates: move_listed_sprite 0x1351a), the moving-sprite physics (0x13860: thrown and falling
// sprites, bounces, impacts), the floating effects (0x136af), the proximity traps (0x102ca),
// blasts (0x10d3a), pickups (interact_with_sector_sprites 0x2949c), move_sprite (0x339b9) and
// the melee punch (0x10b8f). Translated from Fate-RE. (WindyCityJess, written with AI
// assistance)

#include "fate.h"

const spritetemplate_t *const gTemplates = (const spritetemplate_t *)(fdata_interaction_sprite_templates + FDATA_INTERACTION_SPRITE_TEMPLATES_SPRITE_TEMPLATES);

short gMovingSprites[MAXLISTED], gMovingCount;
short gFloatSprites[512], gFloatCount;
short gProjectiles[512], gProjectileCount;
short gActiveSequences[512], gActiveSequenceCount;
short gPendingEffectCount;
short gActivationSprites[512], gActivationCount;
unsigned char gActivationCounter[512];
short gSpriteActor[MAXSPRITES];
int gOldSpritePos[MAXSPRITES][3];
fateevent_t gSpriteEvents[101];
short gSpriteEventCount;
short gItemEnabled[16], gItemStock[16], gItemAltStock[16];
short gLeftIcon, gMiddleIcon, gRightIcon;
short gEffectCount, gEffectSpeed, gStatusFlag, gStatusLeft;
short gInventoryGrid[6][6];
short gSpriteSwitch[16], gSwitchSprite[16];
short gMapMode, gHeldSprite = -1;
short gDifficultyDivisor = 1;

// GET_ICON: the type of the template whose tile is picnum (-1 when none)
int lookup_record_value(short picnum)
{
    int i;
    for (i = 0; i <= 128; i++)
        if (gTemplates[i].picnum == picnum) return gTemplates[i].type;
    buildprintf("fate: GET_ICON: no template for tile %d\n", picnum);
    return -1;
}

// GET_TYPE: the template of a type
int lookup_type_index(short type)
{
    int i;
    for (i = 0; i <= 128; i++)
        if (gTemplates[i].type == type) return i;
    buildprintf("fate: GET_TYPE: no template of type %d\n", type);
    return -1;
}

short spawn_template_sprite(short type, const int *pos, short sect)
{
    const spritetemplate_t *t = &gTemplates[type];
    short i = (short)insertsprite(sect, t->statnum);
    spritetype *s;
    if (i < 0) { buildprintf("fate: out of sprites\n"); return -1; }
    s = &sprite[i];
    s->x = pos[0]; s->y = pos[1]; s->z = pos[2];
    s->cstat = t->cstat; s->shade = t->shade; s->pal = t->pal; s->clipdist = t->clipdist;
    s->xrepeat = t->xrepeat; s->yrepeat = t->yrepeat; s->xoffset = t->xoffset; s->yoffset = t->yoffset;
    s->picnum = t->picnum; s->ang = t->ang; s->xvel = t->xvel; s->yvel = t->yvel; s->zvel = t->zvel;
    s->owner = t->owner; s->lotag = t->lotag; s->hitag = t->hitag; s->extra = t->extra;
    gOldSpritePos[i][0] = s->x; gOldSpritePos[i][1] = s->y; gOldSpritePos[i][2] = s->z;
    gSpriteActor[i] = -1;
    return i;
}

void add_listed_sprite(short s)
{
    if (gMovingCount + 1 > MAXLISTED - 1) { fate_report_error("Too many moving sprites"); return; }
    if (getenv("FATE_DEBUG")) buildprintf("fate: listed sprite %d tile %d lotag %x (%d listed)\n", s, sprite[s].picnum, sprite[s].lotag, gMovingCount + 1);
    sprite[s].extra |= 0x4000;
    gMovingSprites[++gMovingCount] = s;
}

// remove_sprite (0x10f9f): the sprite goes, and so do its entries in the moving list
void remove_sprite(short s)
{
    short i;
    deletesprite(s);
    gSpriteActor[s] = -1;
    for (i = 1; i <= gMovingCount; i++)
        if (gMovingSprites[i] == s) {
            gMovingSprites[i] = gMovingSprites[gMovingCount];
            gMovingCount--;
        }
}
void remove_listed_sprite(short s) { remove_sprite(s); }

void append_sprite_event(short s, unsigned short encoded)
{
    if (gSpriteEventCount + 1 > 100) { fate_report_error("Too many sprite events"); return; }
    gSpriteEvents[++gSpriteEventCount].sprite = s;
    gSpriteEvents[gSpriteEventCount].encoded = encoded;
}

// move_sprite (0x339b9): clipmove of a sprite by its clipdist, then getzrange; the result is
// the clipmove hit, 0x4000+sector when the sprite left its room vertically, -1 outside
int move_sprite(short s, int xvect, int yvect, int zvect, int ceildist, int flordist, int cliptype)
{
    spritetype *sp = &sprite[s];
    int height = (sp->cstat & 128) ? 0 : -(tilesizy[sp->picnum] * sp->yrepeat << 1);
    int z = sp->z + height, hit, ceilz, ceilhit, florz, florhit;
    short sect = sp->sectnum, oldcstat;
    // The 1996 engine took 1 here for "what a shot hits"; JonoF's takes masks (walls in the low word, sprites in the
    // high one), and a plain 1 has no sprite bit at all: every flying shot went through every sprite, the
    // player's as the enemies' (2026-12-14). 1: walls and sprites a shot hits (CLIPMASK1); 3: such walls alone
    // (a shot flying on through a sprite of its own side); other values as they were.
    if (cliptype == 1) cliptype = CLIPMASK1;
    else if (cliptype == 3) cliptype = 64;

    hit = clipmove(&sp->x, &sp->y, &z, &sect, xvect, yvect, sp->clipdist << 2, ceildist, flordist, cliptype);
    if (sect < 0) hit = -1;
    if (sect != sp->sectnum && sect >= 0) changespritesect(s, sect);
    oldcstat = sp->cstat;
    sp->cstat &= ~1;
    getzrange(sp->x, sp->y, sp->z - 1, sp->sectnum, &ceilz, &ceilhit, &florz, &florhit, sp->clipdist << 2, cliptype);
    sp->cstat = oldcstat;
    z = sp->z + height + zvect;
    if (z > ceilz && z <= florz) {
        sp->z = z - height;
        return (short)hit;
    }
    if ((short)hit == 0) return (short)sect + 0x4000;
    return (short)hit;
}

// move_listed_sprite: a pushed barrel or crate (lotag low byte 100) slides, and falls if
// pushed off an edge
int move_listed_sprite(int s, int xvect, int yvect)
{
    spritetype *sp = &sprite[s];
    int height, x, y, z, ceilz, ceilhit, florz, florhit;
    short sect, saved;

    if ((sp->lotag & 255) != 100 || sp->zvel != 0) return 0;
    height = (tilesizy[sp->picnum] * sp->yrepeat) << 1;
    x = sp->x; y = sp->y; z = sp->z; sect = sp->sectnum;
    clipmove(&x, &y, &z, &sect, xvect >> 1, yvect >> 1, sp->clipdist << 1, height, height, 0);
    if (sect >= 0 && sect != sp->sectnum) changespritesect((short)s, sect);
    saved = sp->cstat;
    sp->cstat &= ~1;
    getzrange(x, y, z, sect, &ceilz, &ceilhit, &florz, &florhit, sp->clipdist << 1, 0);
    sp->cstat = saved;
    if (florz - height - sp->z > 0) {
        sp->xvel = (short)(xvect >> 8);
        sp->yvel = (short)(yvect >> 8);
        sp->zvel = 100;
        sp->extra |= 0x1000;
        add_listed_sprite((short)s);
    }
    sp->x = x; sp->y = y;
    return 0;
}

// start_sequence: the sprite's sequence (lotag high byte) begins: its first tile, a sound,
// and the debris sprites of the sequence thrown about
void start_sequence(short s)
{
    spritetype *sp = &sprite[s];
    int seq = (sp->lotag & 0xff00) >> 8, i;
    const objectsequence_t *q;

    if (!seq) return;
    for (i = 1; i <= gActiveSequenceCount; i++)
        if (gActiveSequences[i] == s) return;
    q = &gSequences[seq];
    if (q->sounds[0]) play_sound(q->sounds[krand() & 7], sp->x, sp->y, 2);
    if (gActiveSequenceCount + 1 > 511) { fate_report_error("Too many active sequences"); return; }
    gActiveSequences[++gActiveSequenceCount] = s;
    if (q->start > 0) {
        sp->picnum = q->start;
        if (sp->picnum == 807 || sp->picnum == 803 || sp->picnum == 827 || sp->picnum == 910 || sp->picnum == 771 || sp->picnum == 866) {
            sp->shade = -64;
            if (sp->owner == 1) { sp->xrepeat *= 2; sp->yrepeat *= 2; }
            if (sp->extra & 0x2000) { sp->cstat &= ~128; sp->z = sector[sp->sectnum].floorz; }
        } else if (sp->cstat & 128) {
            sp->cstat &= ~128;
            sp->z = sector[sp->sectnum].floorz;
        }
    }
    for (i = 0; i < 12; i++) {
        int type = q->debris[i][0], spread = q->debris[i][1], speed = q->debris[i][2];
        int xsign, ysign, pos[3];
        short spawned;
        if (!type) return;
        xsign = (krand() & 1) ? -1 : 1;
        ysign = (krand() & 1) ? -1 : 1;
        pos[0] = sp->x; pos[1] = sp->y; pos[2] = sp->z;
        spawned = spawn_template_sprite((short)type, pos, sp->sectnum);
        if (spawned < 0) return;
        if (!speed) {
            int height = (sprite[spawned].cstat & 128) ? tilesizy[sprite[spawned].picnum] * sprite[spawned].yrepeat * 2 : 0;
            sprite[spawned].z = sector[sp->sectnum].floorz - height;
        } else {
            move_sprite(spawned, ((krand() & 32767) * xsign * spread) << 6, ((krand() & 32767) * ysign * spread) << 6, 0, 1024, 1024, 0);
            sprite[spawned].xvel = (short)((krand() & 255) * xsign * speed);
            sprite[spawned].yvel = (short)((krand() & 255) * ysign * speed);
            sprite[spawned].zvel = (short)(-(krand() & 511) * speed);
            if (q->debris[i][3] == 1) sprite[spawned].extra |= 0x8000;
            add_listed_sprite(spawned);
        }
    }
}

// advance_sequences: every object clock tick (10 Hz) the active sequences step a tile
void advance_sequences(void)
{
    short i;
    for (i = 1; i <= gActiveSequenceCount; i++) {
        short s = gActiveSequences[i];
        int seq = (sprite[s].lotag & 0xff00) >> 8;
        sprite[s].picnum++;
        if (sprite[s].picnum > gSequences[seq].end) {
            if (gSequences[seq].final) {
                sprite[s].lotag &= 255;
                sprite[s].picnum = gSequences[seq].final;
                sprite[s].lotag |= (short)(gSequences[seq].next << 8);
            } else
                remove_sprite(s);
            gActiveSequences[i] = gActiveSequences[gActiveSequenceCount];
            gActiveSequenceCount--;
        }
    }
}

// apply_nearby_force: a grenade's blast on the player and the movables around
void apply_nearby_force(short source)
{
    int dx = gPlayer[0].x - sprite[source].x, dy = gPlayer[0].y - sprite[source].y;
    short s, next;
    if (klabs(dx) < 1024 && klabs(dy) < 1024) {
        adjust_status_value(-400);
        play_sound(15 + krand() % 2, 0, 0, 0);
    }
    for (s = headspritestat[0]; s >= 0; s = next) {
        int tag;
        next = nextspritestat[s];
        dx = sprite[s].x - sprite[source].x;
        dy = sprite[s].y - sprite[source].y;
        if (klabs(dx) >= 1024 || klabs(dy) >= 1024) continue;
        tag = sprite[s].lotag & 255;
        if (tag == 100 || tag == 101) {
            int distance = ksqrt(dx * dx + dy * dy);
            float normalizer = 1024.0f / (distance ? distance : 1);
            float power = 1248576.0f / ((float)distance * distance + 1);
            if (power > 3.0f) power = 3.0f;
            sprite[s].xvel = (short)(dx * normalizer * power);
            sprite[s].yvel = (short)(dy * normalizer * power);
            sprite[s].zvel = (short)(-400.0f * power);
            start_sequence(s);
            if (gSpriteActor[s] != -1) {
                gActorKind[gSpriteActor[s]] = 3;
                sprite[s].clipdist *= 2;
                sprite[s].cstat = 0;
            }
            add_listed_sprite(s);
        }
        if (sprite[s].picnum == 340) start_sequence(s);
    }
}

// apply_sprite_blast: an exploding projectile hurts the player nearby and throws the
// movables (and kills the actors they are)
void apply_sprite_blast(short s, short slot)
{
    int dx = gPlayer[0].x - sprite[s].x, dy = gPlayer[0].y - sprite[s].y;
    short b, next;
    (void)slot;
    if (klabs(dx) < 1024 && klabs(dy) < 1024) {
        adjust_status_value(-400);
        play_sound(15 + krand() % 2, 0, 0, 0);
    }
    for (b = headspritestat[0]; b >= 0; b = next) {
        int tag;
        next = nextspritestat[b];
        dx = sprite[b].x - sprite[s].x;
        dy = sprite[b].y - sprite[s].y;
        if (klabs(dx) >= 1024 || klabs(dy) >= 1024) continue;
        tag = sprite[b].lotag & 255;
        if (tag == 100 || tag == 101) {
            int distance = ksqrt(dx * dx + dy * dy);
            float hscale = 248.0f / (distance ? distance : 1);
            float vscale = 252.0f / ((float)distance * distance + 1);
            if (vscale > 256.0f) vscale = 3.0f;
            sprite[b].xvel = (short)(dx * hscale * vscale);
            sprite[b].yvel = (short)(dy * hscale * vscale);
            sprite[b].zvel = (short)(vscale * -400.0f);
            start_sequence(b);
            if (gSpriteActor[b] != -1) {
                gActorKind[gSpriteActor[b]] = 3;
                sprite[b].cstat = 0;
                sprite[b].xrepeat *= 2;
            }
            add_listed_sprite(b);
        }
        if (sprite[b].picnum == 0x154) start_sequence(b);
    }
}

// update_moving_sprite_physics: thrown sprites, falling movables and debris
void update_moving_sprite_physics(void)
{
    int i;
    for (i = 1; i <= gMovingCount; i++) {
        short s = gMovingSprites[i];
        spritetype *sp = &sprite[s];
        int height = (sp->cstat & 128) ? (tilesizy[sp->picnum] * sp->yrepeat) << 1 : 0;
        int hit, collision = 0, z, ceilz, ceilhit, florz, florhit;
        short sect = sp->sectnum;

        sp->z += sp->zvel * gTicksPerStep;
        sp->zvel = (short)(sp->zvel + gTicksPerStep * 100);
        z = sp->z;
        hit = clipmove(&sp->x, &sp->y, &z, &sect, (sp->xvel << 9) * gTicksPerStep, (sp->yvel << 9) * gTicksPerStep,
                       sp->xrepeat << 1, 0, 0, 0);
        if ((short)hit) {
            collision = hit & 0xffff;
            // fast enough: reflected off the wall
            if (sp->xvel * sp->xvel + sp->yvel * sp->yvel >= 0x200 && (hit & 0xc000) == 0x8000) {
                int w = hit & 0xfff, wang, nx, ny, vx, vy;
                wang = getangle(wall[wall[w].point2].x - wall[w].x, wall[wall[w].point2].y - wall[w].y) + 512;
                nx = mulscale13(sintable[wang & 2047], sintable[(wang + 512) & 2047]);
                ny = sintable[(wang * 2 + 512) & 2047];
                vx = -sp->xvel; vy = -sp->yvel;
                sp->xvel = (short)(dmulscale14(vy, nx, vx, ny) >> 2);
                sp->yvel = (short)(dmulscale14(vx, nx, -vy, ny) >> 2);
            }
        }
        if (sect >= 0 && sect != sp->sectnum) changespritesect(s, sect);
        if (sp->zvel >= 0) {
            short saved = sp->cstat;
            sp->cstat &= ~1;
            getzrange(sp->x, sp->y, sp->z, sp->sectnum, &ceilz, &ceilhit, &florz, &florhit, sp->xrepeat << 1, 0);
            sp->cstat = saved;
            if (sp->zvel * gTicksPerStep > florz - height - sp->z) {
                if (!collision) collision = florhit;
                if (sp->picnum != 0x23e && sp->picnum != 0x262 && sp->picnum != 0x353) {
                    if ((unsigned)florhit >= 0xc000) {
                        // landed on a sprite: rolls off in a random direction
                        int a = krand() & 2047;
                        sp->xvel = (short)(sintable[(a + 512) & 2047] >> 4);
                        sp->yvel = (short)(sintable[a] >> 4);
                        sp->zvel = -300;
                        sp->z = florz - height;
                    } else {
                        sp->zvel = (short)(-(sp->zvel >> 1));
                        sp->z = florz - height;
                        if ((sp->lotag & 0xff00) || klabs(sp->zvel) <= gTicksPerStep * 65) {
                            if (sp->extra & 0x8000)
                                remove_sprite(s);
                            else {
                                sp->xvel = sp->yvel = sp->zvel = 0;
                                sp->z = florz - height;
                                sp->extra &= ~0x4000;
                                gMovingSprites[i] = gMovingSprites[gMovingCount];
                                gMovingCount--;
                                start_sequence(s);
                            }
                        }
                    }
                }
            }
        }
        if (collision) {
            if (sp->hitag & 0x200) append_sprite_event(s, (unsigned short)collision);
            if (sp->picnum == 0x23e || sp->picnum == 0x262 || sp->picnum == 0x353) {
                if ((unsigned)collision < 0x8000) sp->extra |= 0x2000;
                start_sequence(s);
                apply_sprite_blast(s, (short)i);
                gMovingSprites[i] = gMovingSprites[gMovingCount];
                gMovingCount--;
                sp->extra &= ~0x4000;
            }
        }
    }
}

// update_float_sprites: effects rising at their zvel until they leave the room
void update_float_sprites(void)
{
    int i;
    for (i = 1; i <= gFloatCount; i++) {
        short s = gFloatSprites[i];
        int hit = move_sprite(s, 0, 0, (sprite[s].zvel * gTicksPerStep) >> 2, 0x10, 0x10, 1);
        if (hit && (hit & 0xffff) < 0x8000) {
            deletesprite(s);
            gFloatSprites[i] = gFloatSprites[gFloatCount];
            gFloatCount--;
        }
    }
}

short spawn_float_sprite(short type, short xshift, short yshift, const int *pos, short zvel)
{
    int p[3];
    short sect = -1, s;
    p[0] = pos[0] + ((krand() * 2) >> xshift);
    p[1] = pos[1] + ((krand() * 2) >> yshift);
    updatesector(p[0], p[1], &sect);
    if (sect < 0) return -1;
    p[2] = sector[sect].floorz - 1000;
    s = spawn_template_sprite(type, p, sect);
    if (s < 0) return -1;
    sprite[s].z = sector[sect].floorz - ((tilesizy[sprite[s].picnum] * sprite[s].yrepeat) << 1) - 1000;
    sprite[s].zvel = zvel;
    if (gFloatCount + 1 > 511) { fate_report_error("Too many float sprites"); return -1; }
    gFloatSprites[++gFloatCount] = s;
    return s;
}

// update_proximity_sprites: the trap sprites (tiles 0x3a6..0x3a9) fire at a player they see
static void activate_sprite_at_player(short s, int x, int y, int z, int a, int b)
{
    (void)s; (void)x; (void)y; (void)z; (void)a; (void)b;   // the projectile spawn (factor.c) comes later
}
void update_proximity_sprites(void)
{
    int i;
    for (i = 1; i <= gActivationCount; i++) {
        short s = gActivationSprites[i];
        int tile = sprite[s].picnum;
        if (tile < 0x3a6 || tile > 0x3a9) continue;
        if (gActivationCounter[i] > 0) {
            if (tile < 0x3a8) {
                activate_sprite_at_player(s, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z + 2000, 512, 5);
                gActivationCounter[i] = 0;
            } else
                activate_sprite_at_player(s, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z + 2000, 512, 4);
            if (gAdvanceClock) {
                if (++gActivationCounter[i] > 3) gActivationCounter[i] = 0;
            }
        } else if (klabs(gPlayer[0].x - sprite[s].x) < 8192 && klabs(gPlayer[0].y - sprite[s].y) < 8192 &&
                   cansee(sprite[s].x, sprite[s].y, sprite[s].z, sprite[s].sectnum, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z, gPlayer[0].sect) == 1 &&
                   (krand() & 0xff) < 10)
            gActivationCounter[i] = 1;
    }
}

// interact_with_sector_sprites: what the player picks up in the sector
static void pick(short s, int message, int sound)
{
    if (message >= 0) select_item(message);
    if (sound >= 0) play_sound(sound, 0, 0, 0);
    remove_sprite(s);
}
void interact_with_sector_sprites(short p, short sect)
{
    fateplayer_t *pl = &gPlayer[p];
    short s, next;
    if (sect < 0 || sect >= numsectors) return;
    for (s = headspritesect[sect]; s >= 0; s = next) {
        spritetype *sp = &sprite[s];
        int tile = sp->picnum, h;
        next = nextspritesect[s];
        if (sp->cstat & 0x8000) continue;
        if (klabs(pl->x - sp->x) + klabs(pl->y - sp->y) >= 0x200) continue;
        if (klabs((pl->z >> 8) - ((sp->z >> 8) - (tilesizy[tile] >> 1))) > 0x37) continue;
        h = sp->hitag & 255;
        if (h >= 1 && h <= 15) gSpriteSwitch[h] = 1;
        switch (tile) {
        case 0x10c: case 0x183: case 0x184: case 0x18a: case 0x18b: case 0x18c: case 0x18d: case 0x18e: case 0x18f:
        case 0x191: case 0x192: case 0x1b8: case 0x1ea: case 0x1ff: case 0x20f: case 0x24e: case 0x253: case 0x259:
        case 0x25c: case 0x286: {
            // an inventory piece: into the first free cell of the grid
            int type = lookup_record_value((short)tile), i, j;
            if (tile == 0x253 || tile == 0x259 || tile == 0x286 || tile == 0x25c) {
                if (tile == 0x24e) { gStatusFlag = 1; select_item(7); }
            }
            if (tile == 0x24e) { gStatusFlag = 1; select_item(7); play_sound(8, 0, 0, 0); }
            else if (tile == 0x286 || tile == 0x1b8 || tile == 0x1ba || tile == 0x1ca) { select_item(0x15); play_sound(6, 0, 0, 0); }
            else if (tile == 0x224) { select_item(0xb); play_sound(0xa, 0, 0, 0); }
            for (i = 0; i <= 5; i++) for (j = 0; j <= 5; j++)
                if (gInventoryGrid[i][j] == 0) { gInventoryGrid[i][j] = (short)type; remove_sprite(s); goto next_sprite; }
            break;
        }
        case 0x1ba: case 0x1ca: case 0x1da: select_item(0x15); play_sound(6, 0, 0, 0); goto grid;
        case 0x224: select_item(0xb); play_sound(0xa, 0, 0, 0); goto grid;
        case 0x287: case 0x28f: case 0x297: select_item(0x14); play_sound(8, 0, 0, 0); goto grid;
        case 0x262: select_item(5); play_sound(0xa, 0, 0, 0); goto grid;
        grid: {
            int type = lookup_record_value((short)tile), i, j;
            for (i = 0; i <= 5; i++) for (j = 0; j <= 5; j++)
                if (gInventoryGrid[i][j] == 0) { gInventoryGrid[i][j] = (short)type; remove_sprite(s); goto next_sprite; }
            break;
        }
        case 0x1fb: case 0x2a0:   // the blue key
            gLeftIcon |= 1; pick(s, 0xc, 6); break;
        case 0x1fc: case 0x2a1:   // the red key
            gMiddleIcon |= 1; pick(s, 0xd, 6); break;
        case 0x1fd: case 0x2a2:   // the yellow key
            gRightIcon |= 1; pick(s, 0xe, 6); break;
        case 0x25b:               // health root
            if (gPlayer[0].health >= 1000) break;
            adjust_status_value(0xfa); pick(s, 6, 9); break;
        case 0x260:
            if (gPlayer[0].health >= 1000) break;
            adjust_status_value(0xfa); pick(s, 0xa, 9); break;
        case 0x27e:               // healthy broth
            if (gPlayer[0].health >= 1000) break;
            adjust_status_value(0x96); pick(s, 9, 9); break;
        case 0x242:               // armor
            gStatusLeft += 0x1f4; pick(s, 4, 6); break;
        case 0x241:               // a box of grenades
            gEffectCount += 0x14; pick(s, 1, 8); break;
        case 0x24c:               // a grenade
            gEffectCount += 1; pick(s, 1, 8); break;
        case 0x24d:
            gEffectCount += 5; pick(s, 1, 8); break;
        case 0x4b9:               // ammo for the rocket gun
            select_item(0);
            if (gItemStock[1] == 0 && gSelection < 1 && gItemEnabled[1] == 1) gSelection = 1;
            gItemStock[1] += 0x1e; pick(s, -1, 8); break;
        case 0x24a:               // ammo for the heavy machine gun
            select_item(0);
            if (gItemStock[2] == 0 && gSelection < 2 && gItemEnabled[2] == 1) gSelection = 2;
            gItemStock[2] += 0xf; pick(s, -1, 8); break;
        case 0x24b:
            select_item(0);
            if (gItemStock[2] == 0 && gSelection < 2 && gItemEnabled[2] == 1) gSelection = 2;
            gItemStock[2] += 0x32; pick(s, -1, 8); break;
        case 0x281:               // ammo for the armor machine gun
            select_item(0);
            if (gItemStock[3] == 0 && gSelection < 3 && gItemEnabled[3] == 1) gSelection = 3;
            gItemStock[3] += 0x32; pick(s, -1, 8); break;
        case 0x282:
            select_item(0);
            if (gItemStock[3] == 0 && gSelection < 3 && gItemEnabled[3] == 1) gSelection = 3;
            gItemStock[3] += 0x96; pick(s, -1, 8); break;
        case 0x234:               // the rocket gun
            if (gItemEnabled[1] == 0 && gSelection < 1) gSelection = 1;
            gItemEnabled[1] = 1; gItemStock[1] += 5; pick(s, 2, 8); break;
        case 0x22c: case 0x263:   // the heavy machine gun
            if (gItemEnabled[2] == 0 && gSelection < 2) gSelection = 2;
            gItemEnabled[2] = 1; gItemStock[2] += 0x19; pick(s, 2, 8); break;
        case 0x265:               // the armor machine gun
            if (gItemEnabled[3] == 0 && gSelection < 3) gSelection = 3;
            gItemEnabled[3] = 1; gItemStock[3] += 0x32; pick(s, 3, 8); break;
        default: break;
        }
    next_sprite:;
    }
}

// melee_trigger (0x10b8f): the punch, a hitscan from the eye, under 350 units, a quarter of
// the time it starts the hit sprite's sequence (the cell door's cracks)
void melee_trigger(void)
{
    fateplayer_t *pl = &gPlayer[0];
    int hitx, hity, hitz, dx, dy;
    short hitsect, hitwall, hitspr;
    short vx = (short)(sintable[(pl->ang + 512) & 2047] >> 5), vy = (short)(sintable[pl->ang & 2047] >> 5);
    short vz = (short)((100 - pl->horiz) << 6);

    if (!gAlternateFireRequested) return;
    gPlayerAction = 1;
    hitscan(pl->x, pl->y, pl->z + 2048, pl->sect, vx, vy, vz, &hitsect, &hitwall, &hitspr, &hitx, &hity, &hitz, 0xffff0030);
    dx = hitx - pl->x; dy = hity - pl->y;
    if (ksqrt(dx * dx + dy * dy) >= 350) return;
    switch (INPUT_WEAPON(gInput[0].actions)) {
    case 0:
        play_sound(23 + krand() % 4, 0, 0, 0);
        if (krand() % 2) play_sound(15 + krand() % 2, 0, 0, 0);
        gAlternateFireRequested = 1;
        break;
    case 1:
        play_sound(23 + krand() % 4, 0, 0, 0);
        gAlternateFireRequested = 1;
        break;
    default: break;
    }
    if ((krand() & 3) == 1 && hitspr != -1 && gSpriteActor[hitspr] == -1)
        start_sequence(hitspr);
}

// The saved game (fsave.c, 2026-12-07): this file's state, written or read by io in this order
void fseq_state(fate_io_t io)
{
#define S(v) io(&(v), sizeof(v))
    S(gMovingSprites); S(gMovingCount); S(gFloatSprites); S(gFloatCount); S(gProjectiles); S(gProjectileCount);
    S(gActiveSequences); S(gActiveSequenceCount); S(gPendingEffectCount); S(gActivationSprites); S(gActivationCount);
    S(gActivationCounter); S(gSpriteActor); S(gSpriteEvents); S(gSpriteEventCount);
    S(gItemEnabled); S(gItemStock); S(gItemAltStock); S(gLeftIcon); S(gMiddleIcon); S(gRightIcon);
    S(gEffectCount); S(gEffectSpeed); S(gStatusFlag); S(gStatusLeft); S(gInventoryGrid); S(gSpriteSwitch); S(gSwitchSprite);
    S(gMapMode); S(gHeldSprite); S(gDifficultyDivisor);
#undef S
}
