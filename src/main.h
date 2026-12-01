#ifndef MAIN_H
#define MAIN_H
#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include <rand.h>
#include "assets.h"

typedef uint8_t u8;
typedef uint16_t u16;
typedef int16_t s16;
typedef int8_t s8;

// ---- terrain codes (world map)
#define T_WATER 0
#define T_GRASS 1
#define T_FOREST 2
#define T_MOUNT 3
#define T_TOWN 4
#define T_CASTLE 5
#define T_DUNGEON 6
#define T_SIGN 7
#define T_TOWER 8

// ---- interior codes
#define I_FLOOR 0
#define I_WALL 1
#define I_COUNTER 2
#define I_CARPET 3
#define I_WATER 4
#define I_TREE 5
#define I_MERCH 10
#define I_SIGN 20
#define I_KING 30

// ---- layout
#define VX 1
#define VY 1
#define VW 9   // metatiles
#define VH 6
#define PCX 4  // player screen cell
#define PCY 3
#define LOGW 13
#define LOGH 4

// ---- stats
#define S_STR 0
#define S_AGI 1
#define S_STA 2
#define S_CHA 3
#define S_WIS 4
#define S_INT 5

#define C_FIGHTER 0
#define C_CLERIC 1
#define C_WIZARD 2
#define C_THIEF 3

#define NWEAP 8
#define NARM 4
#define NSPELL 6
#define SP_PRAYER 0
#define SP_MISSILE 1
#define SP_LUP 2
#define SP_LDOWN 3
#define SP_HEAL 4
#define SP_KILL 5

#define SAVE_MAGIC 0xA5C3

typedef struct {
    u16 magic;
    char name[9];
    u8 stat[6];
    u8 race, sex, cls;
    u16 hp, food, exp, coin;
    u8 x, y;
    u8 weapons[NWEAP];
    u8 armours[NARM];
    u8 weapon, armour;
    u8 spells[NSPELL];
    u8 horse, raft;
    u8 shards;
    u8 quest[4];
    u8 signs;
    u16 turns;
    u16 kills_hp;
    u16 kills;
    u8 checksum;
} Player;

typedef struct {
    u8 alive;
    u8 x, y;
    u8 type;
    u16 hp;
} Mon;

typedef struct {
    const char *name;
    u8 level;
    u8 art;     // ART_ index (1bpp)
    u8 mt;      // overworld metatile or 0xFF
    u8 where;   // 0 dungeon, 1 land, 2 sea, 3 boss
} MonDef;

#define MAXMON 6
#define NMONDEF 21
#define MON_BOSS 20

extern Player P;
extern Mon mons[MAXMON];
extern const MonDef mondefs[NMONDEF];
extern const char *const stat_names[6];
extern const char *const race_names[4];
extern const char *const class_names[4];
extern const char *const weapon_names[NWEAP];
extern const char *const armour_names[NARM];
extern const char *const spell_names[NSPELL];
extern const u8 weapon_die[NWEAP];

// game gmode
#define MODE_WORLD 0
#define MODE_TOWN 1
#define MODE_CASTLE 2
#define MODE_DUNGEON 3
#define MODE_TOWER 4
extern u8 gmode;
extern u8 place_id;   // town/castle/dungeon index
extern u8 dead;
extern u8 won;

// gfx.c
void gfx_init(void);
void cls(void);
void put_text(u8 x, u8 y, const char *s);
void put_textn(u8 x, u8 y, const char *s, u8 w);
void put_num(u8 x, u8 y, u16 v, u8 width);
void frect(u8 x, u8 y, u8 w, u8 h, u8 tile, u8 attr);
void draw_frame(const char *title);
void set_title(const char *title);
void draw_hud(void);
void msg(const char *s);
void msg2(const char *a, const char *b);
void msg_num(const char *a, u16 n, const char *b);
void log_clear(void);
void draw_metatile(u8 sx, u8 sy, u8 mt);
void vp_begin(void);
void vp_cell(u8 cx, u8 cy, u8 mt);
void vp_end(void);
void box(u8 x, u8 y, u8 w, u8 h);
char *num_str(u16 v);
void sfx(u8 kind);
void fast_1bpp(u8 *dst, const u8 *src, u16 n) OLDCALL;
#define SFX_HIT 0
#define SFX_MISS 1
#define SFX_BUMP 2
#define SFX_BUY 3
#define SFX_LEVEL 4
#define SFX_HURT 5

// input
u8 wait_key(void);
u8 get_move_key(void);
u8 menu(const char *title, const char *const *items, u8 n, u8 start);
void wait_any(void);

// game.c
u16 rnd(u16 n);
u8 level_of(void);
u8 price(u16 base, u16 *out);
void add_exp(u16 e);
void lose_hp(u16 d);
void eat(u8 per);
void ztats(void);
void ready_menu(void);
u8 cast_menu(void);
u8 can_weapon(u8 w);
u8 can_armour(u8 a);
u8 title_screen(void) BANKED;
void chargen(void) BANKED;
void world_loop(void) BANKED;
void end_screen(u8 victory) BANKED;

// combat.c
u8 player_attack(u8 slot);      // returns 1 if monster died
void monster_attack(u8 slot);
u8 cast_missile(u8 slot);
u8 spell_ok(u8 sp);
void spawn_mon(u8 slot, u8 type, u8 x, u8 y);

// dungeon.c
void dungeon_enter(u8 id) BANKED;
void dungeon_loop(void) BANKED;

// save.c
void save_game(void);
u8 load_game(void);
u8 has_save(void);

#endif
