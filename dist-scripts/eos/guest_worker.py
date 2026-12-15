"""Supervise two engine processes inside one disposable Linux guest."""
import os
import signal
import subprocess
import sys
import tempfile


def restart(command, home):
    env = dict(os.environ, OWW_EOS_TEST_HOME=home)
    with subprocess.Popen(command, env=env, stdin=subprocess.DEVNULL, stderr=subprocess.PIPE) as guest:
        for line in guest.stderr:
            sys.stderr.buffer.write(line)
            if line.rstrip() == b"EOS rejoin ready for SIGKILL":
                guest.kill()
                break
        else:
            print("Guest exited before the crash checkpoint", file=sys.stderr)
            return 1
        if guest.wait() != -signal.SIGKILL:
            return 1
    if sys.stdin.readline() != "held\n":
        print("Host did not confirm the held slot", file=sys.stderr)
        return 1
    command[-2] = "game-return-guest"
    return subprocess.call(command, env=env, stdin=subprocess.DEVNULL)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        sys.exit(restart(sys.argv[1:], directory))
