"""tools/lan_pair.py --rejoin-button against made-up games (no game is run): the host is frozen while the guest times
out, runs again before the guest presses Rejoin, and a guest that never timed out fails the run."""
import argparse
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import lan_pair  # noqa: E402


@unittest.skipUnless(sys.platform.startswith("linux"), "reads the stopped state from /proc")
class RejoinButton(unittest.TestCase):
    def run_drop(self, guest_line: str) -> tuple[dict[str, bool], list[str]]:
        """rejoin_button with a sleeping child as the host. The guest logs guest_line once the host is frozen; the
        returned states are the host's while the guest waits for its timeout and when the guest presses Rejoin."""
        with tempfile.TemporaryDirectory() as tmp:
            ns = argparse.Namespace(slow_guest=0, keep=False)
            host, guest = lan_pair.Instance("Host", "native", Path(tmp), ns), lan_pair.Instance("Guest1", "native", Path(tmp), ns)
            (host.dir / "log.txt").write_text("SV_Rejoin: player 1 (Guest1) lost connection\n", encoding="utf-8")
            host.proc = lan_pair.subprocess.Popen([sys.executable, "-c", "import time; time.sleep(30)"])
            states = []
            stat = lambda: Path(f"/proc/{host.proc.pid}/stat").read_text().split()[2]  # noqa: E731

            def guest_waits(pattern, seconds, count=1):
                if "timed out" in pattern:
                    os.waitid(os.P_PID, host.proc.pid, os.WSTOPPED | os.WNOWAIT)  # SIGSTOP lands asynchronously
                    states.append(stat())
                    return "timed out" in guest_line
                return True

            def guest_clicks(frame, seconds=20):
                os.waitid(os.P_PID, host.proc.pid, os.WCONTINUED | os.WNOWAIT)
                states.append(stat() + ":" + frame)
                return True
            checks = {}
            try:
                with mock.patch.object(guest, "wait", side_effect=guest_waits), \
                        mock.patch.object(guest, "click", side_effect=guest_clicks), \
                        mock.patch.object(guest, "screenshot", return_value=None), \
                        mock.patch.object(lan_pair, "controls_units", return_value=True), \
                        mock.patch.object(lan_pair, "game_status", return_value=(10.0, False)), \
                        mock.patch.object(lan_pair, "rejoined"), mock.patch.object(lan_pair.time, "sleep"):
                    lan_pair.rejoin_button(host, guest, Path(tmp), lambda label, ok: checks.setdefault(label, ok) or ok)
            finally:
                host.proc.kill()
                host.proc.wait()
            return checks, states

    def test_the_guest_times_out_on_the_frozen_host_and_rejoins_from_the_notice(self):
        checks, states = self.run_drop("CL_Disconnect: Connection to host timed out.")
        self.assertTrue(all(checks.values()), checks)
        self.assertEqual(states[0], "T")  # frozen while the guest waits for its timeout
        self.assertNotEqual(states[1].split(":")[0], "T")  # running again when Rejoin is pressed
        self.assertEqual(states[1].split(":")[1], "DialogButtonYes")

    def test_a_guest_that_never_timed_out_fails(self):
        checks, _ = self.run_drop("CL_SendBegin: sending begin")
        self.assertFalse(checks["Guest1 lost the frozen host"])


if __name__ == "__main__":
    unittest.main()
