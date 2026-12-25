"""Two-against-two monster battle. The board keeps the battle and thinks for the opponent; this program only draws and asks.
   python sw/window/game2.py            play with the board on COM3        --port COM5 for another port        --pc without a board"""
import sys, os, random, threading, queue, time, argparse, tkinter as tk
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from link import Board, PcBoard, LinkError
from sound import Sound
from names import NAMES, TYPES, TCOL, MOVES, MTYPE, SHORT, F, ENG, ECOL
SPECIAL = ["热浪", "泡泡浴", "晒太阳", "放电", "落石雨", "寒风"]; HEAL = [0, 28, 27, 0, 0, 0]          # 0 = the special hits both foes
LEVELS = [("简单", 1), ("普通", 16), ("困难", 256)]; W, H, PW = 960, 500, 330
XY = (((290, 330), (540, 330)), ((420, 160), (670, 160)))
SPEED = (.0737e6, .237e6, 99.1e6)                                                                          # battles per second of the three engines, measured on the PYNQ-Z1
BENCH = 16                                                                                              # battles per cell for the speed comparison
side = lambda q, k: (XY[q][k][0] - W / 2) / (W / 2) * .9                                                  # where a sound comes from: -1 left ... 1 right
def span(v): return f"{v:.1f} 秒" if v >= 1 else f"{v*1000:.0f} 毫秒" if v >= .002 else f"{v*1000:.1f} 毫秒" if v >= .0002 else f"{v*1e6:.0f} 微秒"

def state(f):
    s = dict(turn=f[0], over=f[1], act=[], prot=[], hp=[], max=[])
    for q in (0, 1): g = f[2 + 12 * q:14 + 12 * q]; s["act"].append(g[:2]); s["prot"].append(g[2:4]); s["hp"].append(g[4::2]); s["max"].append(g[5::2])
    return s
def bench(act): return [i for i in range(4) if i not in act]
def legal(s, q, k, other=None):
    """actions of one monster; other = what its partner already does (both cannot call the same monster)"""
    if not s["hp"][q][s["act"][q][k]]: return [7]
    b = bench(s["act"][q]); o = [a for a in range(6) if s["hp"][1 - q][s["act"][1 - q][a & 1]]] + [6]
    return o + ([] if s["prot"][q][k] else [7]) + [8 + j for j in (0, 1) if s["hp"][q][b[j]] and other != 8 + j]

