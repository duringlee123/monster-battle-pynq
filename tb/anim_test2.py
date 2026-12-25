"""Plays many battles with the animation fast-forwarded; the animated position must equal the referee's. usage: anim_test2.py SECONDS SEED [board]"""
import sys, time, random, collections
import os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sw", "window"))
from game2 import *
sys.stdout.reconfigure(encoding="utf8"); random.seed(int(sys.argv[2])); root = tk.Tk(); root.withdraw(); link = Board() if "board" in sys.argv else PcBoard(); info = link.hello(); g = Game(root, link, info); used = collections.Counter(); g.snd.play = lambda n, pan=0: used.update([n]); acts = collections.Counter(); bad = rounds = games = 0; t0 = time.time()
def fast(b):
    for _, f in b: f()
g.run = fast
def wait():
    e = time.time() + 20
    while g.busy or g.s is None:
        root.update(); time.sleep(.0005)
        if time.time() > e: raise SystemExit("stuck: " + g.log.cget("text"))
while time.time() - t0 < float(sys.argv[1]):
    g.s = None; g.begin(random.sample(range(6), 4), random.sample(range(6), 4)); wait(); games += 1; g.eng.set(random.randrange(2 + info["hw"])); g.runs.set(random.choice((1, 16)) if g.eng.get() == 2 or g.pc else 1)
    while not g.s["over"] and g.s["turn"] < 100:
        g.same = None; n = 0
        while not g.busy and n < 30:                                             # press random buttons, as a player would
            b = [x for x in g.mb if str(x["state"]) == "normal"]; random.choice(b).invoke(); n += 1
        acts.update(g.me); wait(); rounds += 1
        if not g.same: bad += 1; print("DIFFERENT", g.line)
print(f"{games} battles, {rounds} rounds, animation different from the referee: {bad} | actions 0-9 used {[acts[i] for i in range(10)]} | sounds {len(used)} kinds, without a file: {sorted(set(used) - g.snd.have) or 'none'}"); link.close(); sys.exit(bad != 0)
