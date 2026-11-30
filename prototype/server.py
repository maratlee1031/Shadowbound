"""Silhouette Duel prototype server: serves the browser prototypes and relays the phone controller.

    python prototype/server.py            (or double-click prototype/run_game.bat)

- The PC opens http://localhost:8770/prototype/move_tester/?play (the game, shown with a QR code).
- The phone scans the QR code and opens http://<this PC's LAN address>:8770/prototype/phone/,
  a gamepad page that talks to the game over a WebSocket (/ws).

The server only relays messages; the game logic runs in the PC's browser. Devices on the local
network can only load the phone page and open the WebSocket: everything else (the motion files
in raw_assets/, the data) is served to this PC alone. Standard library only.

Messages (JSON text frames):
  phone -> server   {"type": "hello", "role": "pad"}            first message of a phone
                    {"type": "dir", "dir": "up_right"}          joystick, screen directions:
                                                                neutral, up, down, left, right,
                                                                up_left, up_right, down_left, down_right
                    {"type": "press", "button": "punch"}        punch, kick, guard, move, super
  game  -> server   {"type": "hello", "role": "game"}
                    {"type": "to_pad", "pad": 1, "kind": "state", ...}
                                                                to that phone (no "pad": to all) as
                                                                {"type": "state", ...}
  server -> game    {"type": "pads", "pads": [1, 2]}            phones connected now, in join order
                    {"type": "pad", "pad": 1, "msg": {...}}     a phone's message
  server -> phone   {"type": "welcome", "pad": 1}               its number
                    anything the game sends it ("state", "buzz", ...)
"""
import base64
import hashlib
import http.server
import json
import os
import socket
import struct
import sys
import threading
import urllib.parse

