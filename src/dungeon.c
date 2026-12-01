#pragma bank 4
#include <string.h>
#include "main.h"

#define DN 11
#define D_WALL 0
#define D_FLOOR 1
#define D_LUP 2
#define D_LDOWN 3
#define D_CHEST 4
#define DTW 18
#define DTH 12
#define NDT (DTW * DTH)

u8 dmap[DN * DN];
static u8 dbuf[NDT * 8];
static u8 lad_x[11], lad_y[11];
u8 did, dlevel, dpx, dpy, dface;
static u16 gseed;
u8 dexit;

static const s8 fdx[4] = {0, 1, 0, -1};
static const s8 fdy[4] = {-1, 0, 1, 0};
static const char *const dir_names[4] = {"North", "East", "South", "West"};
static const char *const dungeon_names[8] = {"Crypt of Ash", "Mines of Mourn", "Pit of Ages", "Thornvault",
                                             "Cave of Woe", "Deep Hollow", "Kings' Grave", "Doom Barrow"};
extern const u8 quest_mon[4];

static u8 grand(void) { gseed = gseed * 25173u + 13849u; return gseed >> 8; }

static u8 dcell(s8 x, s8 y) {
    if (x < 0 || y < 0 || x >= DN || y >= DN) return D_WALL;
    return dmap[y * DN + x];
}
static u8 dmon_at(u8 x, u8 y) {
    u8 i;
    for (i = 0; i < MAXMON; i++) if (mons[i].alive && mons[i].x == x && mons[i].y == y) return i;
    return 0xFF;
}

// ladder positions: lad[0] = entrance (up ladder of level 1), lad[l] = down ladder of level l
static void ladders(void) {
    u8 l;
    gseed = did * 977u + 31;
    for (l = 0; l < 11; l++) {
        do {
            lad_x[l] = 1 + 2 * (grand() % 5);
            lad_y[l] = 1 + 2 * (grand() % 5);
        } while (l && lad_x[l] == lad_x[l - 1] && lad_y[l] == lad_y[l - 1]);
    }
}

static void gen_level(void) {
    static u8 sx[25], sy[25];
    u8 sp = 0, i, cx, cy;
    memset(dmap, D_WALL, sizeof dmap);
    gseed = did * 1009u + dlevel * 131u + 7;
    cx = (lad_x[dlevel - 1] - 1) / 2; cy = (lad_y[dlevel - 1] - 1) / 2;
    dmap[(1 + 2 * cy) * DN + 1 + 2 * cx] = D_FLOOR;
    sx[0] = cx; sy[0] = cy; sp = 1;
    while (sp) {
        u8 opts[4], n = 0, d;
        cx = sx[sp - 1]; cy = sy[sp - 1];
        for (d = 0; d < 4; d++) {
            s8 nx = cx + fdx[d], ny = cy + fdy[d];
            if (nx >= 0 && ny >= 0 && nx < 5 && ny < 5 && dmap[(1 + 2 * ny) * DN + 1 + 2 * nx] == D_WALL) opts[n++] = d;
        }
        if (!n) { sp--; continue; }
        d = opts[grand() % n];
        dmap[(1 + 2 * cy + fdy[d]) * DN + 1 + 2 * cx + fdx[d]] = D_FLOOR;
        cx += fdx[d]; cy += fdy[d];
        dmap[(1 + 2 * cy) * DN + 1 + 2 * cx] = D_FLOOR;
        sx[sp] = cx; sy[sp] = cy; sp++;
    }
    // knock out extra walls for loops
    for (i = 0; i < 10; i++) {
        u8 x = 1 + grand() % 9, y = 1 + grand() % 9;
        if ((x ^ y) & 1) dmap[y * DN + x] = D_FLOOR;
    }
    dmap[lad_y[dlevel - 1] * DN + lad_x[dlevel - 1]] = D_LUP;
    if (dlevel < 10) dmap[lad_y[dlevel] * DN + lad_x[dlevel]] = D_LDOWN;
    for (i = 0; i < 3; i++) {
        u8 x = 1 + 2 * (grand() % 5), y = 1 + 2 * (grand() % 5);
        if (dmap[y * DN + x] == D_FLOOR) dmap[y * DN + x] = D_CHEST;
    }
}

