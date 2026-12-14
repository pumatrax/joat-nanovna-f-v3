#!/usr/bin/env python3
# Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later
"""JoAT SDR screen viewer for the NanoVNA-F V3 (firmware V1.5 and later).

Plug the analyzer into USB, turn it on, then run:
    python3 joatview.py              # finds the port by itself, opens a window
    python3 joatview.py --web        # view in a browser at http://localhost:8800 (no tkinter needed)
    python3 joatview.py --port /dev/cu.usbmodemJ0ATVNA11

In the window: click to tap the screen, Left / Right / Enter for the three buttons, S saves a screenshot (PNG),
+ / - change the size, Q quits.

The analyzer sends its drawing commands (fill, text, line, circle) instead of pixels, so updates are small and
the picture is exact. Needs pyserial:  pip3 install pyserial
"""
import argparse, os, struct, sys, threading, time, zlib

W, H = 800, 480
HEADER = bytes([0xA5, 0x5A, ord('J'), ord('V'), 1])
FCHARS = ' -./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ+%()=><,!?'
FONT = [[0, 0, 0, 0, 0], [8, 8, 8, 8, 8], [0, 96, 96, 0, 0], [32, 16, 8, 4, 2], [62, 81, 73, 69, 62], [0, 66, 127, 64, 0],
        [66, 97, 81, 73, 70], [33, 65, 69, 75, 49], [24, 20, 18, 127, 16], [39, 69, 69, 69, 57], [60, 74, 73, 73, 48],
        [1, 113, 9, 5, 3], [54, 73, 73, 73, 54], [6, 73, 73, 41, 30], [0, 54, 54, 0, 0], [126, 17, 17, 17, 126],
        [127, 73, 73, 73, 54], [62, 65, 65, 65, 34], [127, 65, 65, 34, 28], [127, 73, 73, 73, 65], [127, 9, 9, 9, 1],
        [62, 65, 73, 73, 122], [127, 8, 8, 8, 127], [0, 65, 127, 65, 0], [32, 64, 65, 63, 1], [127, 8, 20, 34, 65],
        [127, 64, 64, 64, 64], [127, 2, 12, 2, 127], [127, 4, 8, 16, 127], [62, 65, 65, 65, 62], [127, 9, 9, 9, 6],
        [62, 65, 81, 33, 94], [127, 9, 25, 41, 70], [70, 73, 73, 73, 49], [1, 1, 127, 1, 1], [63, 64, 64, 64, 63],
        [31, 32, 64, 32, 31], [63, 64, 56, 64, 63], [99, 20, 8, 20, 99], [7, 8, 112, 8, 7], [97, 81, 73, 69, 67],
        [8, 8, 62, 8, 8], [35, 19, 8, 100, 98], [0, 28, 34, 65, 0], [0, 65, 34, 28, 0], [20, 20, 20, 20, 20],
        [65, 34, 20, 8, 0], [8, 20, 34, 65, 0], [0, 80, 48, 0, 0], [0, 0, 95, 0, 0], [2, 1, 81, 9, 6]]


def rgb(c):
    """RGB565 to 3 bytes, the same way the simulator converts."""
    return bytes(((c >> 11) << 3, ((c >> 5) & 63) << 2, (c & 31) << 3))


