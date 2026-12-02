"""Treefreeze policy for the shared, foreground-guarded Windows 98 wizard."""
from dataclasses import replace
import json
from pathlib import Path
import re
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
if sys.version_info < (3, 11):
    raise RuntimeError('Treefreeze wizard requires Python 3.11 or newer')
sys.path.append(str(HERE / 'rigcore_vendor'))
from rigcore import dialogs, wizard9x as core
import qemuguest as q
import screens
from wizard_font import read_candidates, read_line

TARGET = r'C:\USBTEST'
CONTROLLER = 'USB 3 Controller (Red Hat QEMU xHCI) (RDC)'
BOT = 'USB mass storage (bulk-only) (RDC)'
UAS = 'USB Attached SCSI Storage (RDC)'
HID = 'USB Human Interface Device'
HUBS = ('USB 3 Root Hub (RDC)', 'USB Hub (RDC)', 'USB 3 Hub (RDC)')


def sources(inf, *local):
    return frozenset(fr'{directory}\{inf}'.casefold() for directory in (*local, r'C:\WINDOWS\INF'))


INF = {
    CONTROLLER: sources('RDCUXHCI.INF', TARGET),
    BOT: sources('RDCUMSC.INF', TARGET, TARGET + r'\98-ME'),
    UAS: sources('RDCUAS.INF', TARGET + r'\USBDRV\98-ME', TARGET + r'\USBDRV\UAS\98-ME'),
    HID: sources('HIDDEV.INF'),
    **{hub: sources('RDCUXHCI.INF', TARGET) for hub in HUBS},
}
UPGRADE_UAS_INF = sources('RDCUAS.INF', r'C:\RDCUSB\USBDRV\98-ME', r'C:\RDCUSB\USBDRV\UAS\98-ME')
FIELDS = {
    'welcome': (150, 45, 431),
    'updated-driver': (158, 131, 431),
    'driver-ready': (158, 45, 431),
    'finish': (188, 14, 431),
}
INF_ROW = (184, 171, 430)
# The path control's last visible column; the clipped paths of 19 captured UAS
# ready pages all have their last ink there.
INF_CLIP_EDGE = 403
LOCATION = (169, 182, 407)
COPY_LOCATION = (63, 149, 254)
MEDIA_OK = {
    'insert-disk': ((158, 61, 75, 23), 'a83cbc987b5c7f92b8656bb472f33f3bf97fdf9539a5d3ce2338dd15abad40bd'),
    'copy-files': ((290, 12, 75, 23), '2f48f17e2199e00393a7c1d544418dd87e33feadfaf9de3d5964c81227a7829f'),
}
DATABASE = 'Please wait while Windows builds a driver information database'
PROGRESS = frozenset(('wizard-progress', 'hardware-searching', 'restart-progress', 'copy-progress',
                      'database-progress'))
RESTART_MESSAGE = ('to finish setting up your new hardware', 'must restart your computer',
                   'do you want to restart your computer now')
OCR_SCRIPT = HERE / 'rigcore_vendor/rigcore/shake_ocr.ps1'


class GuiWizardError(RuntimeError):
    """A hardware wizard action was withheld."""


def normalized(text):
    return ' '.join(text.split()).casefold()


def next_enabled(window):
    return core.classic_body(window) and any(
        core.screens.patch_matches(window.body, 0, 0, ((267, 266, 75, 23),), digest)
        for digest in core.NEXT[:2])


def page(window):
    """Classify only from the active caption and OCR, with explicit wait states."""
    if not window.trusted or window.body is None:
        return None
    text = normalized(window.text)
    if window.title == 'System Settings Change':
        if all(phrase in text for phrase in RESTART_MESSAGE):
            return core.PAGES_BY_NAME['restart']
        return core.PAGES_BY_NAME['restart-progress'] if not text else None
    if DATABASE.casefold() in text and (window.body.w, window.body.h) == (255, 117):
        return core.Page('database-progress', ('',), (), None)
    if window.title == 'New Hardware Found' and not any(
            phrase in text for phrase in ('locating the software', 'installing the software')):
        return None
    pages = core.text_pages(window)
    if window.title in core.WIZARDS and ('please wait while windows searches' in text or
            any(p.name == 'driver-ready' for p in pages) and not next_enabled(window)):
        return core.PAGES_BY_NAME['wizard-progress']
    if set(p.name for p in pages) == {'driver-ready', 'wizard-progress'}:
        return core.PAGES_BY_NAME['driver-ready' if core.navigation_ready(window, 'driver-ready')
                                  else 'wizard-progress']
    return pages[0] if len(pages) == 1 else None