static u8 far_floor(u8 *ox, u8 *oy) {
    u8 tries;
    for (tries = 0; tries < 40; tries++) {
        u8 x = 1 + rnd(9), y = 1 + rnd(9), d;
        if (dmap[y * DN + x] == D_WALL || dmon_at(x, y) != 0xFF) continue;
        d = (x > dpx ? x - dpx : dpx - x) + (y > dpy ? y - dpy : dpy - y);
        if (d < 4) continue;
        *ox = x; *oy = y; return 1;
    }
    return 0;
}

static u8 pick_type(void) {
    u8 t, lo = dlevel > 3 ? dlevel - 3 : 1;
    do { t = rnd(13); } while (mondefs[t].level > dlevel || mondefs[t].level < lo);
    return t;
}

static void populate(void) {
    u8 i, k, n = 3 + dlevel / 3, x, y, slot = 0;
    memset(mons, 0, sizeof mons);
    if (n > MAXMON) n = MAXMON;
    for (k = 0; k < 4 && slot < n; k++)
        if (P.quest[k] == 1 && mondefs[quest_mon[k]].level <= dlevel && far_floor(&x, &y))
            spawn_mon(slot++, quest_mon[k], x, y);
    for (i = slot; i < n; i++) if (far_floor(&x, &y)) spawn_mon(i, pick_type(), x, y);
}

// ------------------------------------------------------------ renderer
static const u8 hw[5] = {72, 48, 30, 18, 11};
static const u8 hh[5] = {48, 32, 20, 12, 7};

