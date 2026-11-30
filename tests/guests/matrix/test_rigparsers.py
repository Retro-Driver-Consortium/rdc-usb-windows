"""Host self-test of the "one" parsers of every rig built on run_matrix.py's
Matrix (no QEMU, no guest): each rig's main() builds its parser, the "one"
subparser is fed dummy values for its required options, and the namespace
goes to Matrix.prepare_legs, which reads --rdcudev, --legs and the other
leg arguments. A parser without them ended with AttributeError before any
guest started (the rig shakedown's fault in run_cmdline.py and run_tree.py).
Python 3, standard library only.

  python test_rigparsers.py

Exit 0 when every check passes, 1 otherwise.
"""

import argparse
import importlib.util
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
GUESTS = os.path.join(HERE, '..')
sys.path.insert(0, GUESTS)
sys.path.insert(0, HERE)
for d in ('tree', 'cmdline', 'ctlown', 'instlog', 'tray', 'names', 'power', 'logs'):
    sys.path.insert(0, os.path.join(GUESTS, d))
import run_matrix as rm   # noqa: E402

RIGS = [('matrix', os.path.join(HERE, 'run_matrix.py'))] + [
    (d, os.path.join(GUESTS, d, 'run_%s.py' % d))
    for d in ('tree', 'cmdline', 'ctlown', 'instlog', 'tray', 'names', 'power', 'logs')]


class Captured(Exception):
    def __init__(self, parser):
        Exception.__init__(self)
        self.parser = parser


def capture(path):
    """The rig's main parser, as its main() built it."""
    name = 'rig_' + os.path.basename(path)[:-3]
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    saved = argparse.ArgumentParser.parse_args

    def grab(self, args=None, namespace=None):
        raise Captured(self)
    argparse.ArgumentParser.parse_args = grab
    try:
        mod.main()
    except Captured as c:
        return c.parser
    finally:
        argparse.ArgumentParser.parse_args = saved
    raise AssertionError('%s: main() did not parse' % path)


def one_parser(parser):
    for act in parser._actions:
        if isinstance(act, argparse._SubParsersAction):
            return act.choices['one']
    raise AssertionError('no subparsers')


def dummy_argv(p):
    out = ['one']
    for act in p._actions:
        if act.required and act.option_strings:
            out.append(act.option_strings[0])
            if act.choices:
                out.append(str(list(act.choices)[0]))
            elif act.type is int:
                out.append('1')
            else:
                out.append('x')
    return out


class Stub(object):
    """What prepare_legs reads of the reading."""
    made = []

    def __init__(self, a):
        self.a = a
        self.p = {}
        self.notes = []
        self.dir = tempfile.mkdtemp(prefix='rigparse')
        Stub.made.append(self.dir)

    def note(self, t):
        self.notes.append(t)

    have = rm.Matrix.have


def main():
    bad = 0
    n = 0
    for rig, path in RIGS:
        n += 1
        try:
            top = capture(path)
            p = one_parser(top)
            ns = p.parse_args(dummy_argv(p)[1:])
            for k in ('legs', 'legs_only', 'flavour', 'rdcudev', 'ftdi', 'dbgview', 'ctllen'):
                if not hasattr(ns, k):
                    raise AssertionError('no --%s' % k.replace('_', '-'))
            s = Stub(ns)
            m = os.path.join(s.dir, 'medium')
            os.makedirs(os.path.join(m, 'E0DATA'))
            rm.Matrix.prepare_legs(s, m)
            if ns.legs or ns.rdcudev:
                raise AssertionError('legs given by default')
            print('PASS %s: the one parser reaches prepare_legs' % rig)
        except Exception as e:
            bad += 1
            print('FAIL %s: %s: %s' % (rig, type(e).__name__, e))
    # a --legs run: the plan is made from the parsed arguments
    n += 1
    try:
        p = one_parser(capture(RIGS[1][1]))
        ns = p.parse_args(dummy_argv(p)[1:] + ['--legs', 'all', '--flavour', 'qemu'])
        s = Stub(ns)
        m = os.path.join(s.dir, 'medium')
        os.makedirs(os.path.join(m, 'E0DATA'))
        rm.Matrix.prepare_legs(s, m)
        if not os.path.isfile(os.path.join(m, 'E0DATA', 'LEGS.TXT')):
            raise AssertionError('no LEGS.TXT')
        print('PASS tree: --legs all makes LEGS.TXT')
    except Exception as e:
        bad += 1
        print('FAIL tree --legs: %s: %s' % (type(e).__name__, e))
    for d in Stub.made:
        shutil.rmtree(d, ignore_errors=True)
    print('%d checks, %d failed' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
