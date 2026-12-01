#include <string.h>
#include "main.h"

static u8 vp_t[VH * 2 * VW * 2];
static u8 vp_a[VH * 2 * VW * 2];
static char logbuf[LOGH][LOGW];
static char numbuf[7];
static u8 rowbuf[20];

#define FRAME_TILE 96
#define DIV_TILE 97
#define CURSOR_TILE 98

static void load_tiles(void) {
    u8 t;
    for (t = 0; t < BANK0_TILE_COUNT; t += 16) {
        copy_tiles_b2((u16)t * 16);
        set_bkg_data(t, 16, tilebuf);
    }
}

void gfx_init(void) {
    DISPLAY_OFF;
    cpu_fast();
    set_bkg_palette(0, 8, bg_palettes);
    LCDC_REG |= LCDCF_BG8000;   // BG tiles addressed 0x8000 + 16*n in both VRAM banks
    VBK_REG = VBK_TILES;
    load_tiles();
    set_1bpp_colors(3, 0);
    SHOW_BKG;
    HIDE_SPRITES;
    NR52_REG = 0x80; NR50_REG = 0x77; NR51_REG = 0xFF;
    DISPLAY_ON;
}

void frect(u8 x, u8 y, u8 w, u8 h, u8 tile, u8 attr) {
    u8 i;
    for (i = 0; i < w; i++) rowbuf[i] = tile;
    for (i = 0; i < h; i++) set_bkg_tiles(x, y + i, w, 1, rowbuf);
    for (i = 0; i < w; i++) rowbuf[i] = attr;
    VBK_REG = VBK_ATTRIBUTES;
    for (i = 0; i < h; i++) set_bkg_tiles(x, y + i, w, 1, rowbuf);
    VBK_REG = VBK_TILES;
}

void cls(void) { frect(0, 0, 20, 18, 0, 0); }

void put_textn(u8 x, u8 y, const char *s, u8 w) {
    u8 n = 0;
    while (s[n] && n < w && x + n < 20) { rowbuf[n] = (u8)(s[n] - 32); n++; }
    if (!n) return;
    set_bkg_tiles(x, y, n, 1, rowbuf);
    memset(rowbuf, 0, n);
    VBK_REG = VBK_ATTRIBUTES;
    set_bkg_tiles(x, y, n, 1, rowbuf);
    VBK_REG = VBK_TILES;
}
void put_text(u8 x, u8 y, const char *s) { put_textn(x, y, s, 20); }

char *num_str(u16 v) {
    u8 i = 6;
    numbuf[6] = 0;
    do { numbuf[--i] = '0' + (v % 10); v /= 10; } while (v && i);
    return &numbuf[i];
}
void put_num(u8 x, u8 y, u16 v, u8 width) {
    char *s = num_str(v);
    u8 l = strlen(s);
    while (l < width) { put_text(x++, y, " "); width--; }
    put_text(x, y, s);
}

void box(u8 x, u8 y, u8 w, u8 h) {
    frect(x, y, w, h, FRAME_TILE, 0);
    frect(x + 1, y + 1, w - 2, h - 2, 0, 0);
}

void set_title(const char *t) {
    u8 l = strlen(t);
    if (l > 18) l = 18;
    frect(0, 0, 20, 1, FRAME_TILE, 0);
    put_textn(10 - (l + 1) / 2, 0, t, l);
}

void draw_frame(const char *title) {
    frect(0, 0, 20, 1, FRAME_TILE, 0);
    frect(0, 13, 20, 1, FRAME_TILE, 0);
    frect(0, 1, 1, 12, FRAME_TILE, 0);
    frect(19, 1, 1, 12, FRAME_TILE, 0);
    frect(0, 14, 20, 4, 0, 0);
    frect(13, 14, 1, 4, DIV_TILE, 0);
    set_title(title);
    draw_hud();
    {
        u8 i;
        for (i = 0; i < LOGH; i++) put_textn(0, 14 + i, logbuf[i], LOGW);
    }
}

void draw_hud(void) {
    put_text(14, 14, "HP"); put_num(16, 14, P.hp, 4);
    put_text(14, 15, "FD"); put_num(16, 15, P.food, 4);
    put_text(14, 16, "EX"); put_num(16, 16, P.exp, 4);
    put_text(14, 17, "GP"); put_num(16, 17, P.coin, 4);
}

static void log_redraw(void) {
    u8 i;
    frect(0, 14, LOGW, LOGH, 0, 0);
    for (i = 0; i < LOGH; i++) put_textn(0, 14 + i, logbuf[i], LOGW);
}
void log_clear(void) { memset(logbuf, 0, sizeof logbuf); log_redraw(); }

static void log_line(const char *s, u8 n) {
    u8 i;
    for (i = 0; i < LOGH - 1; i++) memcpy(logbuf[i], logbuf[i + 1], LOGW);
    memset(logbuf[LOGH - 1], 0, LOGW);
    memcpy(logbuf[LOGH - 1], s, n);
}

// word-wrapped message into the log
void msg(const char *s) {
    while (*s) {
        u8 n = strlen(s), cut;
        if (n <= LOGW) { log_line(s, n); break; }
        cut = LOGW;
        while (cut > 0 && s[cut] != ' ') cut--;
        if (cut == 0) cut = LOGW;
        log_line(s, cut);
        s += cut;
        while (*s == ' ') s++;
    }
    log_redraw();
}
static char mbuf[48];
void msg2(const char *a, const char *b) {
    strcpy(mbuf, a); strcat(mbuf, b); msg(mbuf);
}
void msg_num(const char *a, u16 n, const char *b) {
    strcpy(mbuf, a); strcat(mbuf, num_str(n)); strcat(mbuf, b); msg(mbuf);
}

