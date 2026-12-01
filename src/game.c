#pragma bank 3
#include <string.h>
#include "main.h"

static const u16 weapon_price[NWEAP] = {0, 10, 40, 80, 150, 300, 120, 60};
static const u16 armour_price[NARM] = {0, 50, 120, 260};
static const u16 spell_price[NSPELL] = {0, 15, 25, 25, 30, 80};

static const char *const town_names[4] = {"Ashford", "Brightwater", "Coldmere", "Dunhollow"};
static const char *const castle_names[4] = {"Castle Aldric", "Castle Berengar", "Castle Cyra", "Castle Dolan"};
static const char *const king_names[4] = {"Lord Aldric", "King Berengar", "Queen Cyra", "Lord Dolan"};
static const char *const land_names[5] = {"Lands of Aldric", "Berengar's Reach", "Cyra's Vale", "Dolan's March", "The Sky Isle"};
extern const u8 quest_mon[4];
static const char *const pillar_names[4] = {"Pillar of Might", "Pillar of Grace", "Pillar of Wisdom", "Pillar of Insight"};
static const u8 pillar_stat[4] = {S_STR, S_AGI, S_WIS, S_INT};

static const char *const rumors[] = {
    "The kings each crave a deed of blood.",
    "Four shards of light open the Sky Tower.",
    "Deeper dungeons hold richer gold.",
    "A raft will carry thee across the sea.",
    "The old pillars grant power to the worthy.",
    "Wraiths haunt the fifth depth and below.",
    "Minotaurs roam the seventh depth.",
    "Liches lurk from the eighth depth down.",
    "Dragons sleep at the tenth depth.",
    "Kings trade hit points for gold.",
    "Slay foes below; gain hit points on return.",
    "Only wizards may cast Kill.",
};
#define NRUMORS 12
static const char *const chatter[] = {
    "Good day, traveler!", "Beware the dark knights.", "The pub has the best gossip.",
    "Food is life on the road.", "Hast thou seen the Sky Tower?", "Malvoth watches us all...",
};

static char lbuf[8][20];
static const char *lptr[8];

static void prayer_or_heal(u8 s) {
    if (s == SP_HEAL) { P.hp += 50 + P.stat[S_WIS]; msg("Thou art healed"); sfx(SFX_LEVEL); }
    else if (P.hp < 50) { P.hp += 30 + rnd(20); msg("Thy prayer is heard"); sfx(SFX_LEVEL); }
    else msg("No answer...");
    draw_hud();
}

// ------------------------------------------------------------ world

static s8 wdelta(u8 a, u8 b) { // wrapped a-b in -32..31
    s8 d = (s8)((a - b) & 63);
    return d >= 32 ? d - 64 : d;
}
static u8 feature_at(u8 x, u8 y) {
    u8 i;
    for (i = 0; i < NUM_FEATURES; i++) if (features[i * 4] == x && features[i * 4 + 1] == y) return i;
    return 0xFF;
}
static u8 island_here(void) {
    if (P.x >= 28 && P.x <= 36 && P.y >= 28 && P.y <= 36) return 4;
    return (P.x >= 32) + ((P.y >= 32) << 1);
}
static u8 mon_at(u8 x, u8 y) {
    u8 i;
    for (i = 0; i < MAXMON; i++) if (mons[i].alive && mons[i].x == x && mons[i].y == y) return i;
    return 0xFF;
}

void world_draw(void) {
    u8 cx, cy, wx, wy, m, t;
    for (cy = 0; cy < VH; cy++)
        for (cx = 0; cx < VW; cx++) {
            wx = (P.x + cx - PCX) & 63; wy = (P.y + cy - PCY) & 63;
            t = world_at(wx, wy);
            if (cx == PCX && cy == PCY) t = (t == T_WATER) ? MT_PLAYER_RAFT : (P.horse ? MT_PLAYER_HORSE : MT_PLAYER);
            else if ((m = mon_at(wx, wy)) != 0xFF) t = mondefs[mons[m].type].mt;
            vp_cell(cx, cy, t);
        }
    vp_end();
}

