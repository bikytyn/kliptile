#!/usr/bin/env python3
"""KlipTile USB bridge: lets the display talk to Moonraker over its USB cable instead of Wi-Fi.

Run it on the machine the display is plugged into:  python3 usb_bridge.py --port /dev/ttyUSB1
Needs only pyserial. Turn on "Klipper over USB" in the display's System settings first.
"""
import argparse, binascii, struct, sys, threading, time, urllib.error, urllib.request
import serial

BLOCK = 1024

def crc(b): return binascii.crc_hqx(b, 0xFFFF)

def frame(b): return b"\x01" + b + struct.pack("<H", crc(b))

class Channel:
    def __init__(self):
        self.id = None; self.block = -1; self.ack = threading.Event()

class Bridge:
    def __init__(self, a):
        self.a = a; self.ch = {c: Channel() for c in "012"}; self.lock = threading.Lock(); self.bad = self.good = self.again = 0
        self.s = serial.Serial(); self.s.port = a.port; self.s.baudrate = a.baud; self.s.timeout = .2
        self.s.dtr = self.s.rts = False; self.s.open()      # keep DTR/RTS low, otherwise the display resets

    def send(self, b):
        with self.lock: self.s.write(b)

    def sure(self, ch, rid, block, b):
        """Repeat a frame until the display confirms it, False = it lost interest in the request."""
        ch.ack.clear(); ch.block = block; t = time.time()
        while ch.id == rid and time.time() - t < 12:
            self.send(frame(b))
            if ch.ack.wait(.7): return ch.id == rid
            self.again += 1
        return False

    def serve(self, c, seq, rid, method, path):
        ch = self.ch[c]; hd = (c + seq).encode()
        try:
            rq = urllib.request.Request(self.a.url + path, method=method, data=b"" if method == "POST" else None)
            if self.a.key: rq.add_header("X-Api-Key", self.a.key)
            try: r = urllib.request.urlopen(rq, timeout=600)
            except urllib.error.HTTPError as e: r = e
            status, body = r.status if hasattr(r, "status") else r.code, r.read()
        except Exception as e:
            print("Moonraker:", e, file=sys.stderr); status, body = 599, b""
        if self.a.verbose: print(method, path[:90], status, len(body))
        if not self.sure(ch, rid, 0, b"H" + hd + b"\0" + struct.pack("<HII", status, len(body), int(time.time()))): return
        for n, i in enumerate(range(0, len(body), BLOCK), 1):
            d = body[i:i + BLOCK]; n &= 255
            if not self.sure(ch, rid, n, b"D" + hd + bytes([n]) + struct.pack("<H", len(d)) + d): return

    def line(self, m):
        m, _, k = m.rpartition(b"*")
        try: ok = len(m) > 4 and int(k, 16) == crc(m); m = m.decode("ascii")
        except ValueError: ok = False
        if not ok or m[1] not in self.ch: self.bad += 1; return
        self.good += 1; ch = self.ch[m[1]]
        if m[0] == "A":
            if ch.id and m[2] == ch.id[0] and int(m[3:5], 16) == ch.block: ch.ack.set()
        elif m[0] == "Q":
            p = m[11:].split()
            if len(p) != 2 or p[0] not in ("GET", "POST") or not p[1].startswith("/"): return
            self.send(frame(b"K" + m[1:3].encode())); rid = m[2:11]
            if ch.id == rid: return                         # repeated only because our confirmation got lost
            ch.id = rid; threading.Thread(target=self.serve, args=(m[1], m[2], rid, *p), daemon=True).start()

    def run(self):
        buf = b""
        while True:
            buf += self.s.read(max(1, self.s.in_waiting))
            while b"\n" in buf:
                l, buf = buf.split(b"\n", 1); i = l.rfind(b"\x01")
                if i >= 0: self.line(l[i + 1:])
                elif self.a.verbose: print("display:", l.decode("utf8", "replace").strip())
            if len(buf) > 65536: buf = b""

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--port", required=True); p.add_argument("--baud", type=int, default=115200)
    p.add_argument("--url", default="http://127.0.0.1:7125"); p.add_argument("--key", default="", help="Moonraker API key, usually not needed")
    p.add_argument("-v", "--verbose", action="store_true"); a = p.parse_args(); a.url = a.url.rstrip("/")
    while True:
        try: Bridge(a).run()
        except (serial.SerialException, OSError) as e: print("serial:", e, "- retrying", file=sys.stderr); time.sleep(3)
        except KeyboardInterrupt: break
