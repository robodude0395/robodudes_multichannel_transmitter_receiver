#!/usr/bin/env python3
"""Live visualizer for the input bring-up test (throwaway, Phase 0).

Reads the lines printed by src/main.cpp over USB CDC and draws the transmitter
front view. Needs Tkinter (stdlib) and pyserial (not needed for --demo).

  python3 visualizer.py                  # auto-detect /dev/ttyACM* or /dev/ttyUSB*
  python3 visualizer.py --port /dev/ttyACM0
  python3 visualizer.py --demo           # synthetic data, no hardware
"""
import argparse
import glob
import math
import queue
import re
import threading
import time
import tkinter as tk
from collections import deque

# ---- Axis mapping [verify] -------------------------------------------------
# Schematic (inputs.kicad_sch): AXIS1..3 = Gimbal 1 X, Y, Z; AXIS4..6 = Gimbal 2
# X, Y, Z. Which gimbal is physically left or right is NOT documented, so
# Gimbal 1 = left is a guess. Edit here. Each entry: (index into AX, invert).
# Order per gimbal: x, y, twist (Z).
AXIS_MAP = {
    "L": [(0, False), (1, False), (2, False)],   # AXIS1, AXIS2, AXIS3
    "R": [(3, False), (4, False), (5, False)],   # AXIS4, AXIS5, AXIS6
}
# -----------------------------------------------------------------------------

# Expander bit names, same order as NAMES[] in src/main.cpp (bit 0..15).
NAMES = ["STICK_BTN_L", "STICK_BTN_R", "TOG1", "TOG2", "TRIG1", "TRIG2",
         "DPAD_L_UP", "DPAD_L_DOWN", "DPAD_L_LEFT", "DPAD_L_RIGHT",
         "DPAD_R_UP", "DPAD_R_DOWN", "DPAD_R_LEFT", "DPAD_R_RIGHT",
         "SPARE_P16", "SPARE_P17"]
USED = 14  # bits 14, 15 are spare and ignored

AX_RE = re.compile(r"AX:\s*((?:\d+\s+){5}\d+)\s*POT:\s*(\d+)\s+(\d+)\s*VBAT:\s*(\d+)"
                   r"(?:\s*\(\s*(\d+)\s*mV)?")
IO_RE = re.compile(r"IO:\s*([01]{8})_([01]{8})")

LIT, OFF, LINE, BG = "#ffb000", "#888888", "#222222", "#e8e8e8"
BAR, BAD = "#3070d0", "#d02020"


def parse_line(line):
    """Return ('data', dict), ('log', text) or None for anything else."""
    line = line.strip()
    m = AX_RE.search(line)
    if m:
        vals = [int(v) for v in m.group(1).split()]
        d = {"ax": vals, "pot": [int(m.group(2)), int(m.group(3))],
             "vbat_raw": int(m.group(4)),
             "vbat_mv": int(m.group(5)) if m.group(5) else None, "io": None}
        io = IO_RE.search(line)
        if io:
            d["io"] = int(io.group(1) + io.group(2), 2)  # P1 byte _ P0 byte
        return ("data", d)
    if line.startswith(("CHANGED:", "ERROR:", "TCA9555", "I2C scan", "===")):
        return ("log", line)
    return None


# ---- Background data sources (feed a queue; never touch Tk) ----------------
def serial_thread(q, port, baud, stop):
    ports = lambda: sorted(glob.glob("/dev/ttyACM*") + glob.glob("/dev/ttyUSB*"))
    while not stop.is_set():
        try:
            import serial
        except ImportError:
            q.put(("status", "pyserial missing: pip install pyserial"))
            stop.wait(2)
            continue
        name = port or (ports() or [None])[0]
        if not name:
            q.put(("status", "disconnected (waiting for a serial port)"))
            stop.wait(1)
            continue
        try:
            with serial.Serial(name, baud, timeout=0.2) as s:
                q.put(("status", "connected " + name))
                while not stop.is_set():
                    raw = s.readline()
                    if raw:
                        r = parse_line(raw.decode("ascii", "replace"))
                        if r:
                            q.put(r)
        except Exception as e:  # unplugged, busy, permission denied
            q.put(("status", "disconnected (%s)" % e))
            stop.wait(1)