static u8 land_ok(u8 t) { return t == T_GRASS || t == T_FOREST; }

static void world_monsters(void) {
    u8 i, alive = 0;
    for (i = 0; i < MAXMON && !dead; i++) {
        s8 dx, dy; u8 ax, ay, nx, ny, t, sea;
        if (!mons[i].alive) continue;
        alive++;
        dx = wdelta(P.x, mons[i].x); dy = wdelta(P.y, mons[i].y);
        ax = dx < 0 ? -dx : dx; ay = dy < 0 ? -dy : dy;
        if (ax + ay > 11) { mons[i].alive = 0; continue; }
        if (ax + ay == 1) { monster_attack(i); continue; }
        if (ax + ay > 8 || rnd(4) == 0) continue;
        sea = mondefs[mons[i].type].where == 2;
        nx = mons[i].x; ny = mons[i].y;
        if (ax >= ay) nx = (nx + (dx > 0 ? 1 : -1)) & 63; else ny = (ny + (dy > 0 ? 1 : -1)) & 63;
        t = world_at(nx, ny);
        if ((sea ? t == T_WATER : land_ok(t)) && mon_at(nx, ny) == 0xFF && !(nx == P.x && ny == P.y)) {
            mons[i].x = nx; mons[i].y = ny;
        } else {
            nx = mons[i].x; ny = mons[i].y;
            if (ax < ay && dx) nx = (nx + (dx > 0 ? 1 : -1)) & 63; else if (dy) ny = (ny + (dy > 0 ? 1 : -1)) & 63;
            t = world_at(nx, ny);
            if ((sea ? t == T_WATER : land_ok(t)) && mon_at(nx, ny) == 0xFF && !(nx == P.x && ny == P.y)) {
                mons[i].x = nx; mons[i].y = ny;
            }
        }
    }
    // spawn
    if (alive < 3 && rnd(100) < 9) {
        s8 dx = (s8)rnd(11) - 5, dy = (s8)rnd(9) - 4;
        u8 x, y, t, slot, isl = island_here();
        if (rnd(2)) dx = rnd(2) ? 5 : -5; else dy = rnd(2) ? 4 : -4;
        x = (P.x + dx) & 63; y = (P.y + dy) & 63;
        t = world_at(x, y);
        for (slot = 0; slot < MAXMON && mons[slot].alive; slot++);
        if (slot < MAXMON && mon_at(x, y) == 0xFF && isl < 4) {
            if (land_ok(t)) spawn_mon(slot, 13 + isl + (u8)rnd(3), x, y);
            else if (t == T_WATER && rnd(3) == 0) spawn_mon(slot, 19, x, y);
        }
    }
}

static void show_here(void) {
    u8 f = feature_at(P.x, P.y), t, id;
    if (f == 0xFF) return;
    t = features[f * 4 + 2]; id = features[f * 4 + 3];
    if (t == T_TOWN) msg2("Town of ", town_names[id]);
    else if (t == T_CASTLE) msg(castle_names[id]);
    else if (t == T_DUNGEON) msg("A dungeon entrance");
    else if (t == T_SIGN) msg(pillar_names[id]);
    else if (t == T_TOWER) msg("The Sky Tower!");
    msg("(A) to enter");
}

static void interior_loop(u8 kind, u8 id);

static void touch_pillar(u8 id) {
    if (P.signs & (1 << id)) { msg("The pillar is silent."); return; }
    P.signs |= 1 << id;
    P.stat[pillar_stat[id]] += 5;
    msg2(pillar_names[id], " grants thee power!");
    msg2("+5 ", stat_names[pillar_stat[id]]);
    sfx(SFX_LEVEL);
}

static void world_frame(void) {
    draw_frame(land_names[island_here()]);
    world_draw();
}

