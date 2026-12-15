// Fate on the MiSTer: the weapons. The weapon animation (update_weapon_animation 0x29cd4:
// lower, raise, fire by the records of weapon_animation_tables.asm), the player's shot
// (fire_player_projectile 0x124a1: the hitscan, the three projectiles), the projectiles in
// flight (update_projectiles 0x13237) and their hits (apply_projectile_hit 0x13115), the
// health (adjust_status_value 0x1092e, adjust_player_status 0x29317). Translated from
// Fate-RE. (WindyCityJess, written with AI assistance)

#include "fate.h"

short gWeaponAction, gWeaponAnimState, gSelectedWeapon, gDisplayedWeapon, gWeaponTile, gCloseHitTile;
short gWeaponX, gWeaponY;
short gAlternateFireRequested, gPlayerAction;
static short gRequestedWeapon, gProjectileType, gProjectileFrame, gFrameDirection, gAnimationLimit;
static int gLastFrameTick;

// the weapon records: base, ready, lower start/end, primary start/end/fire/projectile,
// secondary start/end/fire/projectile
typedef struct { short base, ready, lower_start, lower_end, pri_start, pri_end, pri_fire, pri_proj, sec_start, sec_end, sec_fire, sec_proj; } weaponrec_t;
#define WEAPONS ((const weaponrec_t *)(fdata_weapon_animation_tables + FDATA_WEAPON_ANIMATION_TABLES_WEAPON_ANIMATION_RECORDS))
// the frame offsets: 24 pairs (x, y) per weapon slot, the first pair's x being the shared
// word before the table (0x12868): x = frame_x_offset, y = frame_y_offset
#define FRAME_OFFSETS ((const short *)(fdata_weapon_animation_tables + FDATA_WEAPON_ANIMATION_TABLES_WEAPON_FRAME_OFFSETS_AFTER_SHARED_WORD))

static void compute_weapon_offsets(void)
{
    int frame, idx;
    if (gDisplayedWeapon) frame = gWeaponTile - WEAPONS[gDisplayedWeapon].base;
    else frame = gWeaponTile - 0x41d;
    idx = gDisplayedWeapon * 24 + frame;
    if (idx < 0 || idx >= 8 * 24) { gWeaponX = gWeaponY = 0; return; }
    // the table starts with the y of frame 0 of slot 0; its x is the word before (0x12868)
    gWeaponY = FRAME_OFFSETS[idx * 2];
    gWeaponX = idx == 0 ? 0 : FRAME_OFFSETS[idx * 2 - 1];
}