class Screen:
    """An 800x480 RGB picture redrawn from the analyzer's commands, matching the firmware's gfx.c exactly."""

    def __init__(self):
        self.fb = bytearray(W * H * 3)
        self.version = 0          # bumps on every change, so displays know when to refresh
        self.synced = False
        self.buf = bytearray()

    # ---- drawing, as in gfx.c ----
    def fill(self, x, y, w, h, c):
        if x < 0: w += x; x = 0
        if y < 0: h += y; y = 0
        if x + w > W: w = W - x
        if y + h > H: h = H - y
        if w <= 0 or h <= 0: return
        row = rgb(c) * w
        for yy in range(y, y + h):
            o = (yy * W + x) * 3
            self.fb[o:o + w * 3] = row

    def glyph(self, x, y, s, fg, bg, ch):
        g = FONT[FCHARS.index(ch)] if ch in FCHARS else FONT[0]
        f, b = rgb(fg), rgb(bg)
        for r in range(8):
            row = b''.join((f if (col < 5 and r < 7 and (g[col] >> r) & 1) else b) * s for col in range(6))
            for a in range(s):
                yy = y + r * s + a
                o = (yy * W + x) * 3
                self.fb[o:o + len(row)] = row

    def line(self, x0, y0, x1, y1, th, c):
        dx, dy = abs(x1 - x0), abs(y1 - y0)
        sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
        e = dx - dy
        if dy == 0: self.fill(min(x0, x1), y0, dx + 1, th, c); return
        if dx == 0: self.fill(x0, min(y0, y1), th, dy + 1, c); return
        while True:
            self.fill(x0, y0, th, th, c)
            if x0 == x1 and y0 == y1: break
            e2 = 2 * e
            if e2 > -dy: e -= dy; x0 += sx
            if e2 < dx: e += dx; y0 += sy

    def circle(self, cx, cy, r, kx, ky, kr, c):
        def cpix(x, y):
            if (x - kx) ** 2 + (y - ky) ** 2 <= kr * kr: self.fill(x, y, 1, 1, c)
        x, y, e = r, 0, 1 - r
        while x >= y:
            for px, py in ((cx + x, cy + y), (cx - x, cy + y), (cx + x, cy - y), (cx - x, cy - y),
                           (cx + y, cy + x), (cx - y, cy + x), (cx + y, cy - x), (cx - y, cy - x)):
                cpix(px, py)
            y += 1
            if e < 0: e += 2 * y + 1
            else: x -= 1; e += 2 * (y - x) + 1

    # ---- command stream ----
    SIZES = {1: 11, 2: 11, 3: 12, 4: 15}

    def feed(self, data):
        """Take raw bytes from the analyzer; returns True if the picture changed."""
        self.buf += data
        b, i, changed = self.buf, 0, False
        while True:
            if not self.synced:
                j = b.find(HEADER, i)
                if j < 0: i = max(i, len(b) - len(HEADER) + 1); break
                if len(b) < j + 9: i = j; break
                i = j + 9; self.synced = True; continue
            if i >= len(b): break
            op = b[i]
            if op == 0xA5:                                   # a new header: the analyzer is about to redraw everything
                if len(b) < i + 9: break
                if b[i:i + 5] == HEADER: i += 9; continue
                self.synced = False; i += 1; continue
            n = self.SIZES.get(op)
            if n is None: self.synced = False; i += 1; continue   # lost track: wait for the next header
            if len(b) < i + n: break
            p = b[i + 1:i + n]
            if op == 1: self.fill(*struct.unpack('<5H', p))
            elif op == 2:
                x, y, s, fg, bg, ch = struct.unpack('<HHBHHB', p); self.glyph(x, y, s, fg, bg, chr(ch))
            elif op == 3:
                x0, y0, x1, y1, th, c = struct.unpack('<hhhhBH', p); self.line(x0, y0, x1, y1, th, c)
            elif op == 4: self.circle(*struct.unpack('<hhhhhhH', p))
            i += n; changed = True
        del self.buf[:i]
        if changed: self.version += 1
        return changed

    def ppm(self):
        return b'P6\n%d %d\n255\n' % (W, H) + bytes(self.fb)

    def png(self):
        raw = b''.join(b'\x00' + bytes(self.fb[y * W * 3:(y + 1) * W * 3]) for y in range(H))
        def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
        return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


# ---------------- connection ----------------
def find_port():
    from serial.tools import list_ports
    ports = list(list_ports.comports())
    for p in ports:
        if (p.vid, p.pid) == (0x0483, 0x5740) and ('J0AT' in (p.serial_number or '') or 'JoAT' in (p.product or '')):
            return p.device
    for p in ports:
        if (p.vid, p.pid) == (0x0483, 0x5740): return p.device
    return None


