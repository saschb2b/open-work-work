"""Exercise the guest supervisor without Docker, EOS or a real game."""
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

from test_eos_acceptance_runner import runner


class RejoinTests(unittest.TestCase):
    def test_policies(self):
        for policy, relay in (("default", 0), ("relay", 1)):
            self.assertEqual(runner.SCENARIOS.get("game-rejoin-" + policy),
                             (("game-rejoin-host", "game-drop-guest"), relay))

    def test_driver_relays_only_the_host_checkpoint_and_checks_guest_status(self):
        popen = subprocess.Popen

        def launch(command, **options):
            self.assertIn("target=/workspace,readonly", command[command.index("--mount") + 1])
            self.assertEqual(command[command.index("+online_force_relay") + 1], "1")
            self.assertEqual(command[-1], "ci-test-game-rejoin-relay")
            if command[-2] == "game-rejoin-host":
                script = "print('unrelated'); print('EOS rejoin slot held')"
            else:
                self.assertIn("-i", command)
                self.assertIn("dist-scripts/eos/guest_worker.py", command)
                self.assertEqual(command[-2], "game-drop-guest")
                script = "import sys; sys.exit(3 if sys.stdin.read() == 'held\\n' else 2)"
            return popen([sys.executable, "-c", script], **options)

        with patch.object(runner.subprocess, "Popen", side_effect=launch), \
                patch.object(runner.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as clean:
            with self.assertRaisesRegex(RuntimeError, "guest exited with status 3"):
                runner.run_scenario(Path.cwd(), "image", "test", "game-rejoin-relay")
            self.assertEqual(clean.call_count, 2)

    @unittest.skipUnless(sys.platform == "linux", "Linux Docker supervisor")
    def test_restart_requires_crash_and_held_slot(self):
        fake = """
import os, sys, time
from pathlib import Path
home = Path(os.environ["OWW_EOS_TEST_HOME"])
if sys.argv[1] == "game-drop-guest":
    if sys.argv[2] == "early":
        sys.exit(0)
    (home / "saved").write_text("fixture")
    print("EOS rejoin ready for SIGKILL", file=sys.stderr, flush=True)
    time.sleep(5)
    sys.exit(1)
assert sys.argv[1] == "game-return-guest"
assert (home / "saved").read_text() == "fixture"
sys.exit(3 if sys.argv[2] == "failed" else 0)
"""
        for room, held, status in (("ok", "held\n", 0), ("early", "held\n", 1),
                                   ("lost", "", 1), ("failed", "held\n", 3)):
            with self.subTest(room=room):
                result = subprocess.run([sys.executable, str(Path(runner.__file__).with_name("guest_worker.py")),
                                         sys.executable, "-c", fake, "game-drop-guest", room],
                                        input=held, text=True, timeout=4)
                self.assertEqual(result.returncode, status)


if __name__ == "__main__":
    unittest.main()
