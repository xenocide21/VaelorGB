#include <string.h>
#include "main.h"

Player P;
Mon mons[MAXMON];
static u8 food_ctr;
u8 gmode, place_id, dead, won;


const char *const stat_names[6] = {"Strength", "Agility", "Stamina", "Charisma", "Wisdom", "Intellect"};
const char *const race_names[4] = {"Human", "Elf", "Dwarf", "Halfling"};
const char *const class_names[4] = {"Fighter", "Cleric", "Wizard", "Thief"};
const char *const weapon_names[NWEAP] = {"Hands", "Dagger", "Mace", "Axe", "Sword", "Greatsword", "Bow", "Staff"};
const u8 weapon_die[NWEAP] = {2, 4, 6, 8, 10, 14, 8, 6};
const char *const armour_names[NARM] = {"Skin", "Leather", "Chain mail", "Plate mail"};
const char *const spell_names[NSPELL] = {"Prayer", "Missile", "Ladder Up", "Ladder Down", "Heal", "Kill"};

u16 rnd(u16 n) { return n ? randw() % n : 0; }
u8 level_of(void) { return (u8)(P.exp / 250) + 1; }

u8 price(u16 base, u16 *out) {
    u16 p = base * (u16)(60 - P.stat[S_CHA]) / 45;
    if (p < 1 && base) p = 1;
    *out = p;
    return P.coin >= p;
}

void add_exp(u16 e) {
    u8 before = level_of();
    P.exp = (P.exp + e > 9999) ? 9999 : P.exp + e;
    if (level_of() > before) { msg_num("Thou art now level ", level_of(), "!"); sfx(SFX_LEVEL); }
    draw_hud();
}

void lose_hp(u16 d) {
    if (P.hp <= d) { P.hp = 0; dead = 1; }
    else P.hp -= d;
    draw_hud();
}

void eat(u8 per) {
    if (++food_ctr < per) return;
    food_ctr = 0;
    if (P.food) { P.food--; if (P.food == 10) msg("Thy food runs low!"); }
    else { msg("Starving!"); lose_hp(5); }
    draw_hud();
}

// ------------------------------------------------------------ ztats / ready / cast
static char lbuf[8][20];
static const char *lptr[8];

static void line(u8 y, const char *a, u16 v) {
    put_text(2, y, a);
    put_num(14, y, v, 4);
}
void ztats(void) {
    u8 i, y;
    box(0, 0, 20, 14);
    put_text(2, 1, P.name);
    put_text(2, 2, "Lvl"); put_text(5, 2, num_str(level_of()));
    put_text(8, 2, race_names[P.race]);
    put_text(2, 3, P.sex ? "Female " : "Male "); put_text(9, 3, class_names[P.cls]);
    for (i = 0; i < 6; i++) line(4 + i, stat_names[i], P.stat[i]);
    put_text(2, 10, "Shards"); put_num(14, 10, (P.shards & 1) + ((P.shards >> 1) & 1) + ((P.shards >> 2) & 1) + ((P.shards >> 3) & 1), 4);
    put_text(2, 11, "Kills"); put_num(14, 11, P.kills, 4);
    put_text(2, 12, "A:more");
    if (!(wait_key() & J_A)) return;
    box(0, 0, 20, 14);
    put_text(2, 1, "Wpn:"); put_text(7, 1, weapon_names[P.weapon]);
    put_text(2, 2, "Arm:"); put_text(7, 2, armour_names[P.armour]);
    y = 3;
    for (i = 1; i < NWEAP && y < 8; i++) if (P.weapons[i]) { put_text(3, y, weapon_names[i]); put_num(15, y, P.weapons[i], 2); y++; }
    for (i = 1; i < NARM && y < 9; i++) if (P.armours[i]) { put_text(3, y, armour_names[i]); put_num(15, y, P.armours[i], 2); y++; }
    for (i = 1; i < NSPELL && y < 12; i++) if (P.spells[i]) { put_text(3, y, spell_names[i]); put_num(15, y, P.spells[i], 2); y++; }
    if (P.horse) { put_text(3, y, "Horse"); y++; }
    if (P.raft && y < 13) { put_text(3, y, "Raft"); }
    wait_any();
}

u8 can_weapon(u8 w) {
    if (P.cls == C_WIZARD) return w == 0 || w == 1 || w == 7;
    if (P.cls == C_CLERIC) return w <= 2 || w == 7;
    if (P.cls == C_THIEF) return w != 5;
    return 1;
}
u8 can_armour(u8 a) {
    if (P.cls == C_WIZARD) return a <= 1;
    if (P.cls == C_THIEF) return a <= 2;
    return 1;
}

void ready_menu(void) {
    u8 map[8], n = 0, i, s;
    static const char *const what[2] = {"Weapon", "Armour"};
    s = menu("Ready", what, 2, 0);
    if (s == 0) {
        for (i = 0; i < NWEAP; i++) if (i == 0 || P.weapons[i]) { lptr[n] = weapon_names[i]; map[n++] = i; }
        s = menu("Weapon", lptr, n, 0);
        if (s == 0xFF) return;
        if (!can_weapon(map[s])) { msg2(class_names[P.cls], "s can't use that!"); return; }
        P.weapon = map[s];
        msg2("Ready ", weapon_names[P.weapon]);
    } else if (s == 1) {
        for (i = 0; i < NARM; i++) if (i == 0 || P.armours[i]) { lptr[n] = armour_names[i]; map[n++] = i; }
        s = menu("Armour", lptr, n, 0);
        if (s == 0xFF) return;
        if (!can_armour(map[s])) { msg2(class_names[P.cls], "s can't wear that!"); return; }
        P.armour = map[s];
        msg2("Wear ", armour_names[P.armour]);
    }
}

// returns chosen spell (already paid for) or 0xFF
u8 cast_menu(void) {
    u8 map[NSPELL], n = 0, i, s;
    for (i = 0; i < NSPELL; i++)
        if (i == 0 || P.spells[i]) {
            strcpy(lbuf[n], spell_names[i]);
            if (i) { strcat(lbuf[n], " x"); strcat(lbuf[n], num_str(P.spells[i])); }
            lptr[n] = lbuf[n]; map[n++] = i;
        }
    s = menu("Cast", lptr, n, 0);
    if (s == 0xFF) return 0xFF;
    s = map[s];
    if (!spell_ok(s)) { msg2(class_names[P.cls], "s can't cast that"); return 0xFF; }
    if (s) P.spells[s]--;
    msg2("Cast ", spell_names[s]);
    return s;
}

void main(void) {
    gfx_init();
    ENABLE_RAM_MBC5;
    for (;;) {
        u8 s;
        dead = won = 0;
        memset(mons, 0, sizeof mons);
        log_clear();
        s = title_screen();
        if (s == 1) { if (!load_game()) continue; msg("Welcome back!"); }
        else { chargen(); msg2("Welcome, ", P.name); msg("Seek thy king!"); }
        world_loop();
        end_screen(won);
    }
}

