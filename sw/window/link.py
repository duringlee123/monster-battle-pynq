"""Talks to the board over the serial port, using only Windows itself (no pyserial needed)."""
import ctypes as C, ctypes.wintypes as W, time
K = C.WinDLL("kernel32", use_last_error=True)
K.CreateFileW.restype = W.HANDLE; K.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, C.c_void_p, W.DWORD, W.DWORD, W.HANDLE]
for f in ("ReadFile", "WriteFile"): getattr(K, f).argtypes = [W.HANDLE, C.c_void_p, W.DWORD, C.POINTER(W.DWORD), C.c_void_p]
K.CloseHandle.argtypes = [W.HANDLE]; K.PurgeComm.argtypes = [W.HANDLE, W.DWORD]

class DCB(C.Structure):
    _fields_ = [("len", W.DWORD), ("baud", W.DWORD), ("flags", W.DWORD), ("r", W.WORD), ("xon", W.WORD), ("xoff", W.WORD),
                ("size", C.c_byte), ("parity", C.c_byte), ("stop", C.c_byte), ("c", C.c_byte * 5), ("r1", W.WORD)]
class LinkError(Exception): pass

class Board:
    def __init__(self, port="COM3", baud=115200):
        h = K.CreateFileW("\\\\.\\" + port, 0xC0000000, 0, None, 3, 0, None)
        if h in (None, W.HANDLE(-1).value):
            e = C.get_last_error(); raise LinkError({2: f"找不到 {port}，板子没接好？", 5: f"{port} 被别的程序占用（关掉 SDK Terminal 再试）"}.get(e, f"打不开 {port}，错误 {e}"))
        self.h = h; d = DCB(); d.len = C.sizeof(d); K.GetCommState(W.HANDLE(h), C.byref(d))
        d.baud, d.flags, d.size, d.parity, d.stop = baud, 1, 8, 0, 0            # no flow control
        if not K.SetCommState(W.HANDLE(h), C.byref(d)): raise LinkError("串口参数设置失败")
        K.SetCommTimeouts(W.HANDLE(h), C.byref((W.DWORD * 5)(1, 0, 20, 0, 1000))); self.buf = b""; self.clear()
    def clear(self): K.PurgeComm(self.h, 0xF); self.buf = b""
    def close(self):
        if self.h: K.CloseHandle(self.h); self.h = None
    def send(self, s):
        b = (s + "\n").encode(); n = W.DWORD()
        if not K.WriteFile(self.h, b, len(b), C.byref(n), None) or n.value != len(b): raise LinkError("发送失败，板子断开了？")
    def line(self, timeout=3.0):
        """Next line whose check code is right, as a list of fields."""
        end = time.time() + timeout; b = C.create_string_buffer(256); n = W.DWORD()
        while True:
            while b"\n" in self.buf:
                s, self.buf = self.buf.split(b"\n", 1); s = s.strip()
                if len(s) < 4 or s[-3:-2] != b"*": continue
                x = 0
                for c in s[:-3]: x ^= c
                if b"%02X" % x == s[-2:]: return s[:-3].decode("ascii", "replace").split()
            if time.time() > end: raise LinkError("板子没有回应")
            if not K.ReadFile(self.h, b, 256, C.byref(n), None): raise LinkError("读取失败，板子断开了？")
            self.buf += b.raw[:n.value]
    def hello(self, tries=8):
        """Line up with the board: send a random number and drop everything until the board sends that number back.
        (It also introduces itself when it starts; without this every later answer could be one line late.)"""
        import random
        self.send("")
        for _ in range(tries):
            token = str(random.randrange(1, 10**9)); self.send("V " + token); end = time.time() + .6
            try:
                while time.time() < end:
                    f = self.line(max(.05, end - time.time()))
                    if f[0] == "V" and f[-1] == token: return dict(name=f[1], turns=int(f[2]), hw=int(f[3]))
            except LinkError: pass
        raise LinkError("板子没有回应。先双击 play.bat 把游戏下载到板子上")
    def ask(self, s, want, timeout=3.0):
        """Send one command and return the answers named in want, e.g. "ES" = an E line and then an S line."""
        self.send(s); out = []
        for w in want:
            f = self.line(timeout)
            if f[0] == "X": raise LinkError("板子拒绝了命令：" + " ".join(f[1:]))
            if f[0] != w: raise LinkError(f"回复不对：要 {w}，收到 {f}")
            out.append([int(v) if v.isdigit() else v for v in f[1:]])
        return out

class PcBoard(Board):
    """The same game program running on this PC, for playing without a board."""
    def __init__(self):
        import subprocess, os, threading, queue
        exe = os.path.join(os.path.dirname(os.path.abspath(__file__)), "bin", "monster2_pc.exe")
        if not os.path.exists(exe): raise LinkError("没有 sw/window/bin/monster2_pc.exe，先运行 sw/build_pc.sh")
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, creationflags=0x08000000); self.q = queue.Queue(); self.buf = b""
        def pump():
            for l in self.p.stdout: self.q.put(l)
        threading.Thread(target=pump, daemon=True).start()
    def clear(self):
        time.sleep(.1)
        while not self.q.empty(): self.q.get()
    def close(self):
        if self.p: self.p.kill(); self.p = None
    def send(self, s): self.p.stdin.write((s + "\n").encode()); self.p.stdin.flush()
    def line(self, timeout=3.0):
        import queue
        while True:
            try: s = self.q.get(timeout=timeout).strip()
            except queue.Empty: raise LinkError("程序没有回应")
            x = 0
            for c in s[:-3]: x ^= c
            if len(s) > 3 and b"%02X" % x == s[-2:]: return s[:-3].decode().split()
