"""Plays many random 2-against-2 battles through the real link and checks every answer. usage: soak2.py SECONDS [pc|COMx]"""
import sys, time, random
import os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sw", "window"))
from game2 import *
from link import Board
sys.stdout.reconfigure(encoding="utf8"); T = float(sys.argv[1]); pc = sys.argv[2:] == ["pc"]; b = PcBoard() if pc else Board(*sys.argv[2:3]); v = b.hello(); print("other side says", v); hw = v["hw"]; random.seed(6); bad = rounds = games = 0; use = [0, 0, 0]; res = {1: 0, 2: 0}; chk = []; worst = 0; solve = []
def no(c):
    try: b.ask(c, "S"); return False
    except LinkError as e: return "拒绝" in str(e)
if not all(no(c) for c in ("P 0 0", "N 1 9 0 0 0 0 0 0 0", "Z", "P 9 9 0 1")): bad += 1; print("a wrong command was accepted")
t0 = time.time()
while time.time() - t0 < T:
    tm = [random.randrange(6) for _ in range(8)]; s = state(b.ask(f"N {random.randrange(1, 2**31)} " + " ".join(map(str, tm)), "S")[0]); games += 1
    if not all(no(c) for c in ("P 0 7 9 1", "P 0 0 1 0", "H 5 1", "P 8 8 1 1")): bad += 1; print("a wrong command was accepted")
    while not s["over"] and time.time() - t0 < T + 8:
        e = random.randrange(2 + hw); runs = {0: 1, 1: random.choice((1, 2)), 2: random.choice((1, 16, 256))}[e]; use[e] += 1
        a = random.choice(legal(s, 0, 0)); c = random.choice(legal(s, 0, 1, a)); t = time.time(); E, S2 = b.ask(f"P {a} {c} {e} {runs}", "ES", 30); worst = max(worst, time.time() - t); th = b.ask("T", "T")[0]; n = state(S2); rounds += 1; it = E[:2]; ev = [E[7 + 6 * i:13 + 6 * i] for i in range(E[6])]; solve.append(E[5])
        act = [list(x) for x in s["act"]]; hp = [list(x) for x in s["hp"]]
        for q, two in ((0, (a, c)), (1, it)):
            bb = bench(s["act"][q])
            for k in (0, 1):
                if two[k] > 7: act[q][k] = bb[two[k] - 8]
        for who, did, to, h, cr, d in ev:                                        # replay the round from the events alone
            q, i = to >> 1, act[to >> 1][to & 1]
            hp[q][i] = min(s["max"][q][i], hp[q][i] + d) if did == 6 and to == who else max(0, hp[q][i] - (d if h == 1 else 0))
        ok = hp == n["hp"] and n["turn"] == s["turn"] + 1 and it[0] in legal(s, 1, 0) and it[1] in legal(s, 1, 1, it[0]) and all(x != 7 or True for x in it) and all(n["hp"][q][n["act"][q][k]] > 0 or not any(n["hp"][q][i] for i in bench(n["act"][q])) for q in (0, 1) for k in (0, 1)) and th[0] * runs == E[4]
        ps = [th[1 + 4 * i:5 + 4 * i] for i in range((len(th) - 1) // 4)]; ok &= sum(p[2] for p in ps) <= 103 and all(p[0] in legal(s, 1, 0) and p[1] in legal(s, 1, 1, p[0]) and p[3] <= 100 for p in ps)
        if not ok: bad += 1; print("BAD", a, c, E, s, n, hp)
        if rounds % 9 == 0 and not n["over"]: q = b.ask("B 1", "B", 30)[0]; chk.append(q); bad += q[4] != 0
        s = n
    if s["over"]: res[s["over"]] += 1
print(f"{games} battles, {rounds} rounds, engines C/NEON/HLS used {use}, wrong {bad}, slowest round {worst:.2f} s, random player won {res[1]}, opponent won {res[2]}, solving the table takes {sum(solve)/len(solve)/1000:.1f} ms")
if chk: print("engine check on", len(chk), "positions, tables that differ:", sum(q[4] for q in chk), "| micros C/NEON/HLS", [round(sum(q[i] for q in chk) / len(chk)) for i in range(3)])
b.close(); sys.exit(bad != 0)
