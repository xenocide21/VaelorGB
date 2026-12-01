# Vaelor GB

A Game Boy Color RPG in the spirit of *Ultima I*: create a hero with D&D-style stats, roam a four-island overworld, shop in towns, serve the kings, delve into first-person wireframe dungeons, and collect four Shards of Light to face the sorcerer Malvoth in the Sky Tower.

It's a non-commercial fan tribute. All names, art, maps and code are original. No assets from the original game are used.

**Made with AI:** Xenocide21 came up with the idea and the design direction. The code, art and tools were written by Claude (Anthropic) at Xenocide21's direction.

- Platform: Game Boy Color only, 128 KB MBC5 ROM with battery save
- Built with C on [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020) 4.3.0
- Ready-to-play ROM: [`dist/VaelorGB_v0.1.1.gbc`](dist/VaelorGB_v0.1.1.gbc) (tested in SameBoy, plays in mGBA)

## Features (v0.1.1)

- **Character creation:** spend 30 points across Strength, Agility, Stamina, Charisma, Wisdom and Intellect. Pick a race (Human, Elf, Dwarf, Halfling), a sex, a class (Fighter, Cleric, Wizard, Thief) and a name.
- **D&D-style combat:** each attack is a d20 roll against armour class. Weapons roll damage dice from d4 (dagger) to d14 (greatsword) and add a stat bonus. Each class has its own weapon, armour and spell restrictions. Charisma lowers shop prices.
- **Overworld:** a 64×64 wrapping map with four islands. Each island has a town, a castle, two dungeons and a stat-granting pillar. You need a raft to cross water. Monsters roam and chase you.
- **Towns:** weaponsmith, armoury, grocer, pub (rumours), stables (horse, raft) and mage guild.
- **Kings:** "Pence" trades gold for hit points. "Service" sends you to slay a Wraith, Minotaur, Lich or Dragon to earn a Shard.
- **Dungeons:** 8 dungeons, each 10 levels deep, shown in first-person wireframe. They have ladders, chests and monsters that hunt you, and kills down there give you HP when you climb out.
- **Food clock, Ztats screen, battery save** (overworld only), and an ending screen.

## Controls

| Button | Action |
|---|---|
| D-pad | Move. In dungeons, Up goes forward, Left/Right turn and Down turns around. Bump into monsters to attack, and into counters or the king to talk. |
| A | Enter the place you're standing on, otherwise open the command menu (Attack, Cast, Ready, Ztats, Pass, Save) |
| Start | Ztats (stats and inventory) |
| Select | Pass a turn |

## Building

Requirements: GBDK-2020 4.3.0, Python 3, and Pillow (optional, only used for a map preview image).

```sh
GBDK=/path/to/gbdk ./build.sh                          # -> build/vaelor.gbc
GBDK=/path/to/gbdk EXTRA=-DDEBUG OUT=vaelor_debug ./build.sh   # debug ROM: max HP/gold, raft, all shards
```

`tools/assets.py` generates `src/assets*.c/h` on every build: the font, tiles, palettes, monster art, world map and interiors. The font is Daniel Hepper's public-domain [font8x8](https://github.com/dhepper/font8x8).

Code layout:

| File | Contents |
|---|---|
| `src/core.c` | Fixed bank: player state, helpers, menus, `main` |
| `src/gfx.c` | Text, HUD, message log, viewport, input, sound, fast VRAM copy |
| `src/game.c` (bank 3) | Overworld, towns, castles, shops, kings, tower, title, character creation |
| `src/dungeon.c` (bank 4) | Maze generation, wireframe renderer, dungeon AI |
| `src/combat.c` | Monster table and d20 combat |
| `src/save.c` | Battery SRAM save with a checksum |
| bank 2 | Tile graphics and world map (generated) |

## Autoplay bot

`bot/bot.py` plays the real ROM headlessly through [SameBoy](https://github.com/LIJI32/SameBoy)'s core library. It reads game state from RAM through the linker's symbol file and presses buttons like a player.

```sh
SAMEBOY_LIB=/path/libsameboy.so SAMEBOY_BOOT=/path/cgb_boot.bin python3 bot/bot.py <class 0-3> <seed> [max_turns]
```

v0.1 results over 11 careful bot runs (8 wins):

| Class | Result | Final level | Turns | Rough human time |
|---|---|---|---|---|
| Fighter | 3/3 wins | 33–39 | 3,400–4,000 | ~1–1.25 h |
| Thief | 3/3 wins | 40 | 4,300–9,000 | ~1.25–2.5 h |
| Wizard | 1/3 wins | 40 | ~5,500 | ~1.5 h |
| Cleric | 1/3 wins | 40 | ~10,000 | ~3 h |

Balance notes for v0.2:
- Level 40 (EXP 9,999) is reached too early, so the level curve needs to be steeper.
- Dungeon level 10 (the Dragon quest) is the main wall.
- Clerics built on Wisdom can stall at 3 shards.

`tools/harness/gbrun.c` is a small scripted screenshot runner built on the same emulator core.

## License

MIT. See [LICENSE](LICENSE).
