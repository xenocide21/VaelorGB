"""Thin ctypes wrapper around SameBoy's core for driving the Vaelor ROM from Python.
Set SAMEBOY_LIB to libsameboy.so and SAMEBOY_BOOT to cgb_boot.bin (built from github.com/LIJI32/SameBoy)."""
import ctypes as C, os

LIB = os.environ.get('SAMEBOY_LIB', '/home/claude/tools/SameBoy/build/lib/libsameboy.so')
BOOT = os.environ.get('SAMEBOY_BOOT', '/home/claude/tools/SameBoy/build/bin/BootROMs/cgb_boot.bin')
KEYS = {'R': 0, 'L': 1, 'U': 2, 'D': 3, 'A': 4, 'B': 5, 's': 6, 'S': 7}

ENC = C.CFUNCTYPE(C.c_uint32, C.c_void_p, C.c_uint8, C.c_uint8, C.c_uint8)
LOG = C.CFUNCTYPE(None, C.c_void_p, C.c_char_p, C.c_int)
VBL = C.CFUNCTYPE(None, C.c_void_p, C.c_int)


class Emu:
    def __init__(self, rom, noi, seed_frames=0):
        L = self.L = C.CDLL(LIB)
        L.GB_alloc.restype = C.c_void_p
        L.GB_init.restype = C.c_void_p
        L.GB_init.argtypes = [C.c_void_p, C.c_int]
        for f in ('GB_load_boot_rom', 'GB_load_rom'):
            getattr(L, f).argtypes = [C.c_void_p, C.c_char_p]
        L.GB_run_frame.argtypes = [C.c_void_p]
        L.GB_run_frame.restype = C.c_uint64
        L.GB_set_key_state.argtypes = [C.c_void_p, C.c_int, C.c_bool]
        L.GB_safe_read_memory.argtypes = [C.c_void_p, C.c_uint16]
        L.GB_safe_read_memory.restype = C.c_uint8
        for f in ('GB_set_rgb_encode_callback', 'GB_set_log_callback', 'GB_set_vblank_callback', 'GB_set_pixels_output'):
            getattr(L, f).argtypes = [C.c_void_p, C.c_void_p]
        L.GB_set_emulate_joypad_bouncing.argtypes = [C.c_void_p, C.c_bool]
        self._enc = ENC(lambda g, r, gg, b: (r << 16) | (gg << 8) | b)
        self._log = LOG(lambda g, s, a: None)
        self._vbl = VBL(lambda g, t: None)
        self.px = (C.c_uint32 * (160 * 144))()
        gb = self.gb = L.GB_init(L.GB_alloc(), 0x205)  # CGB-E
        L.GB_load_boot_rom(gb, BOOT.encode())
        L.GB_set_rgb_encode_callback(gb, C.cast(self._enc, C.c_void_p))
        L.GB_set_log_callback(gb, C.cast(self._log, C.c_void_p))
        L.GB_set_vblank_callback(gb, C.cast(self._vbl, C.c_void_p))
        L.GB_set_emulate_joypad_bouncing(gb, False)
        L.GB_set_pixels_output(gb, C.cast(self.px, C.c_void_p))
        assert L.GB_load_rom(gb, rom.encode()) == 0
        self.sym = {}
        for line in open(noi):
            p = line.split()
            if len(p) == 3 and p[0] == 'DEF':
                self.sym[p[1]] = int(p[2], 16)
        self.frames = 0
        self.wait(seed_frames)

    def wait(self, n):
        for _ in range(n):
            self.L.GB_run_frame(self.gb)
        self.frames += n

    def press(self, k, hold=4, after=5):
        for c in k:
            self.L.GB_set_key_state(self.gb, KEYS[c], True)
        self.wait(hold)
        for c in k:
            self.L.GB_set_key_state(self.gb, KEYS[c], False)
        self.wait(after)

    def rd(self, a):
        return self.L.GB_safe_read_memory(self.gb, a)

    def rdn(self, a, n):
        return bytes(self.L.GB_safe_read_memory(self.gb, a + i) for i in range(n))

    def rds(self, name, n=1):
        return self.rdn(self.sym[name], n) if n > 1 else self.rd(self.sym[name])

    def screenshot(self, path):
        from PIL import Image
        im = Image.new('RGB', (160, 144))
        im.putdata([((v >> 16) & 255, (v >> 8) & 255, v & 255) for v in self.px])
        im.resize((320, 288), Image.NEAREST).save(path)