static u8 enter_feature(void) {
    u8 f = feature_at(P.x, P.y), t, id;
    if (f == 0xFF) return 0;
    t = features[f * 4 + 2]; id = features[f * 4 + 3];
    if (t == T_SIGN) { touch_pillar(id); return 1; }
    if (t == T_TOWER && P.shards != 0x0F) { msg("A force bars thy way. Four Shards are needed."); return 1; }
    memset(mons, 0, sizeof mons);
    if (t == T_DUNGEON) { dungeon_enter(id); dungeon_loop(); }
    else interior_loop(t == T_TOWN ? MODE_TOWN : (t == T_CASTLE ? MODE_CASTLE : MODE_TOWER), id);
    memset(mons, 0, sizeof mons);
    gmode = MODE_WORLD;
    if (!dead && !won) world_frame();
    return 1;
}

static void world_command(void) {
    static const char *const items[] = {"Attack", "Cast", "Ready", "Ztats", "Pass", "Save"};
    u8 s = menu("Command", items, 6, 0), k, i, r;
    s8 dx = 0, dy = 0;
    world_draw();
    if (s == 0 || s == 1) {
        u8 sp = 0;
        if (s == 1) {
            sp = cast_menu(); world_draw();
            if (sp == 0xFF) return;
            if (sp == SP_PRAYER || sp == SP_HEAL) { prayer_or_heal(sp); goto turn; }
            if (sp != SP_MISSILE && sp != SP_KILL) { msg("Nothing happens here."); goto turn; }
        }
        msg("Direction?");
        k = wait_key();
        if (k & J_UP) dy = -1; else if (k & J_DOWN) dy = 1; else if (k & J_LEFT) dx = -1; else if (k & J_RIGHT) dx = 1;
        else return;
        r = (s == 1) ? 4 : (P.weapon == 6 ? 3 : 1);
        for (i = 1; i <= r; i++) {
            u8 m = mon_at((P.x + dx * i) & 63, (P.y + dy * i) & 63);
            if (m != 0xFF) {
                if (s == 0) player_attack(m);
                else if (sp == SP_MISSILE) cast_missile(m);
                else { if (rnd(30) < P.stat[S_INT]) { mons[m].hp = 1; player_attack(m); } else msg("The spell fails"); }
                goto turn;
            }
        }
        msg("Nothing there");
    } else if (s == 2) { ready_menu(); world_draw(); return; }
    else if (s == 3) { ztats(); world_frame(); return; }
    else if (s == 4) { msg("Pass"); }
    else if (s == 5) { save_game(); msg("Game saved."); sfx(SFX_BUY); return; }
    else return;
turn:
    P.turns++;
    world_monsters();
    world_draw();
}

void world_loop(void) BANKED {
    u8 k;
    gmode = MODE_WORLD;
    world_frame();
    while (!dead && !won) {
        s8 dx = 0, dy = 0;
        k = get_move_key();
        if (k & J_UP) dy = -1; else if (k & J_DOWN) dy = 1; else if (k & J_LEFT) dx = -1; else if (k & J_RIGHT) dx = 1;
        if (dx || dy) {
            u8 nx = (P.x + dx) & 63, ny = (P.y + dy) & 63, t = world_at(nx, ny), m = mon_at(nx, ny);
            u8 old_isl = island_here();
            if (m != 0xFF) player_attack(m);
            else if (t == T_MOUNT) { msg("Mountains block thy way"); sfx(SFX_BUMP); continue; }
            else if (t == T_WATER && !P.raft) { msg("Thou needst a raft"); sfx(SFX_BUMP); continue; }
            else {
                P.x = nx; P.y = ny;
                msg(dy < 0 ? "North" : dy > 0 ? "South" : dx > 0 ? "East" : "West");
                eat(t == T_FOREST ? 1 : (P.horse || t == T_WATER) ? 3 : 2);
                show_here();
                if (island_here() != old_isl) set_title(land_names[island_here()]);
            }
            P.turns++;
            world_monsters();
            world_draw();
        } else if (k & J_A) {
            if (!enter_feature()) world_command();
        } else if (k & J_START) { ztats(); world_frame(); }
        else if (k & J_SELECT) { msg("Pass"); P.turns++; world_monsters(); world_draw(); }
    }
}

