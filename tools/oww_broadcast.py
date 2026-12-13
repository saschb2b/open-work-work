"""Video-only LAN mirror. No game connection, replay or desktop audio."""
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import ipaddress
from pathlib import Path
import secrets
import threading
import time


class Feed:
    """Keep the freshest released JPEG plus a bounded queue. Dropping frames never shortens the delay."""
    def __init__(self, delay, limit=192 * 1024 * 1024):
        self.delay = delay
        self.limit = limit
        self.lock = threading.Lock()
        self.pending = deque()
        self.size = 0
        self.current = None
        self.resume_at = 0

    def clear(self):
        with self.lock:
            self.pending.clear()
            self.size = 0
            self.current = None
            self.resume_at = 0

    def _release(self, now):
        while self.pending and self.pending[0][0] <= now:
            _, self.current = self.pending.popleft()
            self.size -= len(self.current)

    def push(self, frame, now):
        with self.lock:
            self._release(now)
            if now < self.resume_at:
                return
            self.pending.append((now + self.delay, frame))
            self.size += len(frame)
            while self.size > self.limit:
                # If an unusually large burst fills the queue, allow it to
                # drain. Constantly evicting the oldest frame starved viewers.
                _, dropped = self.pending.popleft()
                self.size -= len(dropped)
                self.resume_at = self.pending[0][0] if self.pending else now

    def read(self, now):
        with self.lock:
            self._release(now)
            return self.current


class Server(ThreadingHTTPServer):
    def __init__(self, address, delay):
        self.publisher = "/share/" + secrets.token_urlsafe(24)
        self.viewer = "/watch/" + secrets.token_urlsafe(24)
        self.feed = Feed(delay)
        super().__init__(address, Handler)


class Handler(BaseHTTPRequestHandler):
    timeout = 8

    def log_message(self, *_):
        # Access paths are per-run capabilities and must stay out of request logs.
        pass

    def reply(self, status, body=b"", content_type="text/plain", interval=None):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        if interval is not None:
            self.send_header("X-Frame-Interval", str(interval))
        self.send_header("Cache-Control", "no-store")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy", "default-src 'none'; script-src 'unsafe-inline'; "
                         "style-src 'unsafe-inline'; connect-src 'self'; img-src blob:; frame-ancestors 'none'")
        self.end_headers()
        if body:
            self.wfile.write(body)

    def local_publisher(self):
        return self.client_address[0] == "127.0.0.1" and self.path == self.server.publisher

    def do_GET(self):
        if self.path == self.server.viewer + "/frame":
            frame = self.server.feed.read(time.monotonic())
            self.reply(200 if frame else 204, frame or b"", "image/jpeg")
        elif self.path == self.server.viewer or self.local_publisher():
            page = "share" if self.local_publisher() else "watch"
            body = (Path(__file__).parent / "broadcast" / (page + ".html")).read_bytes()
            self.reply(200, body, "text/html; charset=utf-8")
        else:
            self.reply(404)

    def do_POST(self):
        if not self.local_publisher():
            return self.reply(404)
        length = self.headers.get("Content-Length", "")
        if not length.isdecimal() or len(length) > 7 or not 4 <= int(length) <= 1024 * 1024:
            return self.reply(400)
        frame = self.rfile.read(int(length))
        if len(frame) != int(length) or not frame.startswith(b"\xff\xd8") or not frame.endswith(b"\xff\xd9"):
            return self.reply(400)
        feed = self.server.feed
        feed.push(frame, time.monotonic())
        # Size the sampling interval for the configured delay with room for
        # variation in JPEG size between open terrain and dense fights.
        self.reply(204, interval=max(65, int(len(frame) * feed.delay * 1250 / feed.limit)))

    def do_DELETE(self):
        if not self.local_publisher():
            return self.reply(404)
        self.server.feed.clear()
        self.reply(204)


def run(args):
    if not 0 <= args.delay <= 120 or not 1 <= args.port <= 65535:
        raise ValueError("use a delay of 0 to 120 seconds and port 1 to 65535")
    address = ipaddress.IPv4Address(args.lan or "127.0.0.1")
    if args.lan and not any(address in ipaddress.ip_network(net) for net in
                            ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")):
        raise ValueError("--lan needs this computer's private LAN IPv4 address")
    with Server(("127.0.0.1", args.port), args.delay) as server:
        remote = None
        if args.lan:
            remote = Server((str(address), args.port), args.delay)
            remote.feed, remote.viewer = server.feed, server.viewer
            threading.Thread(target=remote.serve_forever, daemon=True).start()
        try:
            print(f"Choose the observer window on this computer at http://127.0.0.1:{args.port}{server.publisher}")
            print(f"Viewer or OBS browser source ({args.delay}s delay) http://{address}:{args.port}{server.viewer}",
                  flush=True)
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            if remote:
                remote.shutdown()
                remote.server_close()
    return 0
