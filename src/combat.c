#include <string.h>
#include "main.h"

const MonDef mondefs[NMONDEF] = {
    {"Rat", 1, ART_RAT, 0xFF, 0},
    {"Bat", 1, ART_BAT, 0xFF, 0},
    {"Skeleton", 2, ART_SKELETON, 0xFF, 0},
    {"Goblin", 2, ART_GOBLIN, 0xFF, 0},
    {"Ghoul", 3, ART_GHOUL, 0xFF, 0},
    {"Ooze", 4, ART_OOZE, 0xFF, 0},
    {"Wraith", 5, ART_WRAITH, 0xFF, 0},
    {"Gargoyle", 5, ART_DEMON, 0xFF, 0},
    {"Mimic", 6, ART_MIMIC, 0xFF, 0},
    {"Minotaur", 7, ART_MINOTAUR, 0xFF, 0},
    {"Lich", 8, ART_LICH, 0xFF, 0},
    {"Demon", 9, ART_DEMON, 0xFF, 0},
    {"Dragon", 10, ART_DRAGON, 0xFF, 0},
    {"Wolf", 1, ART_WOLF, MT_MON_WOLF, 1},
    {"Bandit", 2, ART_BANDIT, MT_MON_BANDIT, 1},
    {"Orc", 3, ART_GOBLIN, MT_MON_GOBLIN, 1},
    {"Troll", 4, ART_TROLL, MT_MON_TROLL, 1},
    {"Dark Knight", 5, ART_KNIGHT, MT_MON_KNIGHT, 1},
    {"Ettin", 6, ART_ETTIN, MT_MON_ETTIN, 1},
    {"Serpent", 4, ART_SERPENT, MT_MON_SERPENT, 2},
    {"Malvoth", 12, ART_LICH, MT_BOSS, 3},
};
// monster type each king wants slain
const u8 quest_mon[4] = {6, 9, 10, 12};

void spawn_mon(u8 slot, u8 type, u8 x, u8 y) {
    u8 l = mondefs[type].level;
    mons[slot].alive = 1;
    mons[slot].type = type;
    mons[slot].x = x; mons[slot].y = y;
    mons[slot].hp = (type == MON_BOSS) ? 450 : (u16)l * 12 + rnd(l * 6) + 6;
}

static void on_kill(u8 slot) {
    u8 t = mons[slot].type, l = mondefs[t].level, k;
    mons[slot].alive = 0;
    msg2("Killed ", mondefs[t].name);
    P.kills++;
    if (t == MON_BOSS) { won = 1; add_exp(2000); return; }
    add_exp((u16)l * 10 + 5);
    if (gmode == MODE_DUNGEON) {
        P.kills_hp += (u16)l * 6;
    } else {
        u16 g = rnd((u16)l * 8) + 1;
        P.coin += g; if (P.coin > 9999) P.coin = 9999;
        msg_num("Found ", g, " gold");
    }
    for (k = 0; k < 4; k++)
        if (quest_mon[k] == t && P.quest[k] == 1) {
            P.quest[k] = 2;
            msg("A deed done! Return to thy liege.");
            sfx(SFX_LEVEL);
        }
}

u8 player_attack(u8 slot) {
    u8 t = mons[slot].type, w = P.weapon;
    u8 roll = (u8)rnd(20) + 1 + level_of() / 2 + P.stat[S_AGI] / 6;
    u16 dmg;
    if (P.cls == C_THIEF || P.cls == C_FIGHTER) roll += 2;
    if (roll < 10 + mondefs[t].level) {
        sfx(SFX_MISS);
        msg2("Missed ", mondefs[t].name);
        return 0;
    }
    dmg = rnd(weapon_die[w]) + 1;
    if (w == 6) dmg += P.stat[S_AGI] / 4;          // bow
    else if (w == 7) dmg += P.stat[S_INT] / 4;     // staff
    else dmg += P.stat[S_STR] / 4;
    if (P.cls == C_FIGHTER) dmg += 2;
    sfx(SFX_HIT);
    {
        static char b[24];
        strcpy(b, "Hit "); strcat(b, mondefs[t].name); strcat(b, " ");
        strcat(b, num_str(dmg));
        msg(b);
    }
    if (mons[slot].hp <= dmg) { on_kill(slot); return 1; }
    mons[slot].hp -= dmg;
    return 0;
}

void monster_attack(u8 slot) {
    u8 t = mons[slot].type, l = mondefs[t].level;
    u8 roll = (u8)rnd(20) + 1 + l;
    u16 dmg;
    if (roll < 10 + P.armour * 2 + P.stat[S_AGI] / 8) {
        msg2(mondefs[t].name, " misses");
        return;
    }
    dmg = (t == MON_BOSS) ? rnd(30) + 12 : rnd((u16)l * 4) + l;
    sfx(SFX_HURT);
    {
        static char b[28];
        strcpy(b, mondefs[t].name); strcat(b, " hits "); strcat(b, num_str(dmg));
        msg(b);
    }
    lose_hp(dmg);
}

// can the current class cast this spell?
u8 spell_ok(u8 sp) {
    if (P.cls == C_WIZARD) return 1;
    if (P.cls == C_CLERIC) return sp != SP_KILL;
    return sp <= SP_LDOWN;   // prayer, missile and ladder spells for everyone
}

u8 cast_missile(u8 slot) {
    u16 dmg = rnd(P.stat[S_INT]) + P.stat[S_INT] / 2 + 4;
    u8 t = mons[slot].type;
    if (P.cls != C_WIZARD && rnd(2)) { sfx(SFX_MISS); msg("The missile fizzles"); return 0; }
    sfx(SFX_HIT);
    {
        static char b[24];
        strcpy(b, "Zap "); strcat(b, mondefs[t].name); strcat(b, " "); strcat(b, num_str(dmg));
        msg(b);
    }
    if (mons[slot].hp <= dmg) { on_kill(slot); return 1; }
    mons[slot].hp -= dmg;
    return 0;
}