void update_weapon_animation(void)
{
    int tick = 0;
    if (gGameClock - gLastFrameTick > 6) { gLastFrameTick = gGameClock; tick = 1; }
    if (gWeaponAnimState == 0) {
        gRequestedWeapon = (short)INPUT_WEAPON(gInput[gLocalPlayer].actions);
        if (gRequestedWeapon != gSelectedWeapon) {
            // lower the current weapon
            gWeaponTile = WEAPONS[gSelectedWeapon].lower_start;
            gAnimationLimit = WEAPONS[gSelectedWeapon].lower_end;
            gDisplayedWeapon = gSelectedWeapon;
            gWeaponAnimState = 1;
            gFrameDirection = gWeaponTile > gAnimationLimit ? -1 : 0;
        } else if (gWeaponAction == 1 || (gWeaponAction == 2 && WEAPONS[gRequestedWeapon].sec_start)) {
            const weaponrec_t *w = &WEAPONS[gRequestedWeapon];
            gDisplayedWeapon = gRequestedWeapon;
            if (gWeaponAction == 1) {
                gWeaponTile = w->pri_start; gAnimationLimit = w->pri_end; gProjectileFrame = w->pri_fire; gProjectileType = w->pri_proj;
            } else {
                gWeaponTile = w->sec_start; gAnimationLimit = w->sec_end; gProjectileFrame = w->sec_fire; gProjectileType = w->sec_proj;
            }
            gWeaponAnimState = 4;
            gWeaponAction = 0;
            gFrameDirection = gWeaponTile > gAnimationLimit ? -1 : 0;
            if (gProjectileFrame == gWeaponTile) fire_player_projectile(gProjectileType);
        }
    } else if (gWeaponAnimState == 1) {
        // lowering
        if (gFrameDirection == 0) {
            if (gWeaponTile >= gAnimationLimit) gWeaponAnimState = 2;
            else if (tick) gWeaponTile++;
        } else {
            if (gWeaponTile <= gAnimationLimit) gWeaponAnimState = 2;
            else if (tick) gWeaponTile--;
        }
    } else if (gWeaponAnimState == 2) {
        // the new weapon rises
        gWeaponAnimState = 3;
        gDisplayedWeapon = gRequestedWeapon;
        gWeaponTile = WEAPONS[gRequestedWeapon].base;
        gAnimationLimit = WEAPONS[gRequestedWeapon].ready;
        gFrameDirection = gWeaponTile > gAnimationLimit ? -1 : 0;
    } else if (gWeaponAnimState == 3) {
        if (gFrameDirection == 0) {
            if (gWeaponTile >= gAnimationLimit) { gSelectedWeapon = gRequestedWeapon; gWeaponAnimState = 0; }
            else if (tick) gWeaponTile++;
        } else {
            if (gWeaponTile <= gAnimationLimit) { gSelectedWeapon = gRequestedWeapon; gWeaponAnimState = 0; }
            else if (tick) gWeaponTile--;
        }
    } else if (gWeaponAnimState == 4 && tick) {
        // firing
        if (gFrameDirection == 0) {
            if (gWeaponTile < gAnimationLimit) {
                gWeaponTile++;
                if (gWeaponTile == gProjectileFrame) fire_player_projectile(gProjectileType);
            } else {
                gDisplayedWeapon = gRequestedWeapon;
                gWeaponTile = WEAPONS[gRequestedWeapon].ready;
                gWeaponAnimState = 0;
            }
        } else {
            if (gWeaponTile > gAnimationLimit) {
                gWeaponTile--;
                if (gWeaponTile == gProjectileFrame) fire_player_projectile(gProjectileType);
            } else {
                gWeaponAnimState = 0;
                gDisplayedWeapon = gRequestedWeapon;
                gWeaponTile = WEAPONS[gRequestedWeapon].ready;
            }
        }
    }
    compute_weapon_offsets();
}

// fire_player_projectile: type 0 is the punch (melee_trigger on the next step), 1 the
// rocket, 2 the heavy machine gun's burst, 3 the armor machine gun's
void fire_player_projectile(short type)
{
    fateplayer_t *pl = &gPlayer[0];
    int vx, vy, vz, ax, ay, hitx, hity, hitz, dist, x, y, z, immediate = 0;
    short hitsect, hitwall, hitspr, sect = -1, s;
    static const short kSound[4] = { 0, 0x1b, 0x2e, 0x40 }, kTile[4] = { 0, 0x31d, 0x30b, 0x302 }, kLotag[4] = { 0, 0x100, 0xa00, 0x100 };

#ifdef MISTER_HYBRID
    misterrumble(0, type == 0 ? 110 : 160, type == 0 ? 90 : 120); // MiSTer: the punch, the weapon (2026-12-02)
#endif
    if (type == 0) { gAlternateFireRequested = 1; return; }
    gPlayerAction = 2;
    vx = sintable[(pl->ang + 512) & 2047] >> 5;
    vy = sintable[pl->ang & 2047] >> 5;
    vz = (100 - pl->horiz) << 6;
    x = pl->x; y = pl->y;
    if (gSelectedWeapon == 3) {
        ax = sintable[(pl->ang + 0x20f) & 2047] >> 5;
        ay = sintable[(pl->ang + 0xf) & 2047] >> 5;
    } else { ax = vx; ay = vy; }
    if (type >= 1 && type <= 3) gItemStock[gSelectedWeapon]--;
    hitscan(x, y, pl->z + 0x800, pl->sect, vx, vy, vz, &hitsect, &hitwall, &hitspr, &hitx, &hity, &hitz, 0xffff0030);
    dist = ksqrt((hitx - x) * (hitx - x) + (hity - y) * (hity - y));
    if (dist < 0x400 && hitspr != -1) {
        immediate = 1;
        x = hitx; y = hity; z = hitz;
    } else {
        z = pl->z + 0x800;
        if (dist >= 0x200) { x += ax; y += ay; }
        z += vz;
        dist = ksqrt(vx * vx + vy * vy);
    }
    updatesector(x, y, &sect);
    if (sect < 0) return;
    play_sound(kSound[type], 0, 0, 0);
    s = (short)insertsprite(sect, 0);
    if (s < 0) return;
    sprite[s].x = x; sprite[s].y = y; sprite[s].z = z;
    sprite[s].cstat = 0x80; sprite[s].shade = -64; sprite[s].pal = 0; sprite[s].clipdist = 0;
    sprite[s].xrepeat = sprite[s].yrepeat = 8; sprite[s].xoffset = sprite[s].yoffset = 0;
    sprite[s].picnum = kTile[type]; sprite[s].ang = 0; sprite[s].owner = 1;
    sprite[s].lotag = kLotag[type]; sprite[s].hitag = 0; sprite[s].extra = 0;
    sprite[s].xvel = (short)vx; sprite[s].yvel = (short)vy; sprite[s].zvel = (short)vz;
    gOldSpritePos[s][0] = x; gOldSpritePos[s][1] = y; gOldSpritePos[s][2] = z;
    gSpriteActor[s] = -1;
    if (immediate) {
        if (dist > 0x2bc) { sprite[s].x -= vx; sprite[s].y -= vy; sprite[s].z -= vz; }
        apply_projectile_hit(hitspr, s);
        start_sequence(s);
        return;
    }
    if (gProjectileCount + 1 > 511) { fate_report_error("Too many projectiles"); return; }
    gProjectiles[++gProjectileCount] = s;
}