class Link:
    def __init__(self, port, screen):
        import serial
        self.ser = serial.Serial(port, 115200, timeout=0.05)
        self.ser.dtr = True
        self.screen = screen
        self.alive = True
        self.last_rx = time.time()
        self.ser.write(b'S')
        threading.Thread(target=self.reader, daemon=True).start()

    def reader(self):
        while self.alive:
            try: d = self.ser.read(4096)
            except Exception as e:
                print('Serial error:', e); self.alive = False; break
            if d:
                self.last_rx = time.time(); self.screen.feed(d)

    def tap(self, x, y): self.ser.write(b't' + struct.pack('<HH', x, y))
    def button(self, n): self.ser.write(b'b' + bytes([n]))       # 1 left, 2 middle, 3 right
    def resync(self): self.screen.synced = False; self.ser.write(b'S')
    def close(self):
        self.alive = False
        try: self.ser.write(b'X'); self.ser.close()
        except Exception: pass


def save_png(screen):
    name = time.strftime('nanovna-%Y%m%d-%H%M%S.png')
    open(name, 'wb').write(screen.png()); print('Saved', name); return name


# ---------------- window (tkinter) ----------------
def run_tk(link, screen, scale):
    import tkinter as tk
    root = tk.Tk(); root.title('JoAT SDR - NanoVNA-F V3')
    state = {'scale': scale, 'ver': -1, 'img': None}
    lbl = tk.Label(root, bd=0); lbl.pack()
    status = tk.Label(root, text='Waiting for the analyzer...', anchor='w'); status.pack(fill='x')

    def refresh():
        if screen.version != state['ver']:
            state['ver'] = screen.version
            try: img = tk.PhotoImage(data=screen.ppm(), format='PPM')
            except tk.TclError:                       # older Tk without binary PPM data: go through base64 PNG
                import base64; img = tk.PhotoImage(data=base64.b64encode(screen.png()).decode(), format='PNG')
            if state['scale'] == 2: img = img.zoom(2)
            elif state['scale'] == 0.5: img = img.subsample(2)
            state['img'] = img
            lbl.configure(image=state['img'])
            status.configure(text='Connected. Click = tap, arrows / Enter = buttons, S = screenshot, +/- = size, Q = quit')
        if not link.alive: status.configure(text='Disconnected.')
        root.after(60, refresh)

    def click(ev):
        s = state['scale']; link.tap(min(W - 1, int(ev.x / s)), min(H - 1, int(ev.y / s)))

    def key(ev):
        k = ev.keysym.lower()
        if k == 'left': link.button(1)
        elif k == 'right': link.button(3)
        elif k in ('return', 'space'): link.button(2)
        elif k == 's': save_png(screen)
        elif k == 'r': link.resync()
        elif k in ('plus', 'equal'): state['scale'] = min(2.0, state['scale'] * 2); state['ver'] = -1
        elif k == 'minus': state['scale'] = max(0.5, state['scale'] / 2); state['ver'] = -1
        elif k in ('q', 'escape'): root.destroy()

    lbl.bind('<Button-1>', click); root.bind('<Key>', key)
    refresh(); root.mainloop()


# ---------------- browser (no tkinter, e.g. Termux or a headless Pi) ----------------
PAGE = b'''<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>JoAT SDR - NanoVNA-F V3</title><style>body{background:#0e1218;color:#ccc;font-family:sans-serif;margin:8px}
img{width:100%;max-width:800px;image-rendering:pixelated;cursor:crosshair;display:block}button{font-size:18px;margin:6px 4px;padding:8px 18px}</style></head>
<body><img id="s" src="/frame.png"><div><button onclick="b(1)">&#9664;</button><button onclick="b(2)">OK</button>
<button onclick="b(3)">&#9654;</button><a href="/frame.png" download="nanovna.png"><button>Save</button></a></div>
<script>let v=-1;const s=document.getElementById('s');
async function loop(){try{const r=await fetch('/wait?v='+v);const t=await r.text();if(t!==String(v)){v=+t;s.src='/frame.png?'+v;}}catch(e){await new Promise(r=>setTimeout(r,1000));}loop();}
s.onclick=e=>{const r=s.getBoundingClientRect();fetch('/tap?x='+Math.floor((e.clientX-r.left)*800/r.width)+'&y='+Math.floor((e.clientY-r.top)*480/r.height));};
function b(n){fetch('/btn?n='+n);}loop();</script></body></html>'''