static const u16 rowoff[DTH] = {0, 144, 288, 432, 576, 720, 864, 1008, 1152, 1296, 1440, 1584};
static const u8 bitm[8] = {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01};
static void pset(u8 x, u8 y) {
    if (x >= 144 || y >= 96) return;
    dbuf[rowoff[y >> 3] + (x & 0xF8) + (y & 7)] |= bitm[x & 7];
}
static void hline(u8 x0, u8 x1, u8 y) { if (x0 > x1) { u8 t = x0; x0 = x1; x1 = t; } for (; x0 <= x1; x0++) { pset(x0, y); if (x0 == 255) break; } }
static void vline(u8 x, u8 y0, u8 y1) { if (y0 > y1) { u8 t = y0; y0 = y1; y1 = t; } for (; y0 <= y1; y0++) pset(x, y0); }
static void dline(s16 x0, s16 y0, s16 x1, s16 y1) {
    s16 dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    s16 sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy, e2;
    for (;;) {
        pset((u8)x0, (u8)y0);
        if (x0 == x1 && y0 == y1) break;
        e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

static void draw_object(u8 k, u8 what) {
    u8 hwm = (hw[k] + hw[k + 1]) / 2, hhm = (hh[k] + hh[k + 1]) / 2;
    u8 floor_y = 47 + hhm, ceil_y = 48 - hhm, w = hwm / 4 + 1, y;
    if (what == D_LDOWN || what == D_LUP) {
        u8 y0 = what == D_LDOWN ? 48 - hhm / 2 : ceil_y, y1 = what == D_LDOWN ? floor_y : 48 + hhm / 2;
        vline(72 - w, y0, y1); vline(71 + w, y0, y1);
        for (y = y0 + 2; y < y1; y += (hhm / 5) + 2) hline(72 - w, 71 + w, y);
        if (what == D_LDOWN) hline(72 - w * 2, 71 + w * 2, floor_y); else hline(72 - w * 2, 71 + w * 2, ceil_y);
    } else if (what == D_CHEST) {
        u8 cw = hwm / 2, ch = hhm / 2;
        hline(72 - cw, 71 + cw, floor_y); hline(72 - cw, 71 + cw, floor_y - ch); hline(72 - cw, 71 + cw, floor_y - ch + 2);
        vline(72 - cw, floor_y - ch, floor_y); vline(71 + cw, floor_y - ch, floor_y);
        vline(72, floor_y - ch + 2, floor_y - ch / 2);
    }
}

static void draw_monster(u8 k, u8 art) {
    u8 s = k == 1 ? 3 : (k == 2 ? 2 : 1);
    u8 hhm = (hh[k] + hh[k + 1]) / 2, floor_y = 47 + hhm;
    u8 x0 = 72 - 8 * s, y0 = floor_y + 1 - 16 * s, r, c, i, j;
    const u8 *a = &mon_art[(u16)art * 32];
    for (r = 0; r < 16 * s; r++) {   // x0 is tile-aligned, so clear whole bytes
        u8 y = y0 + r;
        if (y >= 96) continue;
        for (c = 0; c < 2 * s; c++) dbuf[rowoff[y >> 3] + x0 + c * 8 + (y & 7)] = 0;
    }
    for (r = 0; r < 16; r++) {
        u16 bits = ((u16)a[r * 2] << 8) | a[r * 2 + 1];
        for (c = 0; c < 16; c++)
            if (bits & (0x8000 >> c))
                for (i = 0; i < s; i++) for (j = 0; j < s; j++) pset(x0 + c * s + j, y0 + r * s + i);
    }
}

static void render(void) {
    u8 k, maxk = 3, L0, L1, R0, R1, T0, T1, B0, B1;
    s8 lx = fdx[(dface + 3) & 3], ly = fdy[(dface + 3) & 3];
    s8 rx = -lx, ry = -ly;
    memset(dbuf, 0, sizeof dbuf);
    for (k = 0; k < 4; k++) {
        s8 cx = dpx + fdx[dface] * k, cy = dpy + fdy[dface] * k;
        L0 = 72 - hw[k]; L1 = 72 - hw[k + 1]; R0 = 71 + hw[k]; R1 = 71 + hw[k + 1];
        T0 = 48 - hh[k]; T1 = 48 - hh[k + 1]; B0 = 47 + hh[k]; B1 = 47 + hh[k + 1];
        if (k && dcell(cx, cy) == D_WALL) {
            hline(L0, R0, T0); hline(L0, R0, B0); vline(L0, T0, B0); vline(R0, T0, B0);
            maxk = k - 1;
            break;
        }
        if (dcell(cx + lx, cy + ly) == D_WALL) { dline(L0, T0, L1, T1); dline(L0, B0, L1, B1); }
        else { hline(L0, L1, T1); hline(L0, L1, B1); if (k) vline(L0, T0, B0); }
        vline(L1, T1, B1);
        if (dcell(cx + rx, cy + ry) == D_WALL) { dline(R0, T0, R1, T1); dline(R0, B0, R1, B1); }
        else { hline(R0, R1, T1); hline(R0, R1, B1); if (k) vline(R0, T0, B0); }
        vline(R1, T1, B1);
    }
    // objects far to near
    for (k = maxk + 1; k-- > 0;) {
        s8 cx = dpx + fdx[dface] * k, cy = dpy + fdy[dface] * k;
        u8 c = dcell(cx, cy), m;
        if (c >= D_LUP) draw_object(k, c);
        if (k && (m = dmon_at(cx, cy)) != 0xFF) draw_monster(k, mondefs[mons[m].type].art);
    }
    VBK_REG = 1;
    fast_1bpp((u8 *)0x8000, dbuf, sizeof dbuf);
    VBK_REG = 0;
}

static void view_map(void) {
    static u8 row[DTW];
    u8 y, x;
    for (y = 0; y < DTH; y++) {
        for (x = 0; x < DTW; x++) row[x] = y * DTW + x;
        set_bkg_tiles(1, 1 + y, DTW, 1, row);
    }
    memset(row, 7 | 0x08, DTW);
    VBK_REG = VBK_ATTRIBUTES;
    for (y = 0; y < DTH; y++) set_bkg_tiles(1, 1 + y, DTW, 1, row);
    VBK_REG = VBK_TILES;
}

static void dtitle(void) {
    static char t[20];
    strcpy(t, dungeon_names[did]); strcat(t, " L"); strcat(t, num_str(dlevel));
    set_title(t);
}

static void full_redraw(void) {
    static char t[20];
    strcpy(t, dungeon_names[did]); strcat(t, " L"); strcat(t, num_str(dlevel));
    draw_frame(t);
    view_map();
    render();
}

static void change_level(s8 delta) {
    if (dlevel == 1 && delta < 0) {
        dexit = 1;
        if (P.kills_hp) {
            P.hp = (P.hp + P.kills_hp > 9999) ? 9999 : P.hp + P.kills_hp;
            msg_num("Thy deeds below grant ", P.kills_hp, " HP!");
            P.kills_hp = 0;
            sfx(SFX_LEVEL);
        }
        msg("Thou leavest the dungeon");
        return;
    }
    if (dlevel == 10 && delta > 0) { msg("There is no deeper level."); return; }
    dlevel += delta;
    gen_level();
    if (delta > 0) { dpx = lad_x[dlevel - 1]; dpy = lad_y[dlevel - 1]; }
    else { dpx = lad_x[dlevel]; dpy = lad_y[dlevel]; }
    populate();
    msg_num("Level ", dlevel, "");
    dtitle();
}

void dungeon_enter(u8 id) BANKED {
    u8 d;
    gmode = MODE_DUNGEON;
    did = id; dlevel = 1; dexit = 0;
    ladders();
    gen_level();
    dpx = lad_x[0]; dpy = lad_y[0];
    for (d = 0; d < 4; d++) if (dcell(dpx + fdx[d], dpy + fdy[d]) != D_WALL) break;
    dface = d & 3;
    populate();
    msg2("Entering ", dungeon_names[did]);
    full_redraw();
}

static void dmonsters(void) {
    u8 i, alive = 0;
    for (i = 0; i < MAXMON && !dead; i++) {
        s8 dx, dy; u8 ax, ay, nx, ny;
        if (!mons[i].alive) continue;
        alive++;
        dx = (s8)dpx - (s8)mons[i].x; dy = (s8)dpy - (s8)mons[i].y;
        ax = dx < 0 ? -dx : dx; ay = dy < 0 ? -dy : dy;
        if (ax + ay == 1) { monster_attack(i); continue; }
        if (rnd(3) == 0) continue;
        nx = mons[i].x; ny = mons[i].y;
        if (ax + ay <= 7) {
            if (ax >= ay) nx += dx > 0 ? 1 : -1; else ny += dy > 0 ? 1 : -1;
            if (dcell(nx, ny) == D_WALL || dmon_at(nx, ny) != 0xFF) {
                nx = mons[i].x; ny = mons[i].y;
                if (ax < ay && dx) nx += dx > 0 ? 1 : -1; else if (dy) ny += dy > 0 ? 1 : -1;
            }
        } else {
            u8 d = rnd(4);
            nx += fdx[d]; ny += fdy[d];
        }
        if (dcell(nx, ny) == D_WALL || dmon_at(nx, ny) != 0xFF || (nx == dpx && ny == dpy)) {
            u8 d = rnd(4);   // blocked: sidestep so monsters don't freeze behind walls
            nx = mons[i].x + fdx[d]; ny = mons[i].y + fdy[d];
        }
        if (dcell(nx, ny) != D_WALL && dmon_at(nx, ny) == 0xFF && !(nx == dpx && ny == dpy)) { mons[i].x = nx; mons[i].y = ny; }
    }
    if (alive < 2 && rnd(25) == 0) {
        u8 x, y, s;
        for (s = 0; s < MAXMON && mons[s].alive; s++);
        if (s < MAXMON && far_floor(&x, &y)) spawn_mon(s, pick_type(), x, y);
    }
}

// first monster in front within range (stops at walls)
static u8 front_mon(u8 range) {
    u8 i, m;
    for (i = 1; i <= range; i++) {
        s8 x = dpx + fdx[dface] * i, y = dpy + fdy[dface] * i;
        if (dcell(x, y) == D_WALL) return 0xFF;
        if ((m = dmon_at(x, y)) != 0xFF) return m;
    }
    return 0xFF;
}

static void here_msg(void) {
    u8 c = dcell(dpx, dpy);
    if (c == D_LUP) msg("A ladder leads up");
    else if (c == D_LDOWN) msg("A ladder leads down");
    else if (c == D_CHEST) msg("A chest lies here");
}

static void dcommand(void) {
    static const char *items[7];
    u8 ids[7], n = 0, s, c = dcell(dpx, dpy);
    if (c == D_LUP || c == D_LDOWN) { items[n] = "Klimb"; ids[n++] = 0; }
    if (c == D_CHEST) { items[n] = "Get chest"; ids[n++] = 1; }
    items[n] = "Attack"; ids[n++] = 2;
    items[n] = "Cast"; ids[n++] = 3;
    items[n] = "Ready"; ids[n++] = 4;
    items[n] = "Ztats"; ids[n++] = 5;
    items[n] = "Pass"; ids[n++] = 6;
    s = menu("Command", items, n, 0);
    view_map();
    if (s == 0xFF) return;
    s = ids[s];
    if (s == 0) { change_level(c == D_LUP ? -1 : 1); if (dexit) return; }
    else if (s == 1) {
        u16 g = rnd(dlevel * 20) + dlevel * 10;
        dmap[dpy * DN + dpx] = D_FLOOR;
        P.coin = (P.coin + g > 9999) ? 9999 : P.coin + g;
        msg_num("The chest holds ", g, " gold!"); sfx(SFX_BUY); draw_hud();
    } else if (s == 2) {
        u8 m = front_mon(P.weapon == 6 ? 3 : 1);
        if (m != 0xFF) player_attack(m); else msg("Nothing to attack");
    } else if (s == 3) {
        u8 sp = cast_menu(), m;
        view_map();
        if (sp == 0xFF) { render(); return; }
        if (sp == SP_PRAYER || sp == SP_HEAL) {
            if (sp == SP_HEAL) { P.hp += 50 + P.stat[S_WIS]; msg("Thou art healed"); }
            else if (P.hp < 50) { P.hp += 30 + rnd(20); msg("Thy prayer is heard"); }
            else msg("No answer...");
            sfx(SFX_LEVEL); draw_hud();
        } else if (sp == SP_LUP) { change_level(-1); if (dexit) return; }
        else if (sp == SP_LDOWN) change_level(1);
        else if ((m = front_mon(4)) != 0xFF) {
            if (sp == SP_MISSILE) cast_missile(m);
            else if (rnd(30) < P.stat[S_INT]) { mons[m].hp = 1; player_attack(m); }
            else msg("The spell fails");
        } else msg("No target ahead");
    } else if (s == 4) { ready_menu(); view_map(); render(); return; }
    else if (s == 5) { ztats(); full_redraw(); return; }
    else msg("Pass");
    dmonsters();
    render();
}

void dungeon_loop(void) BANKED {
    u8 k;
    while (!dead && !won && !dexit) {
        k = get_move_key();
        if (k & J_UP) {
            s8 nx = dpx + fdx[dface], ny = dpy + fdy[dface];
            u8 m = dmon_at(nx, ny);
            if (m != 0xFF) player_attack(m);
            else if (dcell(nx, ny) == D_WALL) { msg("Blocked!"); sfx(SFX_BUMP); continue; }
            else { dpx = nx; dpy = ny; msg("Forward"); eat(3); here_msg(); }
        } else if (k & J_DOWN) { dface = (dface + 2) & 3; msg2("Turn ", dir_names[dface]); }
        else if (k & J_LEFT) { dface = (dface + 3) & 3; msg2("Turn ", dir_names[dface]); }
        else if (k & J_RIGHT) { dface = (dface + 1) & 3; msg2("Turn ", dir_names[dface]); }
        else if (k & J_A) { dcommand(); continue; }
        else if (k & J_START) { ztats(); full_redraw(); continue; }
        else if (k & J_SELECT) { msg("Pass"); }
        else continue;
        P.turns++;
        dmonsters();
        render();
    }
}