class Session(core.Wizard):
    def owns_subject(self, name, text):
        return self.subject_verified


class GuiWizard98:
    MAX_SECONDS = 420
    PROGRESS_SECONDS = 240

    def __init__(self, port, layout, shots, note, tag, *, leg=None):
        self.port, self.layout, self.shots, self.log, self.tag = port, layout, Path(shots), note, tag
        self.leg = leg
        self.pending = self.evidence = self.since = self.session_since = None
        self.restart_requested = False
        self.restart_sent_at = None
        self.n = 0
        self.last_frame = None
        self.last_action = None
        self.owner = self.session = self.stage = None
        self.proof = self.completed = None
        self.search_phase = 0
        self.copy_source = None
        self.recommended = False
        self.scratch = self.shots / ('watch-' + tag + '.ppm')
        self.ocr_png = self.shots / ('ocr-' + tag + '.png')
        self.cached = None
        self.pointer_parked = False
        self.cd_source = r'E:\WIN98'

    def keep(self, window, kind):
        self.n += 1
        stem = f'{self.tag}-w{self.n:03d}-{kind}'
        self.evidence = stem + '.png'
        q.write_png(self.shots / self.evidence, window.screen)
        (self.shots / (stem + '.txt')).write_text(
            window.title + '\n' + window.text + '\n', encoding='utf-8')

    def fail(self, window, detail):
        if window.screen is not None:
            self.keep(window, 'wizard-rig')
        raise GuiWizardError(detail)

    def read(self, frame):
        q.write_png(self.ocr_png, frame)
        try:
            output = subprocess.run(
                ['powershell.exe', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass',
                 '-File', str(OCR_SCRIPT), str(self.ocr_png)],
                timeout=15, check=True, capture_output=True, encoding='utf-8').stdout
            return ' '.join(line['text'] for line in json.loads(output))
        finally:
            self.ocr_png.unlink(missing_ok=True)

    def observe(self):
        def foreground(frame):
            detected = dialogs.foreground9x(frame, self.read)
            if detected and not detected[0] and detected[1] is not None:
                body = detected[1]
                if (body.w, body.h) == (255, 117):
                    # The driver database window has a blank active caption.
                    return 'Driver database', body, detected[2]
            return detected

        def ocr(body):
            digest = body.digest()
            if self.cached is None or self.cached[0] != digest:
                self.cached = digest, self.read(body)
            return self.cached[1]

        return dialogs.observe(lambda: q.grab(self.port, self.scratch), foreground, ocr)

    def field(self, window, box, **options):
        try:
            return read_line(window.body, *box, **options)
        except (OSError, ValueError, KeyError, RuntimeError):
            self.fail(window, 'OCR could not read the wizard field')

    def press(self, key):
        q.send_chord(self.port, key, self.layout)

    def guarded(self, window, key):
        return dialogs.guarded_key(window, self.observe, self.press, key)

    def start(self, window, name, now):
        subject = self.field(window, FIELDS[name])
        owners = [device for device in INF if device == subject]
        if len(owners) != 1:
            self.fail(window, 'unknown or unreadable hardware wizard device')
        owner = owners[0]
        if owner == CONTROLLER and self.leg in ('c-uas-device', 'c-uas-disk'):
            self.fail(window, 'unexpected controller wizard on the upgrade leg')
        if self.leg and owner in (BOT, UAS):
            bot_allowed = self.leg.startswith('a-bot-') or self.leg in ('d-bot-uas', 'e-late-cli')
            uas_allowed = not self.leg.startswith('a-bot-')
            if not (bot_allowed if owner == BOT else uas_allowed):
                self.fail(window, 'hardware wizard device does not match this leg')
        self.owner = owner
        self.stage = 'welcome'
        self.session_since = now
        self.proof = self.completed = None
        self.search_phase = 0
        self.copy_source = None
        self.recommended = False
        self.last_action = None
        self.session = Session(subject=owner, directory=self.shots, recognize=page,
                               wait_after_driver_ready=True, wait_timeout=self.PROGRESS_SECONDS)

    def expected_inf(self):
        if self.owner == UAS and self.leg in ('c-uas-device', 'c-uas-disk'):
            return UPGRADE_UAS_INF
        return INF[self.owner]

    def require_inf(self, window):
        # Match the full location row. A basename, clipped row or OEM alias
        # cannot authorize an install. Preserve the raw OCR for review.
        # The static path control cuts the last glyph on long staged paths, so
        # the final character can read as several candidates (F, P or R). Accept
        # only when exactly one candidate is an expected staged INF path and
        # every other candidate differs from it in the last character alone.
        try:
            candidates = read_candidates(window.body, *INF_ROW, path=True,
                                         clip_tail=INF_CLIP_EDGE)
        except (OSError, ValueError, KeyError, RuntimeError):
            self.fail(window, 'OCR could not read the wizard field')
        parsed = {normalized(text): text for text in candidates}
        expected = self.expected_inf()
        matches = [text for text in parsed if text in expected]
        if len(matches) != 1 or any(text[:-1] != matches[0][:-1] for text in parsed):
            raw = ' | '.join(sorted(candidates)) or '(unreadable)'
            self.fail(replace(window, text=window.text + '\nINF row: ' + raw),
                      'driver INF path is unreadable or differs from the expected staged INF')
        return matches[0]

    def configure(self, window, refresh):
        if self.owner != CONTROLLER:
            return core.default_search(window)
        if self.search_phase != 3:
            return False
        body = window.body
        return (self.location_checked(body) and
                self.field(window, LOCATION, path=True, edit=True).casefold() == TARGET.casefold())

    @staticmethod
    def location_checked(body):
        # Verify both the selected box and the three unchanged alternatives.
        check = ((152, 164), (153, 165), (154, 166), (157, 164), (158, 163))
        return (all(body.px(x, y) == (0, 0, 0) for x, y in check)
                and body.px(152, 162) == (255, 255, 255)
                and all(core.screens.patch_matches(body, 149, y, ((0, 0, 13, 13),), digest)
                        for y, digest in ((62, core.UNCHECKED), (94, core.UNCHECKED),
                                          (127, core.DISABLED_UNCHECKED))))

    def search_location(self, window):
        if self.search_phase == 0:
            if not core.default_search(window):
                self.fail(window, 'unexpected search location controls')
            acted = self.guarded(window, 'alt-l')
        elif self.search_phase == 1:
            if not self.location_checked(window.body):
                self.fail(window, 'Specify a location checkbox was not selected')
            acted = self.guarded(window, 'tab')
        else:
            # Tab selects the existing text in the editable combo box.
            body = window.body
            if not self.location_checked(body) or not any(
                    body.px(x, y) in ((0, 0, 128), (0, 0, 168)) for x in range(171, 190) for y in range(182, 195)):
                self.fail(window, 'search path field has no verified selection')
            current = self.observe()
            acted = current.trusted and current.identity == window.identity
            if acted:
                q.send_text(self.port, TARGET, self.layout)
        if acted:
            self.search_phase += 1

    def action(self, window, name):
        options = {}
        if name in FIELDS:
            raw = self.field(window, FIELDS[name])
            if raw != self.owner:
                self.fail(replace(window, text=window.text + '\nDevice: ' + raw),
                          'driver device is unreadable or differs from the expected device')
            if name == 'welcome':
                self.session.subject_verified = True
        if name == 'search-choice':
            if core.radio_choice(window, name) is not False:
                self.fail(window, 'search radio is unreadable or the driver list is selected')
            options['manual_selected'] = False
        if name == 'search-locations':
            if self.owner == CONTROLLER and self.search_phase < 3:
                self.search_location(window)
                return
            if self.owner == CONTROLLER:
                if not self.configure(window, self.observe):
                    self.fail(window, 'could not verify the typed search path')
            elif not core.default_search(window):
                self.fail(window, 'unexpected search location controls')
            # configure() verified the currently painted controls and did
            # not send input. The shared step will recheck before Enter.
            self.session.configured = window.identity
        if name == 'updated-driver':
            if core.radio_choice(window, name) is not True:
                self.fail(window, 'other-driver radio is selected or unreadable')
            # This 98 SE page selects the recommendation. The following Ready
            # page is the first install confirmation and must show the INF.
            if self.recommended:
                self.fail(window, 'repeated updated-driver choice')
            options['updated_selected'] = True
        if name == 'driver-ready':
            proposed = self.require_inf(window)
        if name != 'finish' and not next_enabled(window):
            return
        if name == 'finish' and not self.proof:
            self.fail(window, 'Finish has no staged-driver proof')
        step = self.session.step(window, self.observe, self.press, **options)
        if step.status in ('WAIT', 'CHANGED') or step.key == 'configure-search':
            return
        if step.status not in ('ADVANCED', 'FINISHED'):
            self.fail(window, f'hardware wizard {step.status}: {name}')
        self.last_action = name
        self.action_identity = window.identity
        if name == 'updated-driver':
            self.recommended = True
        if name == 'driver-ready':
            self.proof = proposed
        if name == 'finish':
            self.completed = self.owner
        self.stage = {'welcome': 'search-choice', 'search-choice': 'search-locations',
                      'search-locations': 'driver', 'updated-driver': 'driver', 'driver-ready': 'finish', 'finish': 'complete'}[name]
        self.log(f'9x {self.owner}: {name} ({self.evidence})')

    def covered_controller(self, window):
        left, top = self.session.owner_frame[1]
        modal_top = window.position[1]
        if modal_top < top + 18 + 105:
            return False
        screen = window.screen
        if not core.screens.patch_matches(screen, left, top, ((2, 2, 158, 14),),
                '47f49a4cd9d26052ed20a18b256823aea7f1bed0acbea5e47ecbe6d7265501e5'):
            return False
        body = dialogs.crop(screen, left, top + 18, left + 435, top + 18 + 105)
        covered = replace(window, body=body)
        if self.field(covered, FIELDS['finish']) != CONTROLLER:
            return False
        words = self.field(covered, (149, 79, 432))
        return words.startswith('Windows has finished installing the software')

    def restart(self, window, allowed):
        if self.owner != CONTROLLER or not self.proof or self.stage not in ('finish', 'complete'):
            self.fail(window, 'restart has no staged controller INF proof')
        if not allowed:
            self.fail(window, 'hardware wizard requested a second restart')
        if (window.body.w, window.body.h) != (357, 116) or not core.screens.patch_matches(
                window.body, 0, 0, ((101, 81, 75, 23), (182, 81, 75, 23)),
                '7fef2d3640d4ee3f70898e1515ab5b0532bb0f79a52d044fb96aceba4635b9e2'):
            self.fail(window, 'restart Yes control is unverified')
        if not self.covered_controller(window):
            self.fail(window, 'restart does not cover the completed controller wizard')
        def yes(key):
            # QEMU may close QMP before acknowledging the key.
            self.restart_sent_at = time.monotonic()
            self.restart_requested = True
            self.press(key)
        dialogs.guarded_key(window, self.observe, yes, 'ret')

    @staticmethod
    def path_selected(body, box):
        x, y, _ = box
        return body.px(x, y + 1) in ((0, 0, 128), (0, 0, 168))

    def media(self, window, name):
        if self.owner != CONTROLLER or not self.proof or self.stage != 'finish':
            self.fail(window, 'media request lacks staged controller INF proof')
        button, digest = MEDIA_OK[name]
        if not core.screens.patch_matches(window.body, 0, 0, (button,), digest):
            self.fail(window, 'the default media OK control is unverified')
        text = normalized(window.text)
        if name == 'insert-disk':
            if not core.has_phrase(core.tokens(text), 'rdc usb driver disk') and not re.search(
                    r"\b(?:rdc|pidc) lisb driver disk\b", text):
                self.fail(window, 'unexpected Insert Disk label')
            if self.guarded(window, 'ret'):
                self.last_action, self.action_identity = name, window.identity
            return
        if re.search(r"\brdcuxhci\.sys\b", text):
            source = TARGET
        elif re.search(r"\busbd\.sys\b", text):
            source = self.cd_source
        else:
            self.fail(window, 'unexpected file in Copying Files prompt')
        if (window.body.w, window.body.h) != (375, 179) or not re.search(r'\b(?:ok|0k)\b', text):
            self.fail(window, 'Copying Files controls are unverified')
        selected = self.path_selected(window.body, COPY_LOCATION)
        value = self.field(window, COPY_LOCATION, path=True, selected=selected, edit=True)
        if not value:
            self.fail(window, 'Copying Files source field is unreadable')
        if value.casefold() == source.casefold():
            if self.guarded(window, 'ret'):
                self.last_action, self.action_identity = name, window.identity
        elif self.copy_source == source or not selected:
            self.fail(window, 'Copying Files source field is unverified')
        else:
            current = self.observe()
            if current.trusted and current.identity == window.identity:
                q.send_text(self.port, source, self.layout)
                self.copy_source = source

    def poll(self, now, *, allow_restart):
        if self.restart_requested:
            return
        window = self.observe()
        frame = window.screen
        if frame is None:
            if self.pending:
                self.fail(window, 'could not refresh a pending hardware wizard')
            return
        if screens.blue_message(frame):
            self.fail(window, 'guest text-mode error before helper startup')
        matched = page(window)
        if matched is None:
            kind = screens.dialog98(frame, recognize_restart=True, recognize_insert_disk=True)
            if kind != 'other' or window.title in core.WIZARDS:
                self.fail(window, 'unknown hardware wizard page or OCR failure')
            if self.stage in (None, 'complete'):
                self.pending = self.since = None
                return
            if self.since is not None and now - self.since >= self.MAX_SECONDS:
                self.fail(window, 'hardware wizard disappeared before completion')
            return
        name = matched.name
        if name != self.pending:
            self.pending, self.since = name, now
        bound = self.PROGRESS_SECONDS if name in PROGRESS else self.MAX_SECONDS
        if now - self.since >= bound or (self.session_since is not None and
                self.stage != 'complete' and now - self.session_since >= self.MAX_SECONDS):
            self.fail(window, f'{name} did not complete within the hardware wizard deadline')
        if self.last_frame != window.identity:
            self.last_frame = window.identity
            self.keep(window, name)
        if name in PROGRESS:
            return
        if name == 'restart':
            self.restart(window, allow_restart)
            return
        if (self.last_action == name and name != 'finish' and
                (name not in ('copy-files', 'insert-disk') or window.identity == self.action_identity)):
            if self.action_identity != window.identity and name in ('welcome', 'updated-driver'):
                # A different choice or device at the same position is not a repaint.
                if self.field(window, FIELDS[name]) != self.owner or (
                        name == 'updated-driver' and core.radio_choice(window, name) is not True):
                    self.fail(window, 'device or driver selection changed after navigation')
            if self.action_identity != window.identity and name == 'driver-ready':
                if (self.field(window, FIELDS[name]) != self.owner
                        or self.require_inf(window) != self.proof):
                    self.fail(window, 'selected driver changed after Ready')
            return
        if name in ('copy-files', 'insert-disk'):
            self.media(window, name)
            return
        if (name == 'finish' and self.stage == 'complete' and window.position == self.session.owner_frame[1]
                and self.field(window, FIELDS[name]) == self.completed):
            return
        if name == 'welcome':
            if self.stage not in (None, 'complete', 'welcome'):
                self.fail(window, 'a new wizard replaced the pending device')
            if self.stage != 'welcome':
                self.start(window, name, now)
        if self.session is None or window.position != (self.session.owner_frame or (None, window.position))[1]:
            self.fail(window, 'wizard foreground changed before the driver was confirmed')
        if name != self.stage and not (self.stage == 'driver' and name in ('updated-driver', 'driver-ready')):
            self.fail(window, 'unknown or out-of-sequence hardware wizard page')
        if not self.pointer_parked and name == 'welcome':
            # No button event: keep the pointer out of subsequent text fields.
            q.hmp(self.port, 'mouse_move -1200 -1200', timeout=5)
            self.pointer_parked = True
            return
        self.action(window, name)

    def escape_install(self):
        """Dismiss only a verified, cancellable pre-install wizard."""
        window = self.observe()
        matched = page(window)
        if (matched and matched.name == 'welcome' and window.title == core.HARDWARE[0]
                and core.cancel_enabled(window) and self.guarded(window, 'esc')):
            self.keep(window, 'esc98')
            return True
        return False