def demo_thread(q, stop):
    q.put(("status", "demo data"))
    t0 = time.time()
    last = 0xFFFF
    while not stop.is_set():
        t = time.time() - t0
        ax = [int(2047 + 2000 * f(t * k)) for k, f in
              ((0.7, math.sin), (0.9, math.cos), (0.5, math.sin),
               (0.8, math.cos), (0.6, math.sin), (1.1, math.cos))]
        pot = [int(2047 + 2047 * math.sin(t * 0.4)), int(2047 + 2047 * math.cos(t * 0.3))]
        word = 0xFFFF
        word &= ~(1 << (int(t * 2) % USED))           # one control "pressed" at a time
        if int(t) % 5 == 4:
            word &= ~(1 << 2)                          # TOG1 also on for a second
        vbat = 2300 + int(200 * math.sin(t * 0.2))
        io = "IO:%s_%s" % (format(word >> 8, "08b"), format(word & 0xFF, "08b"))
        if int(t) % 20 == 19:
            io = "IO: n/a (expander error)"
        if word != last and not io.startswith("IO: n/a"):
            for i in range(USED):
                if (word ^ last) >> i & 1:
                    q.put(("log", "CHANGED: %s %s" % (NAMES[i], "released" if word >> i & 1 else "pressed")))
        last = word
        q.put(parse_line("AX: %s POT: %d %d VBAT: %d (%d mV approx) %s PRESSED: -" % (
            " ".join(map(str, ax)), pot[0], pot[1], vbat, vbat * 3300 * 2 // 4095, io)))
        stop.wait(0.1)


# ---- GUI -------------------------------------------------------------------
class App:
    def __init__(self, root, q):
        self.root, self.q = root, q
        self.d = None            # latest data dict
        self.status = "starting"
        self.log = deque(maxlen=15)
        self.canvas = tk.Canvas(root, width=660, height=430, bg=BG, highlightthickness=0)
        self.canvas.pack(side="left")
        side = tk.Frame(root, padx=8)
        side.pack(side="left", fill="y")
        self.info = tk.Label(side, justify="left", anchor="nw", font=("TkFixedFont", 10), width=44)
        self.info.pack(anchor="nw")
        self.logbox = tk.Label(side, justify="left", anchor="nw", font=("TkFixedFont", 9),
                               width=44, height=15)
        self.logbox.pack(anchor="nw", pady=8)
        self.tick()

    def tick(self):
        try:
            while True:
                kind, val = self.q.get_nowait()
                if kind == "data":
                    self.d = val
                elif kind == "log":
                    self.log.append(val)
                else:
                    self.status = val
                    if val.startswith("disconnected"):
                        self.d = None
        except queue.Empty:
            pass
        self.draw()
        self.root.after(33, self.tick)

    def pressed(self, name):
        i = NAMES.index(name)
        return bool(self.d and self.d["io"] is not None and not (self.d["io"] >> i) & 1)

    def axis(self, side, n):
        idx, inv = AXIS_MAP[side][n]
        v = self.d["ax"][idx] if self.d else 2048
        return 4095 - v if inv else v

    # drawing helpers
    def bar(self, x, y, w, v, label):
        c = self.canvas
        c.create_rectangle(x, y, x + w, y + 9, outline=LINE, fill="white")
        c.create_rectangle(x, y, x + w * v / 4095, y + 9, outline="", fill=BAR if self.d else OFF)
        c.create_text(x, y - 1, text="%s %s" % (label, v if self.d else "-"), anchor="sw", font=("TkDefaultFont", 8))

    def button(self, x, y, w, h, name, text=None):
        on = self.pressed(name)
        self.canvas.create_rectangle(x, y, x + w, y + h, fill=LIT if on else OFF, outline=LINE, width=2)
        self.canvas.create_text(x + w / 2, y + h / 2, text=text or name, font=("TkDefaultFont", 8))

    def dpad(self, cx, cy, side):
        for nm, pts in (("UP", (0, -34, -12, -16, 12, -16)), ("DOWN", (0, 34, -12, 16, 12, 16)),
                        ("LEFT", (-34, 0, -16, -12, -16, 12)), ("RIGHT", (34, 0, 16, -12, 16, 12))):
            xy = [cx + p if i % 2 == 0 else cy + p for i, p in enumerate(pts)]
            on = self.pressed("DPAD_%s_%s" % (side, nm))
            self.canvas.create_polygon(xy, fill=LIT if on else OFF, outline=LINE, width=2)
        self.canvas.create_text(cx, cy + 50, text="D-pad " + side, font=("TkDefaultFont", 8))

    def gimbal(self, cx, cy, side, btn):
        c, r = self.canvas, 52
        x, y, z = (self.axis(side, n) for n in range(3))
        c.create_oval(cx - r, cy - r, cx + r, cy + r, outline=LINE, width=2, fill="white")
        c.create_line(cx - r, cy, cx + r, cy, fill="#cccccc")
        c.create_line(cx, cy - r, cx, cy + r, fill="#cccccc")
        px, py = cx + (x / 4095 - 0.5) * 2 * (r - 8), cy - (y / 4095 - 0.5) * 2 * (r - 8)
        c.create_oval(px - 8, py - 8, px + 8, py + 8, fill=BAR if self.d else OFF, outline=LINE)
        # twist: arc around the gimbal, sweeping from 12 o'clock by +-135 deg
        c.create_arc(cx - r - 6, cy - r - 6, cx + r + 6, cy + r + 6, start=90, extent=-(z / 4095 - 0.5) * 270,
                     style="arc", outline=BAR if self.d else OFF, width=5)
        on = self.pressed(btn)
        c.create_oval(cx - 66, cy - 66, cx - 44, cy - 44, fill=LIT if on else OFF, outline=LINE, width=2)
        c.create_text(cx - 55, cy - 76, text=btn, font=("TkDefaultFont", 7))
        for n, lab in enumerate(("X", "Y", "Twist")):
            self.bar(cx - 60, cy + 82 + n * 22, 120, (x, y, z)[n], lab)

    def toggle(self, cx, cy, name):
        c, on = self.canvas, self.pressed(name)  # pressed = bit 0 = lever up
        c.create_rectangle(cx - 12, cy - 16, cx + 12, cy + 16, fill="white", outline=LINE, width=2)
        c.create_line(cx, cy, cx, cy - 24 if on else cy + 24, width=6, fill=LIT if on else OFF)
        c.create_text(cx, cy + 36, text="%s (0 = up)" % name, font=("TkDefaultFont", 8))

    def draw(self):
        c = self.canvas
        c.delete("all")
        c.create_rectangle(10, 40, 650, 420, outline=LINE, width=3, fill="#f8f8f8")
        self.button(70, 12, 110, 26, "TRIG1")
        self.button(480, 12, 110, 26, "TRIG2")
        c.create_rectangle(235, 70, 425, 175, outline=LINE, width=3, fill="#203040")
        c.create_text(330, 122, text="1.8\" TFT", fill="#8ab")
        self.dpad(150, 120, "L")
        self.dpad(510, 120, "R")
        self.gimbal(110, 260, "L", "STICK_BTN_L")
        self.gimbal(550, 260, "R", "STICK_BTN_R")
        for n, y in enumerate((205, 245)):
            self.bar(250, y, 160, self.d["pot"][n] if self.d else 0, "POT%d" % (n + 1))
        self.toggle(285, 330, "TOG1")
        self.toggle(375, 330, "TOG2")
        d = self.d
        lines = ["Link: " + self.status]
        if d:
            lines.append("Battery: %s mV approx (raw %d)" % (d["vbat_mv"] if d["vbat_mv"] is not None else "?", d["vbat_raw"]))
            lines.append("Expander: " + ("OK" if d["io"] is not None else "ERROR"))
            names = [NAMES[i] for i in range(USED) if d["io"] is not None and not (d["io"] >> i) & 1]
            lines.append("Pressed: " + (", ".join(names) or "-"))
        else:
            lines.append("No data")
        self.info.config(text="\n".join(lines), fg=BAD if d and d["io"] is None else "black")
        self.logbox.config(text="\n".join(self.log))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", help="serial port (default: first /dev/ttyACM* or /dev/ttyUSB*)")
    ap.add_argument("--baud", type=int, default=115200, help="ignored over USB CDC")
    ap.add_argument("--demo", action="store_true", help="synthetic data, no hardware")
    a = ap.parse_args()
    q, stop = queue.Queue(), threading.Event()
    target = (demo_thread, (q, stop)) if a.demo else (serial_thread, (q, a.port, a.baud, stop))
    threading.Thread(target=target[0], args=target[1], daemon=True).start()
    root = tk.Tk()
    root.title("Transmitter input visualizer")
    App(root, q)
    try:
        root.mainloop()
    finally:
        stop.set()


if __name__ == "__main__":
    main()