// ------------------------------------------------------------ interiors
const u8 *imap;
u8 ipx, ipy;
u8 npc_x[12], npc_y[12], npc_k[12], nnpc;

static u8 icell(u8 x, u8 y) { return imap[(u16)y * 20 + x]; }
static u8 npc_at(u8 x, u8 y) {
    u8 i;
    for (i = 0; i < nnpc; i++) if (npc_x[i] == x && npc_y[i] == y) return i;
    return 0xFF;
}
static u8 imt(u8 c) {
    if (c == I_FLOOR) return MT_FLOOR;
    if (c == I_WALL) return MT_WALL;
    if (c == I_COUNTER) return MT_COUNTER;
    if (c == I_CARPET) return MT_CARPET;
    if (c == I_WATER) return MT_WATER;
    if (c == I_TREE) return MT_FOREST;
    if (c >= I_KING) return MT_KING;
    if (c >= I_SIGN) return MT_SIGN_WEAPON + (c - I_SIGN);
    return MT_MERCHANT;
}
void interior_draw(void) {
    u8 cx, cy, x, y, camx, camy, n, t;
    camx = ipx < PCX ? 0 : (ipx - PCX > 20 - VW ? 20 - VW : ipx - PCX);
    camy = ipy < PCY ? 0 : (ipy - PCY > 13 - VH ? 13 - VH : ipy - PCY);
    for (cy = 0; cy < VH; cy++)
        for (cx = 0; cx < VW; cx++) {
            x = camx + cx; y = camy + cy;
            if (x == ipx && y == ipy) t = MT_PLAYER;
            else if (gmode == MODE_TOWER && mons[0].alive && mons[0].x == x && mons[0].y == y) t = MT_BOSS;
            else if ((n = npc_at(x, y)) != 0xFF) t = npc_k[n] == 1 ? MT_GUARD : MT_FOLK;
            else t = imt(icell(x, y));
            vp_cell(cx, cy, t);
        }
    vp_end();
}

static u8 walkable(u8 c) { return c == I_FLOOR || c == I_CARPET; }

static void shop(u8 id);
static void king(u8 id);

static void interior_npcs(void) {
    u8 i;
    for (i = 0; i < nnpc; i++) {
        u8 d = rnd(6), nx = npc_x[i], ny = npc_y[i];
        if (d == 0) nx++; else if (d == 1) nx--; else if (d == 2) ny++; else if (d == 3) ny--; else continue;
        if (nx >= 20 || ny >= 13) continue;
        if (walkable(icell(nx, ny)) && npc_at(nx, ny) == 0xFF && !(nx == ipx && ny == ipy)) { npc_x[i] = nx; npc_y[i] = ny; }
    }
    if (gmode == MODE_TOWER && mons[0].alive) {
        s8 dx = (s8)ipx - (s8)mons[0].x, dy = (s8)ipy - (s8)mons[0].y;
        u8 ad = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (ad == 1) monster_attack(0);
        else if (ad <= 5 && rnd(5) == 0) {
            u16 d = 10 + rnd(20);
            msg("Malvoth hurls a bolt!"); sfx(SFX_HURT); lose_hp(d);
        } else {
            u8 nx = mons[0].x, ny = mons[0].y;
            if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) nx += dx > 0 ? 1 : -1; else ny += dy > 0 ? 1 : -1;
            if (nx < 20 && ny < 13 && walkable(icell(nx, ny)) && !(nx == ipx && ny == ipy)) { mons[0].x = nx; mons[0].y = ny; }
        }
    }
}