// apply_projectile_hit: what a projectile does to the thing it hit
void apply_projectile_hit(short target, short projectile)
{
    int damage = 0, lotag = sprite[projectile].lotag;
    short a = gSpriteActor[target];
    if (lotag == 0x100) damage = -200;
    else if (lotag == 0xa00) damage = -125;
    else if (lotag == 0x3000) damage = -300;
    else if (lotag == 0x4200) damage = -25;
    if (a != -1) {
        buildprintf("fate: hit actor %d (sprite %d, tile %d) by %s lotag 0x%x: health %d -> %d%c", a, target, sprite[target].picnum,
            sprite[projectile].owner == 1 ? "the player" : "an actor", lotag, gActorHealth[a], gActorHealth[a] + damage, 10);   // Jess, 2026-12-04: shots seem to do no damage (the newline as %c: no backslash in this edit)
        gActorHealth[a] = (short)(gActorHealth[a] + damage);
        if (gActorHealth[a] <= 0) {
            sprite[target].z = sector[sprite[target].sectnum].floorz;
            sprite[target].cstat = 0;
            sprite[target].xrepeat *= 2;
            gActorKind[a] = 3;
            start_sequence(target);
        } else
            gActorKind[a] = sprite[projectile].owner == 1 ? 5 : 4;
        return;
    }
    if (target == gPlayer[0].spr) adjust_status_value(damage);
    else if (gButtonLatchDisabled == sprite[target].picnum) { gButtonLatchDisabled = 0; gMapMode = 0; }
    start_sequence(target);
}

// update_projectiles: the projectiles fly, hit walls, sprites and the player
void update_projectiles(void)
{
    int i;
    for (i = 1; i <= gProjectileCount; i++) {
        short s = gProjectiles[i];
        spritetype *sp = &sprite[s];
        int ox = sp->x, oy = sp->y, oz = sp->z, hit;
        short osect = sp->sectnum;
        hit = move_sprite(s, (sp->xvel * gTicksPerStep) << 12, (sp->yvel * gTicksPerStep) << 12, (sp->zvel * gTicksPerStep) >> 2, 0x10, 0x10, 1);
        // a sprite of the shot's own side (the player's shot at his own sprite, an actor's shot at another actor: it
        // starts inside its shooter) does not stop it: the step again from where it was, against the walls alone
        if ((hit & 0xffff) >= 0xc000 && (((hit & 0xffff) - 0xc000 == gPlayer[0].spr) == (sp->owner == 1))) {
            sp->x = ox; sp->y = oy; sp->z = oz;
            if (sp->sectnum != osect) changespritesect(s, osect);
            hit = move_sprite(s, (sp->xvel * gTicksPerStep) << 12, (sp->yvel * gTicksPerStep) << 12, (sp->zvel * gTicksPerStep) >> 2, 0x10, 0x10, 3);
        }
        if (!(short)hit) continue;
        if (sp->owner == 1) {
            // the player's own shot (projectile_update.asm): it flies on through his sprite, and a hit within
            // 0x100 of him hurts him (the rocket at a wall in his face). An actor's shot that hits his sprite
            // goes the way of every sprite hit below, apply_projectile_hit -> adjust_status_value (the port
            // had this test the other way round: "enemy shots on player cause no damage", Jess, 2026-12-04)
            int dx, dy;
            if ((hit & 0xffff) >= 0xc000 && (hit & 0xffff) - 0xc000 == gPlayer[0].spr) continue;
            dx = sp->x - gPlayer[0].x; dy = sp->y - gPlayer[0].y;
            if (ksqrt(dx * dx + dy * dy) < 0x100) {
                gPlayer[0].hittimer = -50;
                gPlayer[0].hitx = -dx << 14; gPlayer[0].hity = -dy << 14;
                adjust_status_value(-350);
                if (gPlayer[0].mode != 2) {
                    if (gSelectedWeapon == 1) gCloseHitTile = 0x323;
                    else if (gSelectedWeapon == 2 || gSelectedWeapon == 3) gCloseHitTile = 0x327;
                }
            }
        }
        // out of the list; the sprite stays half a step back
        gProjectiles[i] = gProjectiles[gProjectileCount];
        gProjectileCount--;
        sp->x -= (sp->x - ox) >> 1; sp->y -= (sp->y - oy) >> 1; sp->z -= (sp->z - oz) >> 1;
        changespritesect(s, osect);
        if ((hit & 0xffff) >= 0xc000) {
            short t = (short)((hit & 0xffff) - 0xc000);
            if ((sprite[t].lotag & 255) == 4) dispatch_hit_event(sprite[t].hitag & 255);
            apply_projectile_hit(t, s);
        } else if ((hit & 0xffff) < 0x8000 && gPlayer[0].z < sp->z)
            sp->extra |= 0x2000;
        if (gCloseHitTile) remove_sprite(s);
        else start_sequence(s);
        i--;
    }
}