def run_web(link, screen, port):
    from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
    from urllib.parse import urlparse, parse_qs

    class H(BaseHTTPRequestHandler):
        def log_message(self, *a): pass
        def send(self, body, ctype):
            self.send_response(200); self.send_header('Content-Type', ctype); self.send_header('Cache-Control', 'no-store')
            self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
        def do_GET(self):
            u = urlparse(self.path); q = parse_qs(u.query)
            if u.path == '/': self.send(PAGE, 'text/html')
            elif u.path == '/frame.png': self.send(screen.png(), 'image/png')
            elif u.path == '/wait':
                v = int(q.get('v', ['-1'])[0]); t0 = time.time()
                while screen.version == v and time.time() - t0 < 10: time.sleep(0.05)
                self.send(str(screen.version).encode(), 'text/plain')
            elif u.path == '/tap': link.tap(int(q['x'][0]), int(q['y'][0])); self.send(b'ok', 'text/plain')
            elif u.path == '/btn': link.button(int(q['n'][0])); self.send(b'ok', 'text/plain')
            else: self.send_error(404)

    srv = ThreadingHTTPServer(('0.0.0.0', port), H)
    print('Open http://localhost:%d in a browser (Ctrl-C to stop)' % port)
    try: srv.serve_forever()
    except KeyboardInterrupt: pass


# ---------------- replay a saved stream (testing) ----------------
def replay(path, out):
    s = Screen(); s.feed(open(path, 'rb').read())
    open(out, 'wb').write(s.png() if out.endswith('.png') else s.ppm()); print('Wrote', out)


def main():
    ap = argparse.ArgumentParser(description='JoAT SDR NanoVNA-F V3 screen viewer')
    ap.add_argument('--port', help='serial port (default: find it)')
    ap.add_argument('--web', action='store_true', help='show in a browser instead of a window')
    ap.add_argument('--http', type=int, default=8800, help='browser port (default 8800)')
    ap.add_argument('--scale', type=float, default=1.0, choices=(0.5, 1.0, 2.0), help='window size: 0.5, 1 or 2')
    ap.add_argument('--shot', action='store_true', help='save one screenshot and exit')
    ap.add_argument('--replay', nargs=2, metavar=('STREAM', 'OUT'), help=argparse.SUPPRESS)
    a = ap.parse_args()
    if a.replay: replay(*a.replay); return
    try: import serial  # noqa: F401
    except ImportError: sys.exit('pyserial is missing:  pip3 install pyserial')
    port = a.port or find_port()
    if not port: sys.exit('No JoAT SDR analyzer found. Is it plugged in, switched on and running V1.5 or later?')
    print('Connecting to', port)
    screen = Screen(); link = Link(port, screen)
    if a.shot:
        t0 = time.time()
        while time.time() - t0 < 5:
            time.sleep(0.3)
            if screen.version and time.time() - link.last_rx > 0.5: break
        save_png(screen); link.close(); return
    try:
        if a.web: run_web(link, screen, a.http)
        else:
            try: run_tk(link, screen, a.scale)
            except Exception as e:                     # no display or no tkinter (Termux, ssh): fall back to the browser
                print('No window available (%s); using the browser view.' % e.__class__.__name__)
                run_web(link, screen, a.http)
    finally: link.close()


if __name__ == '__main__':
    main()