static void interior_loop(u8 kind, u8 id) {
    const u8 *sp;
    u8 k, i;
    gmode = kind; place_id = id;
    nnpc = 0;
    if (kind == MODE_TOWN) { imap = map_town; sp = spawn_town; ipx = 0; ipy = 6; draw_frame(town_names[id]); }
    else if (kind == MODE_CASTLE) { imap = map_castle; sp = spawn_castle; ipx = 9; ipy = 12; draw_frame(castle_names[id]); }
    else { imap = map_tower; sp = spawn_tower; ipx = 9; ipy = 12; draw_frame("The Sky Tower"); }
    for (; sp[0] != 0xFF; sp += 3) {
        if (sp[2] == 3) spawn_mon(0, MON_BOSS, sp[0], sp[1]);
        else if (nnpc < 12) { npc_x[nnpc] = sp[0]; npc_y[nnpc] = sp[1]; npc_k[nnpc] = sp[2]; nnpc++; }
    }
    if (kind == MODE_TOWER) msg("Malvoth: Thou darest face me?!");
    else msg2("Entering ", kind == MODE_TOWN ? town_names[id] : castle_names[id]);
    interior_draw();
    while (!dead && !won) {
        s8 dx = 0, dy = 0;
        k = get_move_key();
        if (k & J_UP) dy = -1; else if (k & J_DOWN) dy = 1; else if (k & J_LEFT) dx = -1; else if (k & J_RIGHT) dx = 1;
        if (dx || dy) {
            u8 nx = ipx + dx, ny = ipy + dy, c, n;
            if (nx >= 20 || ny >= 13) { if (kind == MODE_TOWER) msg("Thou fleest!"); return; }
            c = icell(nx, ny);
            n = npc_at(nx, ny);
            if (kind == MODE_TOWER && mons[0].alive && mons[0].x == nx && mons[0].y == ny) player_attack(0);
            else if (n != 0xFF) { msg(npc_k[n] == 1 ? "Guard: Move along." : chatter[rnd(6)]); sfx(SFX_BUMP); }
            else if (c == I_COUNTER) {
                u8 b = icell(nx + dx, ny + dy);
                if (b >= I_MERCH && b < I_SIGN) { shop(b - I_MERCH); interior_draw(); }
                else sfx(SFX_BUMP);
                continue;
            } else if (c == I_KING) { king(id); interior_draw(); continue; }
            else if (!walkable(c)) { sfx(SFX_BUMP); continue; }
            else { ipx = nx; ipy = ny; }
            interior_npcs();
            interior_draw();
        } else if (k & J_A) {
            static const char *const items[] = {"Cast", "Ready", "Ztats", "Pass"};
            u8 s = menu("Command", items, 4, 0);
            interior_draw();
            if (s == 0) {
                u8 sp2 = cast_menu();
                if (sp2 == SP_PRAYER || sp2 == SP_HEAL) prayer_or_heal(sp2);
                else if (sp2 != 0xFF) {
                    if (kind == MODE_TOWER && mons[0].alive) cast_missile(0);
                    else msg("Nothing happens.");
                }
                if (sp2 != 0xFF) interior_npcs();
                interior_draw();
            } else if (s == 1) { ready_menu(); interior_draw(); }
            else if (s == 2) { ztats(); draw_frame(kind == MODE_TOWN ? town_names[id] : kind == MODE_CASTLE ? castle_names[id] : "The Sky Tower"); interior_draw(); }
            else if (s == 3) { interior_npcs(); interior_draw(); }
        } else if (k & J_START) { ztats(); draw_frame(kind == MODE_TOWN ? town_names[id] : kind == MODE_CASTLE ? castle_names[id] : "The Sky Tower"); interior_draw(); }
        (void)i;
    }
}

// ------------------------------------------------------------ shops
static const char *const shop_names[6] = {"Weaponsmith", "Armoury", "Grocer", "The Pub", "Stables", "Mage Guild"};

static void fmt_item(u8 n, const char *name, u16 base) {
    u16 p; u8 l;
    price(base, &p);
    strcpy(lbuf[n], name);
    l = strlen(lbuf[n]);
    while (l < 11) lbuf[n][l++] = ' ';
    lbuf[n][l] = 0;
    strcat(lbuf[n], num_str(p));
    lptr[n] = lbuf[n];
}

