#include <string.h>
#include "main.h"

#define SRAM ((u8 *)0xA000)

static u8 sum(const u8 *p) {
    u8 s = 0x5A, i;
    for (i = 0; i < sizeof(Player) - 1; i++) s = (s << 1 | s >> 7) ^ p[i];
    return s;
}

void save_game(void) {
    P.magic = SAVE_MAGIC;
    P.checksum = sum((const u8 *)&P);
    ENABLE_RAM_MBC5;
    SWITCH_RAM_MBC5(0);
    memcpy(SRAM, &P, sizeof P);
}

u8 has_save(void) {
    Player *s = (Player *)SRAM;
    ENABLE_RAM_MBC5;
    SWITCH_RAM_MBC5(0);
    return s->magic == SAVE_MAGIC && s->checksum == sum((const u8 *)s);
}

u8 load_game(void) {
    if (!has_save()) return 0;
    memcpy(&P, SRAM, sizeof P);
    return 1;
}
