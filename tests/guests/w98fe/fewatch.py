"""fewatch.py PORT DIR SECONDS: the dialog watcher of rdcu-nt/screens.py on a
first edition start left running by `fe9x.py boot --nowatch`, for SECONDS
seconds (its screens in DIR/screens, its acts in DIR/host.log)."""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
import screens  # noqa: E402


def main():
    port, d, secs = int(sys.argv[1]), sys.argv[2], int(sys.argv[3])
    shots = os.path.join(d, 'screens')

    def note(t):
        with open(os.path.join(d, 'host.log'), 'a') as f:
            f.write('%s  %s\n' % (time.strftime('%H:%M:%S'), t))

    w = screens.Watcher(port, 'qwerty', '9x', shots, note)
    w.prefix = 'hand-'
    w.copy_dirs = ['E:' + chr(92) + 'WIN98']
    t0 = time.time()
    while time.time() - t0 < secs:
        w.look()
        time.sleep(8)


if __name__ == '__main__':
    main()