static u8 pay(u16 base) {
    u16 p;
    if (!price(base, &p)) { msg("Thou canst not afford it!"); sfx(SFX_BUMP); return 0; }
    P.coin -= p; draw_hud(); sfx(SFX_BUY);
    return 1;
}

static void shop(u8 id) {
    u8 s = 0, i, n, map[8];
    msg2("Welcome to the ", shop_names[id]);
    for (;;) {
        n = 0;
        if (id == 0) for (i = 1; i < NWEAP; i++) { fmt_item(n, weapon_names[i], weapon_price[i]); map[n++] = i; }
        else if (id == 1) for (i = 1; i < NARM; i++) { fmt_item(n, armour_names[i], armour_price[i]); map[n++] = i; }
        else if (id == 2) { fmt_item(0, "25 food", 10); fmt_item(1, "100 food", 35); n = 2; }
        else if (id == 3) { fmt_item(0, "Ale", 2); fmt_item(1, "Feast", 15); n = 2; }
        else if (id == 4) { fmt_item(0, "Horse", 200); fmt_item(1, "Raft", 150); n = 2; }
        else for (i = 1; i < NSPELL; i++) { fmt_item(n, spell_names[i], spell_price[i]); map[n++] = i; }
        s = menu(shop_names[id], lptr, n, s);
        if (s == 0xFF) { msg("Fare thee well!"); return; }
        if (id == 0) {
            if (pay(weapon_price[map[s]])) { P.weapons[map[s]]++; msg2("Bought ", weapon_names[map[s]]); if (!can_weapon(map[s])) msg("(Thy class can't wield it)"); }
        } else if (id == 1) {
            if (pay(armour_price[map[s]])) { P.armours[map[s]]++; msg2("Bought ", armour_names[map[s]]); if (!can_armour(map[s])) msg("(Thy class can't wear it)"); }
        } else if (id == 2) {
            if (pay(s ? 35 : 10)) { P.food += s ? 100 : 25; if (P.food > 9999) P.food = 9999; draw_hud(); msg("Food bought."); }
        } else if (id == 3) {
            if (s == 0) { if (pay(2)) { msg("Barkeep whispers:"); msg(rumors[rnd(NRUMORS)]); } }
            else if (pay(15)) { P.food += 10; P.hp += 10; draw_hud(); msg("A fine feast! +10 HP"); }
        } else if (id == 4) {
            if (s == 0) { if (P.horse) msg("Thou hast a horse."); else if (pay(200)) { P.horse = 1; msg("A fine steed!"); } }
            else { if (P.raft) msg("Thou hast a raft."); else if (pay(150)) { P.raft = 1; msg("Raft bought! Sail the seas."); } }
        } else {
            if (!spell_ok(map[s])) msg("Thy class cannot learn it.");
            else if (pay(spell_price[map[s]])) { P.spells[map[s]]++; msg2("Learned ", spell_names[map[s]]); }
        }
        interior_draw();
    }
}

static void king(u8 id) {
    static const char *const opts[] = {"Pence", "Service", "Leave"};
    static const char *const amts[] = {"10 gold", "50 gold", "100 gold", "500 gold"};
    static const u16 amtv[] = {10, 50, 100, 500};
    u8 s;
    msg2(king_names[id], " speaks:");
    msg("Pence or service?");
    s = menu(king_names[id], opts, 3, 0);
    if (s == 0) {
        s = menu("Offer", amts, 4, 0);
        if (s != 0xFF) {
            if (P.coin < amtv[s]) msg("Thou hast not that much!");
            else {
                u16 g = amtv[s] * 3 / 2;
                P.coin -= amtv[s]; P.hp = (P.hp + g > 9999) ? 9999 : P.hp + g;
                msg_num("Thou art granted ", g, " hit points!"); sfx(SFX_LEVEL); draw_hud();
            }
        }
    } else if (s == 1) {
        u8 q = P.quest[id];
        if (q == 0) {
            P.quest[id] = 1;
            msg2("Slay a ", mondefs[quest_mon[id]].name);
            msg("in the depths below and a Shard is thine!");
        } else if (q == 1) {
            msg2("The ", mondefs[quest_mon[id]].name); msg("still lives! Go!");
        } else if (q == 2) {
            P.quest[id] = 3; P.shards |= 1 << id;
            msg("Well done! Take this Shard of Light!");
            add_exp(300); sfx(SFX_LEVEL);
            if (P.shards == 0x0F) msg("Now seek the Sky Tower at the heart of the realm!");
        } else msg("Thou hast served well.");
    }
}

