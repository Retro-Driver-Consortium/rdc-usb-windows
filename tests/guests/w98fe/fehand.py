"""fehand.py PORT shot NAME | keys CHORD... | text STRING | hmp LINE: one hand step on
a first edition start left running by `fe9x.py boot --nowatch` (the screens in
DIR/screens)."""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest as q  # noqa: E402


def main():
    port = int(sys.argv[1])
    cmd = sys.argv[2]
    if cmd == 'shot':
        out = sys.argv[3]
        q.shot(port, out, out + '.ppm')
        os.remove(out + '.ppm')
    elif cmd == 'keys':
        for c in sys.argv[3:]:
            q.send_chord(port, c)
            time.sleep(1.5)
    elif cmd == 'text':
        q.send_text(port, sys.argv[3], gap=0.5)
    elif cmd == 'hmp':
        print(q.hmp(port, sys.argv[3]))


if __name__ == '__main__':
    main()