class Game:
    def __init__(self, root, link, info=None):
        self.info = info or dict(hw=0); self.pc = isinstance(link, PcBoard); self.t0 = None; self.root, self.link = root, link; root.title("怪兽对战 2 对 2" + ("（没有接板子，用电脑模拟）" if self.pc else "　PYNQ-Z1")); root.configure(bg="white"); root.resizable(False, False)
        self.q = queue.Queue(); self.busy = self.auto = self.quick = False; self.s = None; self.pick = []; self.think = None; self.snd = Sound(); self.job = None
        self.art = {}
        for i in range(6):
            for k, f in (("", ""), ("_b", "_b")): self.art[i, k] = tk.PhotoImage(file=f"{HERE}/art/m{i}{f}.png").subsample(4).zoom(3)
            self.art[i, "_t"] = tk.PhotoImage(file=f"{HERE}/art/m{i}.png").subsample(4); self.art[i, "_s"] = tk.PhotoImage(file=f"{HERE}/art/m{i}_s.png")
        top = tk.Frame(root, bg="white"); top.pack(anchor="w"); self.c = tk.Canvas(top, width=W, height=H, bg="#DCEBFA", highlightthickness=0); self.c.pack(side="left"); self.p = tk.Canvas(top, width=PW, height=H, bg="white", highlightthickness=0); self.p.pack(side="left")
        self.log = tk.Label(root, font=(F, 12), anchor="w", bg="#F4F7FB", fg="#1B2A41", padx=14, pady=6, justify="left", height=2, wraplength=W + PW - 40); self.log.pack(fill="x")
        self.bar = tk.Frame(root, bg="white"); self.bar.pack(fill="x", padx=10, pady=6); t = tk.Frame(root, bg="white"); t.pack(fill="x", padx=10, pady=(0, 8))
        tk.Label(t, text="对手用", font=(F, 11), bg="white").pack(side="left"); self.eng = tk.IntVar(value=2 if self.info["hw"] else 1)
        for n in range(2 + self.info["hw"]): tk.Radiobutton(t, text="电脑加速" if self.pc and n else ENG[n], variable=self.eng, value=n, font=(F, 11), bg="white", fg=ECOL[n], activebackground="white").pack(side="left")
        tk.Label(t, text="　难度", font=(F, 11), bg="white").pack(side="left"); self.runs = tk.IntVar(value=16)
        for n, v in LEVELS: tk.Radiobutton(t, text=n, variable=self.runs, value=v, font=(F, 11), bg="white", activebackground="white").pack(side="left")
        self.tb = []
        for text, f in (("新对战", self.new), ("自动对战", self.toggle), ("帮我想一招", self.hint), ("比速度", self.bench)): b = tk.Button(t, text=text, font=(F, 11), command=f, bg="#EAF1FB", relief="flat", padx=8); b.pack(side="right", padx=3); self.tb.append(b)
        root.bind("<Key>", self.key); self.c.tag_bind("snd", "<Button-1>", lambda e: self.key("m")); self.c.tag_bind("mus", "<Button-1>", lambda e: self.key("b")); self.select(); self.poll()
    # ---- the opponent thinks in a second thread
    def ask(self, cmds, then):
        self.busy = True; self.enable()
        def work():
            try: r = [x for c, want in cmds for x in self.link.ask(c, want, 90)]
            except Exception as e: r = e
            self.q.put((then, r))
        threading.Thread(target=work, daemon=True).start()
    def poll(self):
        try:
            while True:
                then, r = self.q.get_nowait(); self.busy = False
                self.t0 = None
                if isinstance(r, Exception): self.auto = False; self.say(f"出错了：{r}"); self.enable()
                else: then(r)
        except queue.Empty: pass
        self.root.after(15, self.poll)
    def say(self, s): self.log.config(text=s)
    def key(self, e):
        ch = e if isinstance(e, str) else e.char
        if ch in ("m", "M"): self.snd.on = not self.snd.on; self.speakers(); self.snd.play("click"); return
        if ch in ("b", "B"): self.snd.set_music(not self.snd.music); self.speakers(); return
        if ch and ch in "1234567" and int(ch) <= len(self.mb) and str(self.mb[int(ch) - 1]["state"]) == "normal": self.mb[int(ch) - 1].invoke()
    # ---- choosing the team
    def select(self):
        self.s = self.think = None; self.pick = []; self.auto = False; c = self.c; c.delete("all"); self.buttons([]); self.thinking(); self.speakers(); c.create_text(W / 2, 40, text="选四只怪兽，前两只先上场", font=(F, 20, "bold"), fill="#004098"); self.say("按上场顺序点四只。对手会随机选四只。"); self.enable()
        for i in range(6):
            x, y = 180 + i % 3 * 300, 160 + i // 3 * 200; g = f"p{i}"; c.create_rectangle(x - 125, y - 88, x + 125, y + 88, fill="white", outline="#B9CBE4", width=2, tags=(g, f"r{i}")); c.create_image(x - 60, y - 8, image=self.art[i, "_s"], tags=g); c.create_text(x + 50, y - 38, text=NAMES[i], font=(F, 15, "bold"), tags=g); c.create_text(x + 50, y - 10, text=TYPES[i] + "系", font=(F, 12), fill=TCOL[i], tags=g)
            c.create_text(x + 50, y + 16, text="特技：" + SPECIAL[i], font=(F, 10), fill="#5B6573", tags=g); c.create_text(x, y + 66, text="", font=(F, 12, "bold"), fill="#F08300", tags=(g, f"n{i}")); c.tag_bind(g, "<Button-1>", lambda e, i=i: self.choose(i))
    def choose(self, i):
        if self.busy or self.s: return
        self.pick.remove(i) if i in self.pick else self.pick.append(i); self.snd.play("pick")
        for k in range(6): on = k in self.pick; self.c.itemconfig(f"r{k}", outline="#F08300" if on else "#B9CBE4", width=4 if on else 2); self.c.itemconfig(f"n{k}", text=(f"第 {self.pick.index(k)+1} 只" + ("（先上场）" if self.pick.index(k) < 2 else "（后备）")) if on else "")
        if len(self.pick) == 4: self.begin(self.pick, random.sample(range(6), 4))
    def begin(self, a, b): self.team = [list(a), list(b)]; self.ask([(f"N {random.randrange(1, 2**31)} " + " ".join(map(str, self.team[0] + self.team[1])), "S")], self.began)
    def began(self, r): self.s = state(r[0]); self.snd.play("start"); self.scene(); self.thinking(); self.say(f"对手派出了{self.name(1, 0)}和{self.name(1, 1)}！"); self.order()
    def name(self, q, k=None, i=None): return NAMES[self.team[q][self.s["act"][q][k] if i is None else i]]
    # ---- drawing
    def speakers(self):
        """the two sound switches in the corner"""
        c, s = self.c, self.snd; c.delete("snd", "mus"); y = 44 if self.s else 16
        for x, tag, on, n in ((16, "snd", s.on, "音效"), (84, "mus", s.music, "音乐")): c.create_text(x, y, anchor="w", text=n + ("：开" if on else "：关"), font=(F, 10), fill="#004098" if on else "#8A94A3", tags=tag)
    def scene(self, off={}, hide=(), extra=None, mark=None):
        c, s = self.c, self.s; c.delete("all"); c.create_rectangle(0, 262, W, H, fill="#CFE3C4", outline="")
        for q in (1, 0):
            for k in (0, 1):
                x, y = XY[q][k]; c.create_oval(x - 95, y + 38, x + 95, y + 84, fill="#B9D6AC", outline="#F08300" if mark == (q, k) else "", width=4)
        for q in (1, 0):
            for k in (0, 1):
                i = s["act"][q][k]; m = self.team[q][i]; hp, mx = s["hp"][q][i], s["max"][q][i]; x, y = XY[q][k]; dx, dy = off.get((q, k), (0, 0)); g = f"m{q}{k}"
                if (hp or (q, k) in off) and (q, k) not in hide: c.create_image(x + dx, y + dy, image=self.art[m, "" if q else "_b"], tags=g)
                a, b = x - 98, (y - 140 if q else y + 90); live = hp > 0; c.create_rectangle(a, b, a + 196, b + 56, fill="white" if live else "#EEF0F3", outline="#004098" if live else "#C4C9D2", width=2, tags=g); c.create_text(a + 9, b + 15, anchor="w", text=NAMES[m], font=(F, 11, "bold"), fill="#1B2A41" if live else "#9AA3B0", tags=g); c.create_text(a + 187, b + 15, anchor="e", text=TYPES[m] + "系", font=(F, 10), fill=TCOL[m] if live else "#9AA3B0", tags=g)
                r = hp / mx; c.create_rectangle(a + 9, b + 30, a + 125, b + 43, fill="#E7EBF1", outline=""); c.create_rectangle(a + 9, b + 30, a + 9 + 116 * r, b + 43, fill="#3FA34D" if r > .5 else "#E0A100" if r > .2 else "#D13B3B", outline=""); c.create_text(a + 187, b + 37, anchor="e", text=f"{hp}/{mx}", font=(F, 9))
                if q: c.tag_bind(g, "<Button-1>", lambda e, k=k: self.aim(k))
            for j, i in enumerate(bench(s["act"][q])):
                x, y = ((870, 70 + j * 92) if q else (80, 300 + j * 92)); hp, mx = s["hp"][q][i], s["max"][q][i]
                if hp: c.create_image(x, y, image=self.art[self.team[q][i], "_t"])
                c.create_text(x, y + 34, text=NAMES[self.team[q][i]] + ("" if hp else "（倒下）"), font=(F, 9), fill="#1B2A41" if hp else "#9AA3B0"); c.create_rectangle(x - 30, y + 44, x + 30, y + 50, fill="#E7EBF1", outline=""); c.create_rectangle(x - 30, y + 44, x - 30 + 60 * hp / mx, y + 50, fill="#3FA34D", outline="")
        up = 1.5 ** min(4, s["turn"] // 10); c.create_text(16, 20, anchor="w", text=f"第 {s['turn'] + 1} 回合" + (f"　伤害 ×{up:.1f}" if up > 1 else ""), font=(F, 12, "bold"), fill="#C2453A" if up > 1 else "#004098")
        c.create_text(870, 24, text="对手的后备", font=(F, 10, "bold"), fill="#5B6573"); c.create_text(80, 254, text="你的后备", font=(F, 10, "bold"), fill="#5B6573")
        self.speakers()
        if extra: extra()
        if s["over"]: c.create_rectangle(W / 2 - 230, 200, W / 2 + 230, 300, fill="#004098", outline="white", width=3); c.create_text(W / 2, 250, text="你赢了！" if s["over"] == 1 else "对手赢了", font=(F, 30, "bold"), fill="white")
    def plan(self, q, k, a, act=None, short=True):
        """one action in words, for the position before the round"""
        act = act or self.s["act"]; i = act[q][k]; m = self.team[q][i]; foe = lambda t: NAMES[self.team[1 - q][act[1 - q][t]]]
        if a < 6: return f"{MOVES[m][a >> 1]}→{foe(a & 1)}"
        if a == 6: return SPECIAL[m]
        return "守住" if a == 7 else "换" + NAMES[self.team[q][bench(act[q])[a - 8]]]
    def thinking(self):
        c, d = self.p, self.think; c.delete("all"); c.create_line(0, 0, 0, H, fill="#B9CBE4", width=2); c.create_text(PW / 2, 24, text="对手是怎么想的", font=(F, 15, "bold"), fill="#004098")
        if not d: c.create_text(PW / 2, 220, width=PW - 60, justify="center", font=(F, 11), fill="#5B6573", text="对手正在想……" if self.t0 else "你下令以后，这里会显示\n对手考虑过的打法"); return
        c.create_text(16, 58, anchor="w", text=f"双方打法组合：{d['cells']:,} 种，每种模拟 {d['runs']} 场", font=(F, 10), fill="#1B2A41"); c.create_text(16, 86, anchor="w", text="它最想用的打法", font=(F, 10, "bold"), fill="#004098"); c.create_text(PW - 14, 86, anchor="e", text="可能　胜率", font=(F, 9), fill="#5B6573")
        rows = [r for r in d["top"] if r[2] > 0 or r[:2] == d["did"]][:5]; y = 104
        if d["did"] not in [r[:2] for r in rows]: rows = rows[:4] + [[*d["did"], 0, None]]
        for a, b, p, w in rows:
            hot = [a, b] == d["did"]; c.create_rectangle(12, y, PW - 10, y + 44, fill="#F08300" if hot else "#EAF1FB", outline=""); f = "white" if hot else "#1B2A41"; live = d["live"]
            for z, x in enumerate((a, b)): c.create_text(20, y + 13 + z * 19, anchor="w", font=(F, 9, "bold" if hot else "normal"), fill=f, text=f"{NAMES[self.team[1][d['act'][1][z]]]}：{self.plan(1, z, x, d['act'])}" if live[z] else "（空位）")
            c.create_text(PW - 62, y + 22, anchor="e", text=f"{p}%" if p else "<1%", font=(F, 11, "bold"), fill=f); c.create_text(PW - 18, y + 22, anchor="e", text="–" if w is None else f"{w}%", font=(F, 11), fill=f); y += 49
        n, e = d["battles"], d["eng"]; c.create_text(16, 354, anchor="nw", width=PW - 30, text="橙色是它真正用的。几种打法胜率差不多，它就随机挑一个，免得被你猜透。", font=(F, 9), fill="#5B6573")
        c.create_text(16, 406, anchor="w", text=f"一共模拟了 {n:,} 场", font=(F, 11, "bold"), fill="#1B2A41"); c.create_text(16, 432, anchor="w", text=("电脑加速" if self.pc and e else ENG[e]) + f"：{span(d['us'] / 1e6)}", font=(F, 14, "bold"), fill=ECOL[e])
        if self.pc: a, b = f"在板子上：NEON 约 {span(n / SPEED[1])}，HLS 约 {span(n / SPEED[2])}", "（按板子上实测的速度换算）"
        else: a = "换成 " + "，".join(f"{ENG[x]} 约 {span(n / SPEED[x])}" for x in (range(2 + self.info["hw"])) if x != e); b = "（按平时测得的速度换算）"
        c.create_text(16, 458, anchor="w", text=a, font=(F, 9), fill="#1B2A41"); c.create_text(16, 477, anchor="w", text=b, font=(F, 9), fill="#5B6573")
    # ---- giving orders: first monster, then the second one
    def buttons(self, items):
        for w in self.bar.winfo_children(): w.destroy()
        self.mb = []
        for text, col, f in items: b = tk.Button(self.bar, text=text, font=(F, 10, "bold"), fg="white", bg=col, activebackground=col, relief="flat", width=14, height=2, command=f); b.pack(side="left", padx=3); self.mb.append(b)
        if not items: tk.Label(self.bar, text=" ", font=(F, 10, "bold"), height=2, bg="white").pack()
    def order(self): self.cmd = []; self.wait_aim = None; self.enable(); self.next()
    def next(self):
        s = self.s; k = len(self.cmd); self.wait_aim = None
        if s["over"]: self.buttons([]); return
        if k == 2: self.go(*self.cmd); return
        ok = legal(s, 0, k, self.cmd[0] if k else None); i = s["act"][0][k]; m = self.team[0][i]
        if ok == [7] and not s["hp"][0][i]: self.cmd.append(7); self.next(); return
        self.scene(mark=(0, k)); it = []; b = bench(s["act"][0])
        for x in range(3): it.append((f"{len(it)+1} {MOVES[m][x]}\n{TYPES[MTYPE[m][x]]}" + ("　强但易落空" if x == 1 else ""), TCOL[MTYPE[m][x]], lambda x=x: self.move(x)))
        it.append((f"{len(it)+1} {SPECIAL[m]}\n" + ("回血" if HEAL[m] else "同时打两只"), "#3FA34D" if HEAL[m] else TCOL[m], lambda: self.put(6)))
        if 7 in ok: it.append((f"{len(it)+1} 守住\n挡住这回合", "#6C5FB0", lambda: self.put(7)))
        for a in (8, 9):
            if a in ok: it.append((f"{len(it)+1} 换上\n{NAMES[self.team[0][b[a-8]]]}", "#5B6573", lambda a=a: self.put(a)))
        if k and s["hp"][0][s["act"][0][0]]: it.append(("返回\n重选上一只", "#A9B3C1", self.order))
        self.buttons(it); self.say(("先" if not k else "再") + f"给{self.name(0, k)}下令。" + (f"（{self.name(0, 0)}：{self.plan(0, 0, self.cmd[0])}）" if k and s["hp"][0][s["act"][0][0]] else ""))
    def move(self, x):
        t = [f for f in (0, 1) if self.s["hp"][1][self.s["act"][1][f]]]; self.snd.play("click")
        if len(t) == 1: self.put(2 * x + t[0]); return
        self.wait_aim = x; self.say("打谁？点上面的怪兽，或者点按钮。"); self.buttons([(f"{f+1} 打\n{self.name(1, f)}", "#C2453A", lambda f=f: self.aim(f)) for f in t] + [("返回\n换个招式", "#A9B3C1", self.next)])
    def aim(self, f):
        if self.wait_aim is not None and not self.busy and self.s["hp"][1][self.s["act"][1][f]]: self.put(2 * self.wait_aim + f)
    def put(self, a):
        if self.busy: return
        self.snd.play("click"); self.cmd.append(a); self.next()
    def go(self, a, b): self.buttons([]); self.scene(); self.t0 = time.time(); self.think = None; self.thinking(); self.root.after(120, self.clock); self.me = [a, b]; self.asked = self.runs.get(); self.used = self.eng.get(); self.ask([(f"P {a} {b} {self.used} {self.asked}", "ES"), ("T", "T")], self.done)
    def clock(self):
        """while the opponent thinks: a bubble between its two monsters and the seconds"""
        if self.t0 is None: return
        v = time.time() - self.t0; c = self.c; c.delete("think"); n = "电脑加速" if self.pc and self.used else ENG[self.used]; self.say(f"对手正在用 {n} 想……　{v:.1f} 秒")
        c.create_oval(497, 84, 593, 136, fill="white", outline=ECOL[self.used], width=2, tags="think"); c.create_oval(538, 140, 552, 152, fill="white", outline=ECOL[self.used], width=2, tags="think"); c.create_text(545, 109, text="·" * (1 + int(v * 4) % 3) if v < 1 else f"{v:.1f} 秒", font=(F, 20 if v < 1 else 14, "bold"), fill=ECOL[self.used], tags="think"); self.root.after(80, self.clock)
    def enable(self):
        on = bool(self.s and not self.s["over"])
        for b, v in zip(self.tb, (not self.busy, on or self.auto, on and not self.busy and not self.auto, on and not self.busy and not self.auto)): b.config(state="normal" if v else "disabled")
        self.tb[1].config(text="停下" if self.auto else "自动对战")
    # ---- showing a round step by step
    def done(self, r):
        e, now, t, o = r[0], state(r[1]), r[2], self.s; it = e[:2]; ev = [e[7 + 6 * i:13 + 6 * i] for i in range(e[6])]
        self.think = dict(cells=t[0], eng=self.used, runs=self.asked, battles=e[4], us=e[3], act=o["act"], did=it, live=[o["hp"][1][o["act"][1][k]] > 0 for k in (0, 1)], top=[t[1 + 4 * i:5 + 4 * i] for i in range((len(t) - 1) // 4)]); self.thinking(); self.play_round(o, now, [self.me, it], ev)
    def run(self, beats):
        if not beats: return
        (ms, f), rest = beats[0], beats[1:]; f(); self.root.after(max(1, int(ms * (.45 if self.auto or self.quick else 1))), lambda: self.run(rest))
    def play_round(self, o, now, acts, ev):
        self.busy = True; self.enable(); v = dict(o, hp=[list(h) for h in o["hp"]], act=[list(a) for a in o["act"]], over=0); self.s = v; c, snd, b, story = self.c, self.snd.play, [], []; hp = [list(h) for h in o["hp"]]; act = [list(a) for a in o["act"]]; shield = [(q, k) for q in (0, 1) for k in (0, 1) if acts[q][k] == 7 and hp[q][act[q][k]]]; own = lambda q: "对手的" if q else "你的"
        def dome():
            for q, k in shield: x, y = XY[q][k]; c.create_oval(x - 84, y - 80, x + 84, y + 84, outline="#6C5FB0", width=4)
        def draw(off={}, hide=(), extra=None): self.scene(off, hide, lambda: (dome(), extra and extra()))
        def enter(q, k, i):
            def go(): v["act"][q][k] = i; snd("switch", side(q, k)); self.say(("对手" if q else "你") + f"换上了{NAMES[self.team[q][i]]}。")
            b.append((1, go)); act[q][k] = i; story.append(("对手" if q else "你") + f"换上{NAMES[self.team[q][i]]}")
            for z in range(6, -1, -1): b.append((26, lambda z=z: draw({(q, k): ((1 if q else -1) * z * 24, 0)} if z else {})))
            b.append((160, lambda: None))
        b.append((350, draw)); old = [bench(a) for a in act]
        for q in (0, 1):
            for k in (0, 1):
                if acts[q][k] > 7: enter(q, k, old[q][acts[q][k] - 8])
        if shield: b.append((320, lambda: ([snd("shield", side(q, k)) for q, k in shield], self.say("、".join(own(q) + self.name(q, k) for q, k in shield) + "守住了，这回合打不动。")))); story.append("、".join(NAMES[self.team[q][act[q][k]]] for q, k in shield) + "守住")
        n = 0
        while n < len(ev):
            who, did = ev[n][:2]; g = [ev[n]]; n += 1
            while n < len(ev) and ev[n][0] == who: g.append(ev[n]); n += 1
            q, k = who >> 1, who & 1; i = act[q][k]; m = self.team[q][i]; x0, y0 = XY[q][k]; me = own(q) + NAMES[m]
            if did == 6 and HEAL[m]:
                a0 = hp[q][i]; a1 = min(o["max"][q][i], a0 + g[0][5]); hp[q][i] = a1; story.append(f"{NAMES[m]}回血"); b.append((1, lambda me=me, m=m, q=q, k=k: (snd("heal", side(q, k)), self.say(f"{me}用了{SPECIAL[m]}，回了血。"))))
                for z in range(1, 11):
                    def f(z=z, q=q, i=i, a0=a0, a1=a1, x0=x0, y0=y0): v["hp"][q][i] = round(a0 + (a1 - a0) * z / 10); draw(extra=lambda: [c.create_text(x0 - 50 + 25 * j, y0 + 55 - z * 9 - j * 37 % 50, text="+", font=(F, 18, "bold"), fill="#3FA34D") for j in range(5)])
                    b.append((36, f))
                b.append((160, draw)); continue
            ty = TYPES.index(TYPES[MTYPE[m][did >> 1]]) if did < 6 else m; word = MOVES[m][did >> 1] if did < 6 else SPECIAL[m]; hits = []; b.append((1, lambda me=me, word=word, ty=ty, q=q, k=k: (snd(f"t{ty}", side(q, k)), self.say(f"{me}用了{word}！"))))
            for _, _, t, h, cr, d in g: hits.append((t >> 1, t & 1, act[t >> 1][t & 1], h, cr, d))
            for z in range(1, 12):
                def f(z=z, q=q, k=k, x0=x0, y0=y0, hits=tuple(hits), col=TCOL[ty]):
                    j = (4 - abs(z - 4)) * 6 if z < 8 else 0; s_ = -1 if q else 1
                    def fly():
                        for a, e_, _, h, _, _ in hits:
                            x1, y1 = XY[a][e_]; y1 -= 0 if h else 75
                            for w in range(8):
                                p = z / 11 - w * .04
                                if 0 < p: r = 4 + w % 3 * 3; x, y = x0 + (x1 - x0) * p + w * 53 % 34 - 17, y0 + (y1 - y0) * p - 90 * p * (1 - p) + w * 31 % 30 - 15; c.create_rectangle(x - r, y - r, x + r, y + r, fill=col, outline="")
                    draw({(q, k): (s_ * j, -s_ * j)} if j else {}, extra=fly)
                b.append((29, f))
            b.append((1, lambda hits=tuple(hits): [snd("block" if h == 2 else "miss" if not (h and d) else "crit" if cr else "hit", side(a, e_)) for a, e_, _, h, cr, d in hits]))
            pre = {(a, i_): hp[a][i_] for a, _, i_, *_ in hits}
            for a, e_, i_, h, cr, d in hits: hp[a][i_] = max(0, hp[a][i_] - d); story.append(f"{NAMES[m]}用{word}打{NAMES[self.team[a][i_]]}" + (f" {d} 点" + ("（会心）" if cr else "") if h == 1 and d else "，被挡住" if h == 2 else "，没打中"))
            post = {key: hp[key[0]][key[1]] for key in pre}
            for z in range(1, 14):
                def f(z=z, hits=tuple(hits), pre=pre, post=post):
                    off = {}
                    for a, e_, i_, h, cr, d in hits:
                        p0, p1 = pre[a, i_], post[a, i_]; v["hp"][a][i_] = p1 if z == 13 else round(p0 + (p1 - p0) * min(1, z / 10))
                        off[a, e_] = ((9 if cr else 6) * (1 if z % 2 else -1) if z < 8 and h == 1 and d else 0, 0)
                    def nums():
                        for a, e_, i_, h, cr, d in hits: x1, y1 = XY[a][e_]; c.create_text(x1 + 78, y1 - 10 - z * 3, text=f"-{d}" + ("！" if cr else "") if h == 1 and d else "挡住了" if h == 2 else "没打中", font=(F, 22 if cr else 18, "bold"), fill="#D13B3B" if h == 1 and d else "#5B6573")
                    draw(off, extra=nums)
                b.append((32, f))
            fell = [(a, e_) for a, e_, i_, *_ in hits if pre[a, i_] and not post[a, i_]]
            if fell:
                b.append((1, lambda fell=fell: ([snd("faint", side(*x)) for x in fell], self.say("、".join(own(a) + self.name(a, e_) for a, e_ in fell) + "倒下了。")))); story[-1] += "，打倒了"
                for z in range(1, 9): b.append((42, lambda z=z, fell=fell: draw({x: (0, z * 6) for x in fell}, fell if z % 2 == 0 else ())))
            b.append((140, draw))
        for q in (0, 1):
            for k in (0, 1):
                if now["act"][q][k] != act[q][k]: enter(q, k, now["act"][q][k])
        def end():
            self.same = v["hp"] == now["hp"] and v["act"] == now["act"]; self.s = now; self.busy = False; self.line = "；".join(story) + "。"; self.scene(); self.enable()
            if now["over"]: self.auto = False; self.enable(); self.buttons([]); self.say(self.line); snd("win" if now["over"] == 1 else "lose")
            elif self.auto: self.say(self.line); self.later(250)
            elif now["turn"] % 10 == 0 and now["turn"] <= 40: snd("fierce"); self.order(); self.say(self.line + "\n战斗越来越激烈，伤害变成 1.5 倍，回血减半！" + self.log.cget("text"))
            else: self.order(); self.say(self.line + "\n" + self.log.cget("text"))
        b.append((1, end)); self.run(b)
    # ---- help and automatic play
    def later(self, ms):
        if self.job: self.root.after_cancel(self.job)
        self.job = self.root.after(ms, self.step)
    def step(self):
        if not self.auto or not self.s or self.s["over"]: return
        if self.busy: self.later(60)
        else: self.hint()
    def hint(self): self.ask([(f"H {1 + self.info['hw']} {self.runs.get()}", "H")], self.hinted)        # advice always comes from the fastest engine
    def hinted(self, r):
        a, b, w, _ = r[0]; s = self.s; self.advice = [a, b]; t = "，".join(f"{self.name(0, k)}：{self.plan(0, k, x)}" for k, x in enumerate((a, b)) if s["hp"][0][s["act"][0][k]]); self.enable()
        if self.auto: self.go(a, b)
        else: self.say(f"建议——{t}。你的胜算大约 {w}%。")
    def toggle(self):
        self.auto = not self.auto; self.enable()
        if self.auto: self.buttons([]); self.step()
        elif not self.busy: self.order()
    def bench(self): self.used = 0; self.t0 = time.time(); self.root.after(120, self.wait_bench); self.ask([(f"B {BENCH}", "B")], self.benched)
    def wait_bench(self):
        if self.t0 is not None: self.say(f"几种方法各算一遍同一个局面……　{time.time() - self.t0:.1f} 秒"); self.root.after(80, self.wait_bench)
    def benched(self, r):
        *us, n, bad = r[0]; self.order(); c = self.c; c.create_rectangle(150, 90, 810, 410, fill="white", outline="#004098", width=2); c.create_text(480, 120, text=f"同一个局面，各模拟 {n:,} 场", font=(F, 15, "bold")); top = max(us)
        for i, u in enumerate(us[:2 + self.info["hw"]]): y = 160 + i * 66; w = max(3, 320 * u / top); c.create_text(270, y + 17, anchor="e", text="电脑加速" if self.pc and i else ENG[i], font=(F, 13), fill=ECOL[i]); c.create_rectangle(285, y, 285 + w, y + 34, fill=ECOL[i], outline=""); c.create_text(295 + w, y + 17, anchor="w", text=span(u / 1e6) + ("" if not i else f"　快 {us[0] / max(u, 1):.1f} 倍" if us[0] / max(u, 1) < 20 else f"　快 {us[0] / max(u, 1):.0f} 倍"), font=(F, 12, "bold"))
        c.create_text(480, 380, text="几种方法算出的结果完全一样" if not bad else "注意：结果不一样！", font=(F, 13, "bold"), fill="#3FA34D" if not bad else "#D13B3B")
    def new(self):
        if not self.busy: self.snd.play("click"); self.select()
def main():
    a = argparse.ArgumentParser(); a.add_argument("--port", default="COM3"); a.add_argument("--pc", action="store_true"); a = a.parse_args(); root = tk.Tk()
    try:
        link = PcBoard() if a.pc else Board(a.port); info = link.hello()
        if info["name"] != "monster2": raise LinkError("板子上装的是别的程序，请双击 play.bat 重新下载")
    except LinkError as e:
        from tkinter import messagebox
        root.withdraw(); messagebox.showerror("连不上板子", f"{e}\n\n没有板子也可以玩：play.bat pc"); return
    g = Game(root, link, info); root.mainloop(); g.snd.close(); link.close()
if __name__ == "__main__": main()