// ------------------------------------------------------------ title & character creation
u8 title_screen(void) BANKED {
    u8 sel = 0, k, saved = has_save(), c, z = 0;
    u16 seed = 0;
    cls();
    box(0, 0, 20, 18);
    put_text(3, 2, "*** VAELOR ***");
    put_text(3, 4, "From the dark");
    put_text(3, 5, "dungeons to the");
    put_text(3, 6, "Sky Tower!");
    draw_metatile(4, 8, MT_PLAYER); draw_metatile(7, 8, MT_CASTLE); draw_metatile(10, 8, MT_TOWER); draw_metatile(13, 8, MT_MON_KNIGHT);
    put_text(4, 11, "New Hero");
    put_text(4, 12, saved ? "Continue" : "(no save)");
    put_text(2, 15, "A GBC demake");
    put_text(2, 16, "tribute  v0.1");
    for (;;) {
        c = 98;
        set_bkg_tiles(2, 11 + sel, 1, 1, &c);
        do { wait_vbl_done(); seed++; k = joypad(); } while (!k);
        while (joypad()) { wait_vbl_done(); seed++; }
        set_bkg_tiles(2, 11 + sel, 1, 1, &z);
        if (k & (J_UP | J_DOWN)) { if (saved) sel ^= 1; sfx(SFX_BUMP); }
        else if (k & (J_A | J_START)) { initrand(seed ^ DIV_REG); return sel; }
    }
}

static void name_entry(void) {
    static const char letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    u8 pos = 0, k, i, idx;
    strcpy(P.name, "HERO    ");
    cls(); box(0, 0, 20, 18);
    put_text(4, 3, "Thy name?");
    put_text(2, 10, "Up/Down: letter");
    put_text(2, 11, "Left/Right: move");
    put_text(2, 12, "A: done");
    for (;;) {
        put_text(6, 6, P.name);
        put_text(5, 7, "          ");
        put_text(6 + pos, 7, "^");
        k = wait_key();
        for (idx = 0; letters[idx] && letters[idx] != P.name[pos]; idx++);
        if (k & J_UP) { idx = (idx + 1) % 27; P.name[pos] = letters[idx]; }
        else if (k & J_DOWN) { idx = (idx + 26) % 27; P.name[pos] = letters[idx]; }
        else if (k & J_RIGHT) { if (pos < 7) pos++; }
        else if (k & J_LEFT) { if (pos) pos--; }
        else if (k & (J_A | J_START)) break;
    }
    for (i = 8; i > 0 && P.name[i - 1] == ' '; i--) P.name[i - 1] = 0;
    if (!P.name[0]) strcpy(P.name, "HERO");
}

