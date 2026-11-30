"""Sets condense.py's verdict() against expected.txt for every fixture
(README.md). Exit 0 when every line agrees."""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import condense as c  # noqa: E402


def main():
    bad = 0
    n = 0
    with open(os.path.join(HERE, 'expected.txt')) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith('#'):
                continue
            name, typ, want = line.split(None, 2)
            with open(os.path.join(HERE, name), encoding='ascii') as g:
                r = c.parse(g.read())
            fam = c.family(r)
            if not r['controllers']:
                got_type, got = '-', 'cannot be read' if fam == 'ntold' else 'none'
            else:
                s = c.summary(r['controllers'][0], fam)
                got_type = (s['type_reg'] or '').split()[-1]
                got = c.verdict(s, fam)
            n += 1
            if (got_type, got) != (typ, want):
                bad += 1
                print('%s: expected %s %s, got %s %s' % (name, typ, want, got_type, got))
    print('%d fixtures, %d differ' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
