#!/usr/bin/env python3
"""Autoplay bot for Vaelor GB. Plays the real ROM in SameBoy, reading game state from RAM.
usage: bot.py <class 0-3> <seed> [max_turns]   (build the ROM with ../build.sh first)"""
import sys, re, collections, json, time, os
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from emu import Emu

ROOT = os.path.dirname(HERE)
ROM = ROOT + '/build/vaelor.gbc'
NOI = ROOT + '/build/vaelor.noi'

# ---------------------------------------------------------------- static data from the asset sources
b2 = open(ROOT + '/src/assets_b2.c').read()
WORLD = [int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', re.search(r'world_map\[4096\] = \{(.*?)\};', b2, re.S).group(1))]
a = open(ROOT + '/src/assets.c').read()
f = [int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', re.search(r'features\[\d+\] = \{(.*?)\};', a, re.S).group(1))]
FEATS = [tuple(f[i:i + 4]) for i in range(0, len(f), 4)]
T_WATER, T_GRASS, T_FOREST, T_MOUNT, T_TOWN, T_CASTLE, T_DUNGEON, T_SIGN, T_TOWER = range(9)
MON_LEVEL = [1, 1, 2, 2, 3, 4, 5, 5, 6, 7, 8, 9, 10, 1, 2, 3, 4, 5, 6, 4, 12]
QUEST_MON = [6, 9, 10, 12]
WEAPON_DIE = [2, 4, 6, 8, 10, 14, 8, 6]
WEAPON_PRICE = [0, 10, 40, 80, 150, 300, 120, 60]
ARMOUR_PRICE = [0, 50, 120, 260]
DIRS = {'U': (0, -1), 'D': (0, 1), 'L': (-1, 0), 'R': (1, 0)}
FDX = [0, 1, 0, -1]
FDY = [-1, 0, 1, 0]

# interior stands: (x, y, key to press)
SHOP_STAND = {0: (2, 3, 'U'), 1: (6, 3, 'U'), 2: (10, 3, 'U'), 3: (2, 9, 'D'), 4: (6, 9, 'D'), 5: (10, 9, 'D')}
KING_STAND = (9, 2, 'U')


def can_weapon(cls, w):
    if cls == 2: return w in (0, 1, 7)
    if cls == 1: return w <= 2 or w == 7
    if cls == 3: return w != 5
    return True


def can_armour(cls, a):
    return a <= 1 if cls == 2 else (a <= 2 if cls == 3 else True)


class Stuck(Exception):
    pass


class Bot:
    def __init__(self, cls, seed, max_turns=40000, log=None):
        self.cls = cls
        self.e = Emu(ROM, NOI, seed_frames=300 + seed * 7)
        self.max_turns = max_turns
        self.presses = 0          # every button press the bot makes
        self.menu_presses = 0     # presses spent in menus (shops, kings, ready)
        self.log = log or (lambda *x: None)
        self.events = []
        self.max_depth = 0

    # ------------------------------------------------------------ RAM state
    def P(self):
        b = self.e.rds('_P', 65)
        u = lambda o: b[o] | (b[o + 1] << 8)
        return dict(stat=list(b[11:17]), cls=b[19], hp=u(20), food=u(22), exp=u(24), coin=u(26), x=b[28], y=b[29],
                    weapons=list(b[30:38]), armours=list(b[38:42]), weapon=b[42], armour=b[43], spells=list(b[44:50]),
                    horse=b[50], raft=b[51], shards=b[52], quest=list(b[53:57]), turns=u(58), kills_hp=u(60), kills=u(62))

    def mons(self):
        b = self.e.rds('_mons', 36)
        return [dict(x=b[i * 6 + 1], y=b[i * 6 + 2], type=b[i * 6 + 3], hp=b[i * 6 + 4] | (b[i * 6 + 5] << 8))
                for i in range(6) if b[i * 6]]

    mode = property(lambda s: s.e.rds('_gmode'))
    dead = property(lambda s: s.e.rds('_dead'))
    won = property(lambda s: s.e.rds('_won'))

    def level(self, p=None):
        return (p or self.P())['exp'] // 250 + 1

    def price(self, base, p=None):
        cha = (p or self.P())['stat'][3]
        v = (base * (60 - cha) & 0xFFFF) // 45
        return max(v, 1) if base else 0

    def press(self, k, menu=False):
        self.e.press(k)
        self.presses += 1
        if menu: self.menu_presses += 1

    def check(self):
        t = self.P()['turns']
        if t // 1000 != getattr(self, '_beat', 0):
            self._beat = t // 1000
            self.event('heartbeat')
        if self.dead: raise Stuck('dead')
        if self.won: raise Stuck('won')
        if self.P()['turns'] > self.max_turns: raise Stuck('turn limit')

    # ------------------------------------------------------------ start
    def new_game(self):
        e = self.e
        self.press('A'); e.wait(10)
        # 30 points: builds per class
        build = {0: (0, 1), 1: (0, 1), 2: (5, 1), 3: (1, 0)}[self.cls]   # stat rows to max (+15 each)
        row = 0
        for target in build:
            while row < target: self.press('D'); row += 1
            while row > target: self.press('U'); row -= 1
            for _ in range(15): self.press('R')
        self.press('A'); e.wait(5)
        race = {0: 2, 1: 0, 2: 0, 3: 1}[self.cls]       # dwarf fighter, human cleric/wizard, elf thief
        for _ in range(race): self.press('D')
        self.press('A'); e.wait(3)
        self.press('A'); e.wait(3)                        # sex
        for _ in range(self.cls): self.press('D')
        self.press('A'); e.wait(5)
        self.press('A'); e.wait(5)                        # name
        self.press('B'); e.wait(10)                       # leave ztats
        assert self.mode == 0, 'not in world'

    # ------------------------------------------------------------ overworld
    def world_bfs(self, goals, raft):
        p = self.P()
        s = (p['x'], p['y'])
        goals = set(goals)
        if s in goals: return []
        prev = {s: None}
        q = collections.deque([s])
        while q:
            c = q.popleft()
            for k, (dx, dy) in DIRS.items():
                n = ((c[0] + dx) % 64, (c[1] + dy) % 64)
                if n in prev: continue
                t = WORLD[n[1] * 64 + n[0]]
                if t == T_MOUNT or (t == T_WATER and not raft): continue
                prev[n] = (c, k)
                if n in goals:
                    path = []
                    while prev[n]: n, k2 = prev[n]; path.append(k2)
                    return path[::-1]
                q.append(n)
        return None

    def world_adjacent_monster(self, p):
        for m in self.mons():
            for k, (dx, dy) in DIRS.items():
                if ((p['x'] + dx) % 64, (p['y'] + dy) % 64) == (m['x'], m['y']): return k
        return None

    def world_goto(self, x, y):
        stuck = 0
        while True:
            self.check()
            p = self.P()
            if (p['x'], p['y']) == (x, y): return
            k = self.world_adjacent_monster(p)
            if k and p['hp'] > 40:
                self.press(k)              # fight whatever is next to us
                continue
            path = self.world_bfs([(x, y)], p['raft'])
            if path is None: raise Stuck('no world path to %s' % ((x, y),))
            before = (p['x'], p['y'], p['turns'])
            self.press(path[0])
            p2 = self.P()
            if (p2['x'], p2['y'], p2['turns']) == before:
                stuck += 1
                if stuck > 20: raise Stuck('world stuck')

    def reachable(self, x, y):
        p = self.P()
        if p['raft'] and p['hp'] < 500:   # don't sail to the tougher islands while weak
            return self.world_bfs([(x, y)], False) is not None
        return self.world_bfs([(x, y)], p['raft']) is not None

    def nearest(self, ftype, filt=lambda f: True):
        best = None
        p = dict(self.P())
        if p['hp'] < 500: p['raft'] = 0
        for ft in FEATS:
            if ft[2] != ftype or not filt(ft): continue
            path = self.world_bfs([(ft[0], ft[1])], p['raft'])
            if path is not None and (best is None or len(path) < best[0]): best = (len(path), ft)
        return best[1] if best else None

    def enter_here(self):
        self.press('A'); self.e.wait(10)

    # ------------------------------------------------------------ interiors
    def interior_goto(self, tx, ty):
        stuck = 0
        while True:
            self.check()
            x, y = self.e.rds('_ipx'), self.e.rds('_ipy')
            if (x, y) == (tx, ty): return
            imap_ptr = self.e.rds('_imap', 2)
            base = imap_ptr[0] | (imap_ptr[1] << 8)
            cells = self.e.rdn(base, 260)
            n = self.e.rds('_nnpc')
            npcs = set(zip(self.e.rds('_npc_x', 12)[:n], self.e.rds('_npc_y', 12)[:n]))
            prev = {(x, y): None}
            q = collections.deque([(x, y)])
            found = None
            while q and not found:
                c = q.popleft()
                for k, (dx, dy) in DIRS.items():
                    nx, ny = c[0] + dx, c[1] + dy
                    if not (0 <= nx < 20 and 0 <= ny < 13) or (nx, ny) in prev: continue
                    if cells[ny * 20 + nx] not in (0, 3): continue
                    if (nx, ny) in npcs and (nx, ny) != (tx, ty) and c == (x, y): continue
                    prev[(nx, ny)] = (c, k)
                    if (nx, ny) == (tx, ty): found = (nx, ny); break
                    q.append((nx, ny))
            if not found:
                self.press('B'); stuck += 1    # wait a turn-ish for npcs to move
                if stuck > 30: raise Stuck('interior no path')
                # bump into a random direction to let NPCs shuffle
                self.press('UDLR'[stuck % 4])
                continue
            c = found
            path = []
            while prev[c]: c, k = prev[c]; path.append(k)
            self.press(path[-1])
            if (self.e.rds('_ipx'), self.e.rds('_ipy')) == (x, y):
                stuck += 1
                if stuck > 40: raise Stuck('interior stuck')

    def leave_town(self):
        self.interior_goto(0, 6); self.press('L'); self.e.wait(10)

    def leave_castle(self):
        self.interior_goto(9, 12); self.press('D'); self.e.wait(10)

    def shop_buy(self, shop, idx):
        x, y, k = SHOP_STAND[shop]
        self.interior_goto(x, y)
        c0 = self.P()['coin']
        self.press(k, True); self.e.wait(3)
        for _ in range(idx): self.press('D', True)
        self.press('A', True); self.e.wait(3)
        self.press('B', True); self.e.wait(3)
        return self.P()['coin'] < c0

    def ready(self, what, item):
        p = self.P()
        if what == 'w':
            owned = [0] + [i for i in range(1, 8) if p['weapons'][i]]
            seq = ['A', 'D', 'A', 'A'] + ['D'] * owned.index(item) + ['A']
        else:
            owned = [0] + [i for i in range(1, 4) if p['armours'][i]]
            seq = ['A', 'D', 'A', 'D', 'A'] + ['D'] * owned.index(item) + ['A']
        for k in seq: self.press(k, True)
        self.e.wait(3)

    def weapon_value(self, w, p):
        bonus = p['stat'][1] // 4 if w == 6 else (p['stat'][5] // 4 if w == 7 else p['stat'][0] // 4)
        return WEAPON_DIE[w] / 2 + bonus

    def town_shopping(self):
        p = self.P()
        reserve = 40
        # food
        while p['food'] < 300 and p['coin'] >= self.price(35, p) + 5:
            if not self.shop_buy(2, 1): break
            p = self.P()
        # raft once the first quest is under way
        if not p['raft'] and p['coin'] >= self.price(150, p) + 5:
            if self.shop_buy(4, 1): self.event('raft')
            p = self.P()
        # armour
        best = max((a for a in range(4) if can_armour(self.cls, a) and (p['armours'][a] or a == 0 or
                    p['coin'] - self.price(ARMOUR_PRICE[a], p) >= reserve)), default=0)
        if best > p['armour']:
            if not p['armours'][best]: self.shop_buy(1, best - 1)
            if self.P()['armours'][best]:
                self.ready('a', best); self.event('armour %d' % best)
            p = self.P()
        # weapon
        cands = [w for w in range(8) if can_weapon(self.cls, w) and (p['weapons'][w] or w == 0 or
                 p['coin'] - self.price(WEAPON_PRICE[w], p) >= reserve)]
        best = max(cands, key=lambda w: self.weapon_value(w, p))
        if self.weapon_value(best, p) > self.weapon_value(p['weapon'], p):
            if not p['weapons'][best]: self.shop_buy(0, best - 1)
            if self.P()['weapons'][best]:
                self.ready('w', best); self.event('weapon %d' % best)
            p = self.P()
        if not p['horse'] and p['raft'] and p['coin'] >= self.price(200, p) + 300:
            if self.shop_buy(4, 0): self.event('horse')

    def needs_town(self, p):
        if p['food'] < 150 and p['coin'] >= self.price(35, p) + 5: return True
        if not p['raft'] and p['coin'] >= self.price(150, p) + 5 and p['quest'][0]: return True
        for a in range(p['armour'] + 1, 4):
            if can_armour(self.cls, a) and p['coin'] - self.price(ARMOUR_PRICE[a], p) >= 40: return True
        for w in range(8):
            if can_weapon(self.cls, w) and not p['weapons'][w] and self.weapon_value(w, p) > self.weapon_value(p['weapon'], p) \
                    and p['coin'] - self.price(WEAPON_PRICE[w], p) >= 40:
                return True
        return False

    def visit_king(self, k):
        x, y, key = KING_STAND
        self.interior_goto(x, y)
        p = self.P()
        if p['quest'][k] in (0, 2):
            before = p['quest'][k]
            self.press(key, True); self.e.wait(3); self.press('D', True); self.press('A', True); self.e.wait(5)
            q = self.P()['quest'][k]
            self.event('quest %d %s' % (k, 'accepted' if before == 0 else 'shard'), q)
        # pence: keep a food reserve
        amounts = [10, 50, 100, 500]
        while True:
            p = self.P()
            spare = p['coin'] - (60 if p['hp'] >= 120 else 15)
            i = max((i for i in range(4) if amounts[i] <= spare), default=None)
            if i is None: break
            self.press(key, True); self.e.wait(3); self.press('A', True); self.e.wait(3)
            for _ in range(i): self.press('D', True)
            self.press('A', True); self.e.wait(3)
            if self.P()['coin'] == p['coin']: break

    # ------------------------------------------------------------ dungeon
    def allowed_depth(self, p):
        hp = p['hp']
        d = 1
        while d < 10 and hp >= 160 * (d + 1) + 100: d += 1
        return d

    def dstate(self):
        return dict(x=self.e.rds('_dpx'), y=self.e.rds('_dpy'), face=self.e.rds('_dface'),
                    lvl=self.e.rds('_dlevel'), map=self.e.rds('_dmap', 121))

    def d_bfs(self, d, goal_fn, mons):
        s = (d['x'], d['y'])
        prev = {s: None}
        q = collections.deque([s])
        while q:
            c = q.popleft()
            if c != s and goal_fn(c):
                path = []
                while prev[c]: c, k = prev[c]; path.append(k)
                return path[::-1]
            for k in range(4):
                n = (c[0] + FDX[k], c[1] + FDY[k])
                if not (0 <= n[0] < 11 and 0 <= n[1] < 11) or n in prev: continue
                if d['map'][n[1] * 11 + n[0]] == 0: continue
                prev[n] = (c, k)
                q.append(n)
        return None

    def d_step(self, d, k):
        """face direction k then step/attack."""
        diff = (k - d['face']) % 4
        if diff == 1: self.press('R')
        elif diff == 3: self.press('L')
        elif diff == 2: self.press('D')
        self.press('U')

    def dungeon(self):
        hunt_turns = 0
        done = False
        last_lvl = 0
        while self.mode == 3:
            self.check()
            p = self.P()
            d = self.dstate()
            self.max_depth = max(self.max_depth, d['lvl'])
            if d['lvl'] != last_lvl: hunt_turns = 0; last_lvl = d['lvl']
            ms = self.mons()
            here = d['map'][d['y'] * 11 + d['x']]
            # adjacent monster: fight
            adj = None
            for m in ms:
                for k in range(4):
                    if (d['x'] + FDX[k], d['y'] + FDY[k]) == (m['x'], m['y']): adj = k
            retreat_hp = 90 * (d['lvl'] - 1) + 25
            if adj is not None and not (p['hp'] < retreat_hp and here == 2):
                self.d_step(d, adj); continue
            allowed = self.allowed_depth(p)
            target = allowed
            for k in range(4):
                if p['quest'][k] == 1 and MON_LEVEL[QUEST_MON[k]] <= allowed: target = max(target, MON_LEVEL[QUEST_MON[k]])
            target = min(target, 10)
            going_up = done or p['hp'] < retreat_hp or d['lvl'] > target
            if going_up:
                if here == 2: self.press('A'); self.press('A'); self.e.wait(5); continue
                goal = lambda c: d['map'][c[1] * 11 + c[0]] == 2
            elif d['lvl'] < target:
                if here == 3: self.press('A'); self.press('A'); self.e.wait(5); continue
                goal = lambda c: d['map'][c[1] * 11 + c[0]] == 3
            else:
                hunt_turns += 1
                if here == 4: self.press('A'); self.press('A'); self.e.wait(3); continue
                quest_types = [QUEST_MON[k] for k in range(4) if p['quest'][k] == 1]
                pri = [m for m in ms if m['type'] in quest_types] or ms
                chests = [(x % 11, x // 11) for x in range(121) if d['map'][x] == 4]
                targets = {(m['x'] + FDX[k], m['y'] + FDY[k]) for m in pri for k in range(4)} | set(chests)
                if hunt_turns > 150 or not targets:
                    if not targets and hunt_turns < 40:
                        self.press('s'); continue          # wait for wanderers
                    done = True; continue
                goal = lambda c: c in targets
            path = self.d_bfs(d, goal, ms)
            if path is None:
                self.press('s'); hunt_turns += 1
                if hunt_turns > 200: done = True
                if hunt_turns > 400: raise Stuck('dungeon no path')
                continue
            if path == []:
                self.press('s'); continue
            self.d_step(d, path[0])

    # ------------------------------------------------------------ tower
    def tower(self):
        while self.mode == 4:
            self.check()
            p = self.P()
            ms = self.mons()
            if p['hp'] < 150:
                self.event('flee tower')
                self.interior_goto(9, 12); self.press('D'); self.e.wait(10)
                return
            if not ms: self.e.wait(30); continue
            b = ms[0]
            x, y = self.e.rds('_ipx'), self.e.rds('_ipy')
            k = next((k for k, (dx, dy) in DIRS.items() if (x + dx, y + dy) == (b['x'], b['y'])), None)
            if k: self.press(k); continue
            best = None
            for kk, (dx, dy) in DIRS.items():
                nx, ny = x + dx, y + dy
                dist = abs(nx - b['x']) + abs(ny - b['y'])
                if best is None or dist < best[0]: best = (dist, kk)
            imap_ptr = self.e.rds('_imap', 2)
            cells = self.e.rdn(imap_ptr[0] | (imap_ptr[1] << 8), 260)
            prev = {(x, y): None}
            q = collections.deque([(x, y)])
            goal = {(b['x'] + dx, b['y'] + dy) for dx, dy in DIRS.values()}
            step = None
            while q:
                c = q.popleft()
                if c in goal and c != (x, y):
                    while prev[c][0] != (x, y): c = prev[c][0]
                    step = prev[c][1]; break
                for kk, (dx, dy) in DIRS.items():
                    n = (c[0] + dx, c[1] + dy)
                    if 0 <= n[0] < 20 and 0 <= n[1] < 13 and n not in prev and cells[n[1] * 20 + n[0]] in (0, 3):
                        prev[n] = (c, kk); q.append(n)
            self.press(step or best[1])

    # ------------------------------------------------------------ planner
    def event(self, what, *a):
        p = self.P()
        ev = dict(turn=p['turns'], frames=self.e.frames, lvl=self.level(p), hp=p['hp'], coin=p['coin'], what=what)
        self.events.append(ev)
        self.log(json.dumps(ev))

    def go_feature(self, ft):
        self.world_goto(ft[0], ft[1])
        self.enter_here()

    def run(self):
        self.new_game()
        self.event('start')
        while True:
            try:
                self.check()
                self.step()
            except Stuck as s:
                if str(s) in ('dead', 'won', 'turn limit'): return str(s)
                self.event('stuck: ' + str(s))
                for _ in range(3): self.press('B')
                if len([e for e in self.events if e['what'].startswith('stuck')]) > 25: return 'stuck'

    def step(self):
        p = self.P()
        m = self.mode
        if m == 1: self.leave_town(); return
        if m == 2: self.leave_castle(); return
        if m == 3: self.dungeon(); self.event('left dungeon'); return
        if m == 4: self.tower(); return
        # final assault
        if p['shards'] == 15:
            if p['hp'] >= 1600 or p['coin'] < 100:
                self.event('tower'); self.go_feature((32, 32)); self.tower(); return
        # quests: turn in, then accept new
        for k in range(4):
            if p['quest'][k] == 2:
                c = [f for f in FEATS if f[2] == T_CASTLE and f[3] == k][0]
                if self.reachable(c[0], c[1]):
                    self.go_feature(c); self.visit_king(k); self.leave_castle(); return
        for k in range(4):
            if p['quest'][k] == 0:
                c = [f for f in FEATS if f[2] == T_CASTLE and f[3] == k][0]
                if self.reachable(c[0], c[1]):
                    self.go_feature(c); self.visit_king(k); self.leave_castle(); return
        if self.needs_town(p):
            t = self.nearest(T_TOWN)
            self.go_feature(t); self.town_shopping(); self.leave_town(); return
        if (p['coin'] >= 160 and (p['raft'] or p['coin'] > 400)) or (p['hp'] < 120 and p['coin'] >= 30):
            c = self.nearest(T_CASTLE)
            self.go_feature(c); self.visit_king(c[3]); self.leave_castle(); return
        dn = self.nearest(T_DUNGEON)
        self.go_feature(dn)
        if self.mode == 3:
            self.event('enter dungeon %d' % dn[3])
            self.dungeon()
            self.event('left dungeon depth %d' % self.max_depth)


if __name__ == '__main__':
    cls = int(sys.argv[1]); seed = int(sys.argv[2])
    mt = int(sys.argv[3]) if len(sys.argv) > 3 else 40000
    t0 = time.time()
    out = open(os.path.join(HERE, 'run_%d_%d.log' % (cls, seed)), 'w')
    b = Bot(cls, seed, mt, log=lambda s: (out.write(s + '\n'), out.flush()))
    result = b.run()
    p = b.P()
    summary = dict(cls=cls, seed=seed, result=result, level=b.level(p), exp=p['exp'], hp=p['hp'], turns=p['turns'],
                   frames=b.e.frames, presses=b.presses, menu_presses=b.menu_presses, kills=p['kills'],
                   shards=bin(p['shards']).count('1'), max_depth=b.max_depth, wall=round(time.time() - t0, 1),
                   weapon=p['weapon'], armour=p['armour'])
    out.write('SUMMARY ' + json.dumps(summary) + '\n')
    print(json.dumps(summary))