void chargen(void) BANKED {
    u8 sel = 0, left = 30, i, k, c, z = 0, s;
    static const char *const races[4] = {"Human +5 Int", "Elf +5 Agi", "Dwarf +5 Str", "Halfling +Wis"};
    static const char *const sexes[2] = {"Male", "Female"};
    static const char *const classes[4] = {"Fighter", "Cleric", "Wizard", "Thief"};
    memset(&P, 0, sizeof P);
    for (i = 0; i < 6; i++) P.stat[i] = 10;
    cls(); box(0, 0, 20, 18);
    put_text(2, 1, "Create thy hero");
    put_text(2, 12, "Left/Right: adjust");
    put_text(2, 13, "Spend all points");
    for (;;) {
        for (i = 0; i < 6; i++) { put_text(3, 3 + i, stat_names[i]); put_num(15, 3 + i, P.stat[i], 2); }
        put_text(3, 10, "Points"); put_num(15, 10, left, 2);
        put_text(3, 15, left ? "         " : "Done (A)");
        c = 98; set_bkg_tiles(2, 3 + sel, 1, 1, &c);
        k = wait_key();
        set_bkg_tiles(2, 3 + sel, 1, 1, &z);
        if (k & J_UP) sel = sel ? sel - 1 : 5;
        else if (k & J_DOWN) sel = sel < 5 ? sel + 1 : 0;
        else if ((k & J_RIGHT) && left && P.stat[sel] < 25) { P.stat[sel]++; left--; }
        else if ((k & J_LEFT) && P.stat[sel] > 10) { P.stat[sel]--; left++; }
        else if ((k & (J_A | J_START)) && !left) break;
    }
    do { s = menu("Race", races, 4, 0); } while (s == 0xFF);
    P.race = s;
    if (s == 0) P.stat[S_INT] += 5; else if (s == 1) P.stat[S_AGI] += 5; else if (s == 2) P.stat[S_STR] += 5;
    else { P.stat[S_WIS] += 10; P.stat[S_STR] -= 5; }
    do { s = menu("Sex", sexes, 2, 0); } while (s == 0xFF);
    P.sex = s;
    do { s = menu("Class", classes, 4, 0); } while (s == 0xFF);
    P.cls = s;
    if (s == C_FIGHTER) { P.stat[S_STR] += 10; P.stat[S_AGI] += 10; }
    else if (s == C_CLERIC) P.stat[S_WIS] += 10;
    else if (s == C_WIZARD) P.stat[S_INT] += 10;
    else P.stat[S_AGI] += 10;
    name_entry();
    P.hp = 150; P.food = 200; P.coin = 100;
    P.x = START_X; P.y = START_Y;
    P.weapons[1] = 1; P.weapon = 1;
    P.armours[1] = 1; P.armour = 1;
    if (P.cls == C_WIZARD) { P.weapons[7] = 1; P.weapon = 7; P.spells[SP_MISSILE] = 2; }
    if (P.cls == C_CLERIC) { P.spells[SP_HEAL] = 1; }
    if (P.cls == C_THIEF) P.coin += 50;
    if (P.cls == C_FIGHTER) { P.weapons[2] = 1; P.weapon = 2; }
#ifdef DEBUG
    P.hp = 9999; P.coin = 9999; P.food = 9999; P.raft = 1; P.horse = 1; P.shards = 0x0F;
    P.spells[SP_LDOWN] = 20; P.spells[SP_LUP] = 20; P.spells[SP_MISSILE] = 20; P.weapons[5] = 1; P.weapon = 5;
#endif
    log_clear();
    ztats();
}

void end_screen(u8 victory) BANKED {
    cls(); box(0, 0, 20, 18);
    if (victory) {
        put_text(3, 2, "Malvoth falls!");
        put_text(2, 4, "The realm of");
        put_text(2, 5, "Vaelor is free.");
        put_text(2, 7, "Hail, "); put_text(8, 7, P.name);
    } else {
        put_text(3, 2, "Thou art dead!");
        put_text(2, 4, "The darkness");
        put_text(2, 5, "claims another.");
    }
    put_text(2, 9, "Level"); put_num(13, 9, level_of(), 4);
    put_text(2, 10, "Kills"); put_num(13, 10, P.kills, 4);
    put_text(2, 11, "Turns"); put_num(13, 11, P.turns, 4);
    put_text(2, 12, "Shards"); put_num(13, 12, (P.shards & 1) + ((P.shards >> 1) & 1) + ((P.shards >> 2) & 1) + ((P.shards >> 3) & 1), 4);
    put_text(2, 15, "Press A");
    if (victory) sfx(SFX_LEVEL);
    wait_any();
}

