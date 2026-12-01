// Headless GBC test harness: gbrun rom script outdir [sav]
// script: "w N" wait N frames; "p KEYS [N]" hold keys (UDLRABSs) N frames (default 4) then release + 6 frames;
// "s name" screenshot outdir/name.ppm ; "r" reset ; "# comment"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gb.h"
static uint32_t px[160 * 144];
static uint32_t enc(GB_gameboy_t *gb, uint8_t r, uint8_t g, uint8_t b) { return (r << 16) | (g << 8) | b; }
static void quiet(GB_gameboy_t *gb, const char *s, GB_log_attributes_t a) {}
static void vbl(GB_gameboy_t *gb, GB_vblank_type_t t) {}
static void shot(const char *dir, const char *name) {
    char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb"); fprintf(f, "P6 160 144 255\n");
    for (int i = 0; i < 160 * 144; i++) { unsigned char c[3] = {px[i] >> 16, px[i] >> 8, px[i]}; fwrite(c, 1, 3, f); }
    fclose(f);
}
static void keys(GB_gameboy_t *gb, const char *k, int on) {
    for (; *k; k++) {
        int key = -1;
        switch (*k) { case 'U': key = GB_KEY_UP; break; case 'D': key = GB_KEY_DOWN; break; case 'L': key = GB_KEY_LEFT; break;
            case 'R': key = GB_KEY_RIGHT; break; case 'A': key = GB_KEY_A; break; case 'B': key = GB_KEY_B; break;
            case 'S': key = GB_KEY_START; break; case 's': key = GB_KEY_SELECT; break; }
        if (key >= 0) GB_set_key_state(gb, key, on);
    }
}
int main(int argc, char **argv) {
    GB_gameboy_t *gb = GB_init(GB_alloc(), GB_MODEL_CGB_E);
    if (GB_load_boot_rom(gb, getenv("BOOTROM"))) fprintf(stderr, "bootrom fail\n");
    GB_set_rgb_encode_callback(gb, enc);
    GB_set_log_callback(gb, quiet);
    GB_set_vblank_callback(gb, vbl);
    GB_set_emulate_joypad_bouncing(gb, false);
    GB_set_pixels_output(gb, px);
    if (GB_load_rom(gb, argv[1])) { fprintf(stderr, "rom load fail\n"); return 1; }
    if (argc > 4) GB_load_battery(gb, argv[4]);
    FILE *s = fopen(argv[2], "r"); char line[256]; long frames = 0;
    while (fgets(line, sizeof line, s)) {
        char a[64] = "", b[64] = ""; int n = 0;
        int c = sscanf(line, "%63s %63s %d", a, b, &n);
        if (c < 1 || a[0] == '#') continue;
        if (!strcmp(a, "w")) { n = atoi(b); for (int i = 0; i < n; i++) GB_run_frame(gb); frames += n; }
        else if (!strcmp(a, "p")) { if (c < 3) n = 4; keys(gb, b, 1); for (int i = 0; i < n; i++) GB_run_frame(gb); keys(gb, b, 0); for (int i = 0; i < 6; i++) GB_run_frame(gb); frames += n + 6; }
        else if (!strcmp(a, "s")) shot(argv[3], b);
        else if (!strcmp(a, "r")) GB_reset(gb);
    }
    if (argc > 4) GB_save_battery(gb, argv[4]);
    printf("frames=%ld\n", frames);
    return 0;
}
