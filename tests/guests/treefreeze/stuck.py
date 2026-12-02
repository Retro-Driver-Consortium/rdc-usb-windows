"""Fail fast when a 98 SE dialog/wizard page stays the same for more than 60 s.

Patches the base Watcher.look9x (Wizard98 and every rig watcher call it). A
dialog kind the watcher acts on whose screen digest is unchanged across looks
for > LIMIT seconds (at least 3 looks) raises 'RIG: wizard stuck'.
"""
import time

LIMIT = 60
KINDS = ('wizard', 'copy-files', 'box', 'restart', 'insert-disk', 'insert-disk-copy')


def install(screens):
    if getattr(screens.Watcher, '_treefix_stuck', False):
        return
    original = screens.Watcher.look9x

    def look9x(self, s):
        try:
            kind = screens.dialog98(s, recognize_restart=True, recognize_insert_disk=True)
        except Exception:
            kind = None
        now = time.monotonic()
        if kind in KINDS:
            digest = s.digest()
            seen = getattr(self, '_stuck_seen', None)
            if seen is None or seen[0] != digest:
                self._stuck_seen = [digest, now, kind, 1]
            else:
                seen[3] += 1
                if now - seen[1] > LIMIT and seen[3] >= 3:
                    try:
                        self.keep(s, 'stuck')
                    except Exception:
                        pass
                    raise RuntimeError('RIG: wizard stuck > %d s on one %s page' % (LIMIT, kind))
        else:
            self._stuck_seen = None
        return original(self, s)

    screens.Watcher.look9x = look9x
    screens.Watcher._treefix_stuck = True
