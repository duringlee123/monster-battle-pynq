"""Sounds of the game: sfx/*.wav through the little mixer (bin/mixer.dll, source mixer.c). name.wav, name_2.wav, name_3.wav are different
takes of one sound and are used in turn. Without the mixer it falls back to the player built into Windows; without that it stays silent."""
import ctypes as C, os, glob, wave, array, random, collections
HERE = os.path.dirname(os.path.abspath(__file__)); DIR = os.path.join(HERE, "sfx")
STEADY = {"click", "pick", "start", "win", "lose", "heal", "fierce", "shield"}                       # these keep their pitch
def read(f):
    """mono 16-bit samples and rate"""
    with wave.open(f) as w: ch, sw, sr = w.getnchannels(), w.getsampwidth(), w.getframerate(); a = array.array("h", w.readframes(w.getnframes())) if sw == 2 else None
    if a is None: raise ValueError("not 16 bit")
    return (a if ch == 1 else array.array("h", ((a[i] + a[i + 1]) // 2 for i in range(0, len(a) - 1, 2)))), sr
class Sound:
    def __init__(self, silent=False):
        self.on, self.music, self.have, self.takes, self.last, self.lib, self.send = True, False, set(), collections.defaultdict(list), {}, None, None
        try:
            L = C.CDLL(os.path.join(HERE, "bin", "mixer.dll")); L.mb_play.argtypes = [C.c_int, C.c_float, C.c_float, C.c_float]; L.mb_music.argtypes = [C.c_int, C.c_float]; L.mb_render.argtypes = [C.c_void_p, C.c_int]
            if L.mb_open(int(silent)) == 0: self.lib = L
        except Exception: pass
        for f in sorted(glob.glob(DIR + "/*.wav")):
            n = os.path.splitext(os.path.basename(f))[0]
            if self.lib:
                try: a, sr = read(f)
                except Exception: continue
                i = self.lib.mb_add((C.c_short * len(a)).from_buffer(a), len(a))
                if i >= 0: b = n[:-2] if n[-2:] in ("_2", "_3") else n; self.have.add(b); self.takes[b].append((i, sr / 44100))
            else:
                try: self.send = self.send or C.WinDLL("winmm").mciSendStringW
                except Exception: return
                if self.cmd(f'open "{f}" type {"mpegvideo" if n == "music" else "waveaudio"} alias mb_{n}') == 0: self.have.add(n)
    def cmd(self, s): return self.send(s, None, 0, None) if self.send else -1
    def play(self, n, pan=0.):
        """pan: -1 = far left ... 1 = far right. Returns 0 when the sound was started."""
        if not self.on or n not in self.have: return None
        if not self.lib: return self.cmd(f"play mb_{n} from 0")
        t = [x for x in self.takes[n] if x != self.last.get(n)] or self.takes[n]; self.last[n] = x = random.choice(t); free = n not in STEADY
        return self.lib.mb_play(x[0], random.uniform(.88, 1.) if free else 1., max(-1., min(1., pan)), x[1] * (random.uniform(.96, 1.04) if free else 1.))
    def set_music(self, on):
        self.music = on
        if "music" not in self.have: return
        if self.lib: self.lib.mb_music(self.takes["music"][0][0], 1.25 if on else 0.)
        else: self.cmd("setaudio mb_music volume to 1000"); self.cmd("play mb_music from 0 repeat" if on else "stop mb_music")
    def close(self):
        if self.lib: self.lib.mb_close(); self.lib = None
        for n in self.have:
            if self.send: self.cmd(f"close mb_{n}")
        self.have = set()