PORT = 8770
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repository
PHONE_PREFIX = "/prototype/phone/"
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def lan_address():
    """This PC's address on the local network (no packet is sent: UDP connect only picks a route)."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("10.255.255.255", 1))
        return s.getsockname()[0]
    except OSError:
        return "127.0.0.1"
    finally:
        s.close()


class Client:
    """One WebSocket connection: a phone (pad) or the game page."""

    def __init__(self, sock):
        self.sock = sock
        self.lock = threading.Lock()
        self.role = None
        self.pad = 0

    def send(self, obj):
        data = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        n = len(data)
        if n < 126:
            head = struct.pack("!BB", 0x81, n)
        elif n < 65536:
            head = struct.pack("!BBH", 0x81, 126, n)
        else:
            head = struct.pack("!BBQ", 0x81, 127, n)
        try:
            with self.lock:
                self.sock.sendall(head + data)
        except OSError:
            pass


class Hub:
    """Who is connected, and where each message goes."""

    def __init__(self):
        self.lock = threading.Lock()
        self.games = []
        self.pads = []      # sorted by number: pads[0] is player 1

    def join(self, c, role):
        with self.lock:
            c.role = role
            if role == "game":
                self.games.append(c)
            else:
                taken = {p.pad for p in self.pads}
                c.pad = next(n for n in range(1, len(taken) + 2) if n not in taken)   # lowest free number
                self.pads.append(c)
                self.pads.sort(key=lambda p: p.pad)
        if role == "pad":
            c.send({"type": "welcome", "pad": c.pad})
        self.announce()

    def leave(self, c):
        with self.lock:
            if c in self.games:
                self.games.remove(c)
            if c in self.pads:
                self.pads.remove(c)
        self.announce()

    def announce(self):
        with self.lock:
            pads, games = [p.pad for p in self.pads], list(self.games)
        for g in games:
            g.send({"type": "pads", "pads": pads})

    def from_pad(self, c, msg):
        with self.lock:
            games = list(self.games)
        for g in games:
            g.send({"type": "pad", "pad": c.pad, "msg": msg})

    def from_game(self, msg):
        if msg.get("type") != "to_pad":
            return
        out = {k: v for k, v in msg.items() if k not in ("type", "pad")}
        out["type"] = out.pop("kind", "state")
        with self.lock:
            pads = [p for p in self.pads if msg.get("pad") in (None, p.pad)]
        for p in pads:
            p.send(out)


HUB = Hub()


def read_frame(rfile):
    """One WebSocket frame -> (opcode, payload bytes), or None when the connection ends."""
    head = rfile.read(2)
    if len(head) < 2:
        return None
    b1, b2 = head
    opcode, masked, n = b1 & 0x0F, b2 & 0x80, b2 & 0x7F
    if n == 126:
        n = struct.unpack("!H", rfile.read(2))[0]
    elif n == 127:
        n = struct.unpack("!Q", rfile.read(8))[0]
    if n > 1 << 20:
        return None
    mask = rfile.read(4) if masked else b"\0\0\0\0"
    data = bytearray(rfile.read(n))
    if len(data) < n:
        return None
    for i in range(n):
        data[i] ^= mask[i % 4]
    return opcode, bytes(data)


class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map,
                      ".js": "text/javascript", ".mjs": "text/javascript", ".json": "application/json",
                      ".html": "text/html; charset=utf-8", ".md": "text/plain; charset=utf-8"}

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def is_local(self):
        return self.client_address[0] in ("127.0.0.1", "::1", "::ffff:127.0.0.1")

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, fmt, *args):
        pass   # quiet: the console shows connections only

    def do_GET(self):
        path = urllib.parse.urlparse(self.path).path
        if path == "/ws":
            return self.websocket()
        if path == "/api/lan":
            body = json.dumps({"ip": lan_address(), "port": PORT}).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if not self.is_local() and not path.startswith(PHONE_PREFIX):
            # other devices only get the phone page
            if path in ("/", "/prototype/phone"):
                self.send_response(302)
                self.send_header("Location", PHONE_PREFIX)
                self.end_headers()
                return
            self.send_error(403, "Only the phone controller is available to other devices")
            return
        super().do_GET()

    def websocket(self):
        key = self.headers.get("Sec-WebSocket-Key")
        if not key or "websocket" not in self.headers.get("Upgrade", "").lower():
            self.send_error(400)
            return
        accept = base64.b64encode(hashlib.sha1((key + WS_GUID).encode()).digest()).decode()
        self.send_response(101)
        self.send_header("Upgrade", "websocket")
        self.send_header("Connection", "Upgrade")
        self.send_header("Sec-WebSocket-Accept", accept)
        super(http.server.SimpleHTTPRequestHandler, self).end_headers()
        self.wfile.flush()
        self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        c = Client(self.connection)
        who = "this PC" if self.is_local() else self.client_address[0]
        try:
            while True:
                frame = read_frame(self.rfile)
                if frame is None:
                    break
                opcode, data = frame
                if opcode == 8:      # close
                    break
                if opcode == 9:      # ping -> pong
                    with c.lock:
                        self.connection.sendall(struct.pack("!BB", 0x8A, len(data)) + data)
                    continue
                if opcode != 1:
                    continue
                try:
                    msg = json.loads(data.decode("utf-8"))
                except ValueError:
                    continue
                if c.role is None:
                    role = msg.get("role")
                    if msg.get("type") != "hello" or role not in ("pad", "game"):
                        break
                    if role == "game" and not self.is_local():
                        break   # only this PC runs the game
                    HUB.join(c, role)
                    print(f"[+] {role}{' ' + str(c.pad) if c.pad else ''} connected ({who})")
                elif c.role == "pad":
                    HUB.from_pad(c, msg)
                else:
                    HUB.from_game(msg)
        except (OSError, ValueError, struct.error):
            pass
        finally:
            if c.role:
                HUB.leave(c)
                print(f"[-] {c.role}{' ' + str(c.pad) if c.pad else ''} disconnected")
        self.close_connection = True


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else PORT
    server = http.server.ThreadingHTTPServer(("0.0.0.0", port), Handler)
    server.daemon_threads = True
    ip = lan_address()
    sys.stdout.reconfigure(line_buffering=True)
    print("Silhouette Duel prototype server")
    print(f"  Game (this PC):   http://localhost:{port}/prototype/move_tester/?play")
    print(f"  Phone controller: http://{ip}:{port}{PHONE_PREFIX}  (same Wi-Fi; the game shows a QR code)")
    print("  If Windows Firewall asks, allow Python on private networks.  Ctrl+C to stop.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