// adjust_status_value: the health, scaled by the difficulty; armor takes half of a loss
int adjust_status_value(int delta)
{
    int d;
    if (delta < 0 && gPlayer[0].health < 0) { if (gPlayer[0].health < -1) gPlayer[0].health = -1; return gPlayer[0].health; }
    d = delta / (gDifficultyDivisor < 1 ? 1 : gDifficultyDivisor);
#ifdef MISTER_HYBRID
    if (d < 0 && gPlayer[0].health > 0) { // MiSTer: hit, harder for a bigger one (health runs to 999)
        int strong = 90 - d / 3;
        misterrumble(strong > 255 ? 255 : strong, 60, 220);
    }
#endif
    if (gStatusLeft > 0 && d < 0) {
        gPlayer[0].health += d >> 1;
        gStatusLeft = (short)(gStatusLeft + (d >> 1));
        if (gStatusLeft < 0) gStatusLeft = 0;
    } else
        gPlayer[0].health += d;
    if (gPlayer[0].health > 999) gPlayer[0].health = 999;
    if (gPlayer[0].health < -1) gPlayer[0].health = -1;
    return gPlayer[0].health;
}

// adjust_player_status: a player's health; death turns his sprite into the corpse (0x71)
int adjust_player_status(short p, int delta)
{
    fateplayer_t *pl = &gPlayer[p];
    if (pl->health > 0) {
        pl->health += delta;
        if (pl->health > 999) pl->health = 999;
        if (pl->health <= 0) {
            int pos[2] = { pl->x, pl->y };
            pl->health = -1;
            play_positioned_sound(0x514, (krand() & 0x7f) + 0xfc0, 0x100, pos, 1);
            sprite[pl->spr].picnum = 0x71;
        }
    }
    return pl->health <= 0;
}

// refresh_inventory: the highest weapon with ammo becomes the selection
void refresh_inventory(void)
{
    int i;
    for (i = 7; i >= 0; i--)
        if (gItemEnabled[i] == 1 && (gItemStock[i] > 0 || gItemAltStock[i] > 0)) { gSelection = i; return; }
    gSelection = 0;
}

// The saved game (fsave.c, 2026-12-07): this file's state, written or read by io in this order
void fweapon_state(fate_io_t io)
{
#define S(v) io(&(v), sizeof(v))
    S(gWeaponAction); S(gWeaponAnimState); S(gSelectedWeapon); S(gDisplayedWeapon); S(gWeaponTile); S(gCloseHitTile);
    S(gWeaponX); S(gWeaponY); S(gAlternateFireRequested); S(gPlayerAction);
    S(gRequestedWeapon); S(gProjectileType); S(gProjectileFrame); S(gFrameDirection); S(gAnimationLimit); S(gLastFrameTick);
#undef S
}
