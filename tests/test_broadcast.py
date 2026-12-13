"""The wall display serves only released video frames, including to a late viewer."""
import http.client
from pathlib import Path
import sys
import threading
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import oww_broadcast as cast  # noqa: E402


class Broadcast(unittest.TestCase):
    def test_never_release_early_even_under_memory_pressure(self):
        feed = cast.Feed(10, limit=8)
        feed.push(b"old", 0)
        feed.push(b"next", 2)
        self.assertIsNone(feed.read(9))
        self.assertEqual(feed.read(10), b"old")
        feed.push(b"last", 11)
        self.assertEqual(feed.read(12), b"next")
        self.assertEqual(feed.read(20), b"next")
        self.assertEqual(feed.read(21), b"last")
        feed.push(b"one", 22)
        feed.push(b"two", 23)
        feed.push(b"three", 24)
        self.assertEqual(feed.read(32), b"last")
        self.assertEqual(feed.read(33), b"two")

    def test_late_join_and_capture_stop(self):
        with cast.Server(("127.0.0.1", 0), 0) as server:
            worker = threading.Thread(target=server.serve_forever)
            worker.start()
            try:
                def request(method, path, body=None):
                    conn = http.client.HTTPConnection(*server.server_address, timeout=3)
                    conn.request(method, path, body)
                    response = conn.getresponse()
                    result = response.status, response.read()
                    conn.close()
                    return result

                image = b"\xff\xd8captured\xff\xd9"
                self.assertEqual(request("POST", server.viewer, image)[0], 404)
                self.assertEqual(request("GET", "/frame")[0], 404)
                self.assertNotIn(server.publisher.encode(), request("GET", server.viewer)[1])
                self.assertEqual(request("POST", server.publisher, b"wrong")[0], 400)
                self.assertEqual(request("POST", server.publisher, image)[0], 204)
                self.assertEqual(request("GET", server.viewer + "/frame"), (200, image))
                self.assertEqual(request("DELETE", server.publisher)[0], 204)
                self.assertEqual(request("GET", server.viewer + "/frame")[0], 204)
            finally:
                server.shutdown()
                worker.join()

    def test_long_delay_does_not_starve_the_screen(self):
        feed = cast.Feed(10, limit=8)
        for i in range(20):
            feed.push(b"JPEG", i)
        self.assertEqual(feed.read(19), b"JPEG")
        self.assertLessEqual(feed.size, 8)


if __name__ == "__main__":
    unittest.main()