// ---- viewport shadow buffer
void vp_begin(void) {}
void vp_cell(u8 cx, u8 cy, u8 mt) {
    u8 t = MT_BASE + (mt << 2);
    u8 a = mt_attr[mt];
    u16 i = (u16)(cy * 2) * (VW * 2) + cx * 2;
    vp_t[i] = t; vp_t[i + 1] = t + 1;
    vp_t[i + VW * 2] = t + 2; vp_t[i + VW * 2 + 1] = t + 3;
    vp_a[i] = a; vp_a[i + 1] = a; vp_a[i + VW * 2] = a; vp_a[i + VW * 2 + 1] = a;
}
void vp_end(void) {
    wait_vbl_done();
    set_bkg_tiles(VX, VY, VW * 2, VH * 2, vp_t);
    VBK_REG = VBK_ATTRIBUTES;
    set_bkg_tiles(VX, VY, VW * 2, VH * 2, vp_a);
    VBK_REG = VBK_TILES;
}
void draw_metatile(u8 sx, u8 sy, u8 mt) {
    u8 t[4], a[4];
    t[0] = MT_BASE + (mt << 2); t[1] = t[0] + 1; t[2] = t[0] + 2; t[3] = t[0] + 3;
    a[0] = a[1] = a[2] = a[3] = mt_attr[mt];
    set_bkg_tiles(sx, sy, 2, 2, t);
    VBK_REG = VBK_ATTRIBUTES; set_bkg_tiles(sx, sy, 2, 2, a); VBK_REG = VBK_TILES;
}

// ---- input
static u8 prev_keys, held_frames;
u8 wait_key(void) {
    u8 k;
    for (;;) {
        wait_vbl_done();
        k = joypad();
        if (k & ~prev_keys) { u8 n = k & ~prev_keys; prev_keys = k; held_frames = 0; return n; }
        prev_keys = k;
    }
}
// d-pad auto-repeat for walking
u8 get_move_key(void) {
    u8 k;
    for (;;) {
        wait_vbl_done();
        k = joypad();
        if (k & ~prev_keys) { u8 n = k & ~prev_keys; prev_keys = k; held_frames = 0; return n; }
        if (k && k == prev_keys && (k & 0x0F)) {
            held_frames++;
            if (held_frames >= 14) { held_frames = 9; return k & 0x0F; }
        } else held_frames = 0;
        prev_keys = k;
    }
}
void wait_any(void) { while (!(wait_key() & (J_A | J_B | J_START))); }

// generic list menu drawn inside the viewport; returns index or 0xFF
u8 menu(const char *title, const char *const *items, u8 n, u8 sel) {
    u8 w = strlen(title), i, h, x, y, k;
    for (i = 0; i < n; i++) { u8 l = strlen(items[i]); if (l > w) w = l; }
    w += 4; if (w > 18) w = 18;
    h = n + 4; if (h > 12) h = 12;
    x = 10 - w / 2; y = 1 + (12 - h) / 2;
    box(x, y, w, h);
    put_textn(x + 1, y + 1, title, w - 2);
    for (i = 0; i < n && i < 8; i++) put_textn(x + 2, y + 2 + i, items[i], w - 3);
    for (;;) {
        u8 c = CURSOR_TILE, z = 0;
        set_bkg_tiles(x + 1, y + 2 + sel, 1, 1, &c);
        k = wait_key();
        set_bkg_tiles(x + 1, y + 2 + sel, 1, 1, &z);
        if (k & J_UP) { sel = sel ? sel - 1 : n - 1; sfx(SFX_BUMP); }
        else if (k & J_DOWN) { sel = (sel + 1 < n) ? sel + 1 : 0; sfx(SFX_BUMP); }
        else if (k & (J_A | J_START)) return sel;
        else if (k & J_B) return 0xFF;
    }
}

void sfx(u8 kind) {
    switch (kind) {
    case SFX_HIT: NR41_REG = 0x00; NR42_REG = 0xF2; NR43_REG = 0x55; NR44_REG = 0x80; break;
    case SFX_HURT: NR41_REG = 0x00; NR42_REG = 0xF3; NR43_REG = 0x71; NR44_REG = 0x80; break;
    case SFX_MISS: NR10_REG = 0x00; NR11_REG = 0x80; NR12_REG = 0x61; NR13_REG = 0x00; NR14_REG = 0x85; break;
    case SFX_BUMP: NR10_REG = 0x00; NR11_REG = 0x40; NR12_REG = 0x41; NR13_REG = 0x80; NR14_REG = 0x86; break;
    case SFX_BUY: NR10_REG = 0x16; NR11_REG = 0x80; NR12_REG = 0x82; NR13_REG = 0x40; NR14_REG = 0x87; break;
    case SFX_LEVEL: NR10_REG = 0x15; NR11_REG = 0x80; NR12_REG = 0xC4; NR13_REG = 0x00; NR14_REG = 0x87; break;
    }
}

// Copy 1bpp data to VRAM as 2bpp (both planes = color 3), only touching VRAM
// outside PPU mode 3. dst/src/n on the stack (OLDCALL).
void fast_1bpp(u8 *dst, const u8 *src, u16 n) OLDCALL __naked {
    (void)dst; (void)src; (void)n;
    __asm
    ldhl    sp, #6
    ld      c, (hl)
    inc     hl
    ld      b, (hl)
    ldhl    sp, #2
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    inc     hl
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a
1$:
    ldh     a, (_STAT_REG)
    and     a, #2
    jr      nz, 1$
    ld      a, (hl+)
    ld      (de), a
    inc     de
    ld      (de), a
    inc     de
    dec     bc
    ld      a, b
    or      a, c
    jr      nz, 1$
    ret
    __endasm;
}
