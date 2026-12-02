"""Capture shell templates for the E0/matrix rig, including power and Tree.

Use the existing guest profile and an overlay. For Vista x64 use the
matrix boot-menu watcher to select Start Windows Normally. Let the
desktop settle, clear any windows, and leave the mouse
away from the lower-left menu. On the QEMU host, while that guest is
running, use:

    python tests/guests/capture_shell_template.py vista --qmp <port> --out <job-output>
    python tests/guests/capture_shell_template.py vista64 --qmp <port> --out <job-output>
    python tests/guests/capture_shell_template.py 8164 --qmp <port> --out <job-output>

On Vista the script takes a desktop screenshot, opens Start with the
Windows key (Ctrl+Esc on x64), waits for the menu, and takes an empty
Start-search screenshot. It types 'cmd' with the profile's Dvorak layout,
waits and takes the search screenshot. It then uses Ctrl+A to replace the
search word with D: and E: in turn and captures each, without submitting
any search. Each query must be visible before proceeding.
On 8.1 it takes a desktop screenshot, presses Windows+X with
the QWERTY layout, waits and takes a screenshot of the open menu.

To crop an existing screenshot instead, use --screenshot <PNG or PPM>.
Pass --desktop <PNG or PPM> for the required pinned pre-menu frame.
For Vista, supply the focused empty search frame as --screenshot and
three --verify frames for cmd, D: and E:, in that order. Ordinary PNG
input uses Pillow if it is not in qemuguest's screenshot format.

Expected output in the job folder, by profile:
  vista:    start-search-vista.png
  vista64:  start-search-vista64.png and desktop-vista64.png
  8164:     winx-menu-8164.png
Without --out, the script creates a new job folder in the system temporary
directory. Supply a new directory when using --out. For release captures, adopt
confirmed run evidence with rigcore/adopt_shell_templates.py.
The loader takes these RGB PNGs directly. Magenta pixels in a menu crop
are excluded from matching. The Vista x64 image supplies its own desktop
signature as well as its Start-search crop.
"""

import argparse
import os
from hashlib import sha256
from pathlib import Path
import tempfile
import time

import qemuguest as q
import screens


def sweetlow_candidate(frame):
    """Use the archived desktop only as a reference for new capture evidence."""
    if frame is None or (frame.w, frame.h) != screens.SWEETLOW_SIZE:
        return None
    masked = screens.captured_patch(frame, screens.SWEETLOW_DESKTOP)
    return masked if masked.digest() == screens.SWEETLOW_REFERENCE else None


def read_screen(path):
    if path.suffix.lower() == '.ppm':
        return q.read_ppm(str(path))
    try:
        return q.read_rig_png(path)
    except ValueError:
        from PIL import Image
        with Image.open(path) as image:
            rgb = image.convert('RGB')
            return q.Screen(*rgb.size, rgb.tobytes())


# Sampled from the first signed-in desktop readings in the guarded capture
# evidence. The taskbar left of the tray, wallpaper, icons and the area
# above the tray are included. Coordinates below are cell coordinates.
CAPTURE_GRID = {
    # minute-01 and minute-02, Vista x86
    'vista': ((800, 600), 34,
              '6c702c94f0e49ab880385004ada6724e43c755224d464b0d8fc3068839e01b40'),
    # Vista x64 minute-02 (colored) and minute-21 (black wallpaper).
    'vista64': ((1024, 768), 37,
                '1f4d38a20feade63cb8381c6583009a3c0b97c4ab91a9a9cf129f2e73513669f',
                '72a5b10824197a3ac0fcffd07a67401e8d8ea530720f3bd8bec1d4c1d138d4ad'),
    # minute-02 through minute-05, Windows 8.1 x64
    '8164': ((1024, 768), 40,
             '18c8e9b1e30abda0697270060407ca804a8c8b8a6d1a720fcf3963152057396d'),
}


# Glyph masks from the cap2 Vista x86 empty field and the cap5 Vista x64
# open and search frames. The search field is located from the bottom.
VISTA_EMPTY_SEARCH = {
    'vista': 'b2c4321b21be530e96d149d54bd3fa040f81f5ba975175e94fc7e45a890c4e0e',
    'vista64': '56e627103ba44dd57ab2cc236ad2a7354ab897498b9c3c4f743910a6dda2b8f7',
}
# Editable field coordinates relative to the lower-left of the screen.
VISTA_SEARCH_LEFT = 14
VISTA_SEARCH_RIGHT = 225
VISTA_SEARCH_TOP = 56
VISTA_SEARCH_BOTTOM = 41
VISTA_SEARCH_QUERIES = {
    'cmd': '1e849d48c87dc7e6c20afdcf6934948a7da32c09b8aaee8915b91bc09217c573',
    'D:': '1389b88b3cce504a42859f2747abff7599d918aaa83f1b82013d4ecd3d8e1c3c',
    'E:': 'fae8425cdbf795ee1c478030091d2204bf2060d9064fddb10669d24baa3decd9',
}


# Native cap4 Vista x86 failure frame. The balloon tail continues into
# the tray. Coordinates are left, top, width, height.
VISTA_DEFENDER_BOX = (303, 493, 354, 77)
VISTA_DEFENDER_DIGEST = '4fa83604c2d3a1e46825cc0468b92a01cd92934b74d03968c1c3549f89878bb7'
VISTA_BLACK_DESKTOP_BOXES = (
    (0, 0, 800, 300), (0, 300, 396, 26), (428, 300, 372, 26),
    (0, 326, 800, 167), (0, 493, 303, 77), (657, 493, 143, 77),
    (0, 570, 580, 30),
)
VISTA_BLACK_DESKTOP_DIGEST = 'c4312a61cdca1980d94c06a5e08fa7aebea8bc043fa50cf22fa59436bd5c6627'


def rectangle_rows(frame, box):
    left, top, width, height = box
    if not (0 <= left <= left + width <= frame.w and 0 <= top <= top + height <= frame.h):
        raise ValueError('rectangle lies outside the capture frame')
    for y in range(top, top + height):
        start = (y * frame.w + left) * 3
        yield frame.rgb[start:start + width * 3]


def vista_defender_balloon(frame):
    return ((frame.w, frame.h) == (800, 600) and
            screens.patch_matches(frame, 0, 0, (VISTA_DEFENDER_BOX,), VISTA_DEFENDER_DIGEST))


def vista_clear_balloon_area(frame):
    return all(not any(row) for row in rectangle_rows(frame, VISTA_DEFENDER_BOX))


def vista_black_desktop(frame):
    return ((frame.w, frame.h) == (800, 600) and
            screens.patch_matches(frame, 0, 0, VISTA_BLACK_DESKTOP_BOXES, VISTA_BLACK_DESKTOP_DIGEST)
            and (vista_defender_balloon(frame) or vista_clear_balloon_area(frame)))


def vista_menu_closed(desktop, frame, *, profile='vista'):
    """Verify the observed Start footprint and taskbar left of the tray."""
    size, *_ = CAPTURE_GRID[profile]
    if (desktop.w, desktop.h) != size or (frame.w, frame.h) != size:
        return False
    if profile == 'vista64':
        # The native close frame changes the orb and tray after Start closes.
        boxes = ((0, 232, 411, 502), (0, 734, 10, 34), (50, 734, 730, 34))
    elif vista_defender_balloon(frame) or (
            vista_defender_balloon(desktop) and vista_clear_balloon_area(frame)):
        # The known balloon overlaps Start's lower right and the wallpaper
        # above the taskbar. The taskbar itself is clear left of the tray.
        boxes = ((0, 64, 411, 429), (0, 493, 303, 77), (0, 570, 580, 30))
    else:
        boxes = ((0, 64, 411, 506), (0, 566, 580, 34))
    return all(tuple(rectangle_rows(frame, box)) == tuple(rectangle_rows(desktop, box))
               for box in boxes)


def sample_screen(screen):
    """Average RGB cells for the diagnostic view and capture desktop gate."""
    width = min(48, screen.w)
    height = max(1, min(36, width * screen.h // screen.w))
    stride = screen.w * 3
    columns = [(x * screen.w // width * 3, (x + 1) * screen.w // width * 3)
               for x in range(width)]
    pixels = bytearray()
    for y in range(height):
        top, bottom = y * screen.h // height, (y + 1) * screen.h // height
        for left, right in columns:
            cell = b''.join(screen.rgb[line * stride + left:line * stride + right]
                            for line in range(top, bottom))
            count = len(cell) // 3
            pixels.extend(sum(cell[channel::3]) // count for channel in range(3))
    return q.Screen(width, height, pixels)


def capture_desktop_boxes(tray):
    return ((0, 0, 48, 17), (0, 17, 23, 3), (26, 17, 22, 3),
            (0, 20, 48, 14), (0, 34, tray, 2))


def capture_desktop_sample(profile, sample):
    """Match a diagnostic grid while covering the area above the tray."""
    _, tray, *digests = CAPTURE_GRID[profile]
    return ((sample.w, sample.h) == (48, 36) and
            any(screens.patch_matches(sample, 0, 0, capture_desktop_boxes(tray), digest)
                for digest in digests))


def capture_desktop_identity(profile, frame):
    """Return a full-pixel identity for settling a sampled desktop match."""
    if profile == 'vista' and vista_black_desktop(frame):
        return VISTA_BLACK_DESKTOP_DIGEST
    size, tray, *_ = CAPTURE_GRID[profile]
    if (frame.w, frame.h) != size or not capture_desktop_sample(profile, sample_screen(frame)):
        return None
    digest = sha256()
    for x, y, w, h in capture_desktop_boxes(tray):
        left, right = x * frame.w // 48, (x + w) * frame.w // 48
        top, bottom = y * frame.h // 36, (y + h) * frame.h // 36
        for row in range(top, bottom):
            start = row * frame.w
            digest.update(frame.rgb[(start + left) * 3:(start + right) * 3])
    return digest.hexdigest()


def require_capture_desktop(profile, frame):
    identity = capture_desktop_identity(profile, frame)
    if identity is None:
        raise ValueError('capture desktop did not match the pinned profile')
    return identity


def shell_keys(profile):
    if profile == 'vista64':
        return 'ctrl-esc', 'dvorak'
    if profile == 'vista':
        return 'meta_l', 'dvorak'
    return 'meta_l-x', 'qwerty'


def open_menu(profile, port, desktop, observe, *, desktop_check=None, stage='capture'):
    """Open Start or Win+X and require menu pixels before further input."""
    shortcut, layout = shell_keys(profile)
    kind = screens.SHELL_MENU_TEMPLATES[profile]
    q.send_chord(port, shortcut, layout)
    time.sleep(5)
    frame = observe(stage + '-open-first')
    # Explorer can finish drawing after the first menu frame.
    # Require successive matching crops and retry only on a verified desktop.
    for attempt in range(2):
        previous = None
        for sample in range(6):
            try:
                candidate = menu_template(kind, frame, desktop=desktop)
            except ValueError:
                previous = None
            else:
                if previous == candidate.rgb:
                    return frame, candidate
                previous = candidate.rgb
            if sample < 5:
                time.sleep(2)
                frame = observe(stage + '-open-last')
        if attempt or desktop_check is None or not desktop_check(frame):
            break
        q.send_chord(port, shortcut, layout)
        time.sleep(5)
        frame = observe(stage + '-retry-first')
    raise ValueError(f'{profile} did not show stable menu pixels after {shortcut}')


def require_capture_size(profile, frame):
    if profile not in CAPTURE_GRID:
        raise ValueError('missing capture grid for ' + profile)
    size, *_ = CAPTURE_GRID[profile]
    if (frame.w, frame.h) != size:
        raise ValueError(f'{profile} requires {size[0]}x{size[1]} capture frames')
    return frame


def vista_search(frame):
    """Identify the search text without counting the blinking insertion caret."""
    columns = range(VISTA_SEARCH_LEFT, VISTA_SEARCH_RIGHT)
    carets = [x for x in columns
              if sum(max(frame.px(x, y)) < 130
                     for y in range(frame.h - VISTA_SEARCH_TOP, frame.h - VISTA_SEARCH_BOTTOM)) >= 12]
    caret = carets[0] if len(carets) == 1 else None
    text = bytes(x != caret and min(frame.px(x, y)) < 180
                 for y in range(frame.h - 53, frame.h - 44) for x in columns)
    return sha256(text).hexdigest(), caret


def search_caret(frame, digest, *, empty=False):
    actual, caret = vista_search(frame)
    if actual == digest and caret is not None and (caret == VISTA_SEARCH_LEFT) == empty:
        return caret
    return None


def search_selected(frame, end):
    # Ctrl+A hides the caret. Require the active blue highlight to cover
    # the previous text span, with light glyphs inside the selection.
    left = VISTA_SEARCH_LEFT
    top, bottom = frame.h - 55, frame.h - 43
    color = frame.px(left, top)
    red, green, blue = color
    return (blue > red + 50 and blue > green + 25
            and all(frame.px(x, y) == color for y in (top, bottom) for x in range(left, end))
            and frame.px(end + 1, top) != color
            and any(min(frame.px(x, y)) >= 220
                    for y in range(top + 2, bottom) for x in range(left, end)))


def wait_search_frame(kind, patch, observe, stage, ready):
    pixels = screens.menu_pixels(patch)
    for attempt in range(9):
        if attempt:
            time.sleep(0.23)
        frame = observe(stage)
        actual = screens.captured_patch(frame, kind)
        if all(actual.rgb[i:i + 3] == rgb for i, rgb in pixels.items()):
            result = ready(frame)
            if result:
                return frame, result
    raise ValueError('Vista Start Search lost focus at ' + stage)


def require_search_query(frame, query, digest):
    if vista_search(frame)[0] != digest:
        raise ValueError('Vista Start Search did not show ' + query)


def capture_live(profile, port, scratch, *, desktop_check=None, observe=None):
    def checked_frame(stage):
        frame = q.grab(port, scratch) if observe is None else observe(stage)
        return require_capture_size(profile, frame)

    desktop = checked_frame('capture-baseline')
    if desktop_check is None:
        identity = require_capture_desktop(profile, desktop)

        def desktop_check(frame):
            return capture_desktop_identity(profile, frame) == identity

        time.sleep(8)
        desktop = checked_frame('capture-baseline')
    if not desktop_check(desktop):
        raise ValueError('clean desktop lost before opening the shell menu')
    kind = screens.SHELL_MENU_TEMPLATES[profile]
    _, layout = shell_keys(profile)
    menu, patch = open_menu(profile, port, desktop, checked_frame, desktop_check=desktop_check)
    variants = []
    if profile in VISTA_EMPTY_SEARCH:
        previous = VISTA_EMPTY_SEARCH[profile]
        for index, (query, digest) in enumerate(VISTA_SEARCH_QUERIES.items()):
            focused, caret = wait_search_frame(
                kind, patch, checked_frame, f'capture-search-focus-{index + 1}',
                lambda frame: search_caret(frame, previous, empty=index == 0))
            if index:
                q.send_chord(port, 'ctrl-a', layout)
                wait_search_frame(kind, patch, checked_frame, f'capture-search-selected-{index + 1}',
                                  lambda frame: search_selected(frame, caret))
            else:
                menu_template(kind, menu, desktop=desktop, variants=(focused,))
                menu = focused
            q.send_text(port, query, layout)
            time.sleep(3)
            observed = checked_frame(f'capture-search-{index + 1}')
            require_search_query(observed, query, digest)
            variants.append(observed)
            patch = menu_template(kind, menu, desktop=desktop, variants=variants)
            previous = digest

        def closed(frame):
            return vista_menu_closed(desktop, frame, profile=profile)
    else:
        closed = desktop_check

    before_escape = checked_frame('capture-before-escape')
    if variants:
        require_search_query(before_escape, query, digest)
    menu_template(kind, menu, desktop=desktop, variants=(before_escape,))
    q.send_chord(port, 'esc', layout)
    final = desktop_after_escape(profile, port, scratch, patch, closed,
                                 observe=lambda stage: checked_frame('capture-close-' + stage))
    if not closed(final):
        raise ValueError('clean desktop did not return after capture')
    return with_desktop(profile, kind, patch, desktop)


def desktop_after_escape(profile, port, scratch, template, desktop_check, *, retain=None, observe=None):
    """Observe Escape before issuing any further shell input."""
    def grab(stage):
        frame = q.grab(port, scratch) if observe is None else observe(stage)
        if retain is not None:
            retain(frame, stage)
        return frame

    time.sleep(3)
    frame = grab('escape')
    if profile not in ('vista', 'vista64') or desktop_check(frame):
        return frame

    # Vista can clear Start Search on Escape and leave Start open.
    kind = screens.SHELL_MENU_TEMPLATES[profile]
    size, *_ = CAPTURE_GRID[profile]
    if (frame.w, frame.h) != size:
        return frame
    actual = screens.captured_patch(frame, kind)
    pixels = screens.menu_pixels(template)
    if screens.usable_menu(pixels) and all(actual.rgb[i:i + 3] == rgb for i, rgb in pixels.items()):
        q.send_chord(port, 'meta_l', 'dvorak')
        time.sleep(3)
        frame = grab('toggle')
    return frame


def menu_template(kind, menu, *, desktop=None, variants=()):
    if any((frame.w, frame.h) != (menu.w, menu.h)
           for frame in [desktop, *variants] if frame is not None):
        raise ValueError('all screenshots must use the same screen size')

    patch = screens.captured_patch(menu, kind)
    baseline = screens.captured_patch(desktop, kind).rgb if desktop is not None else None
    other = [screens.captured_patch(frame, kind).rgb for frame in variants]
    pixels = bytearray(patch.rgb)
    x, bottom, _, _ = screens.SHELL_MENU_BOXES[kind]
    y = menu.h - bottom
    left, top, width, height = VISTA_DEFENDER_BOX
    vista = kind in ('start-search-vista', 'start-search-vista64')
    for i in range(0, len(patch.rgb), 3):
        rgb = patch.rgb[i:i + 3]
        row, col = divmod(i // 3, patch.w)
        screen_x, screen_y = x + col, y + row
        balloon = (kind == 'start-search-vista' and left <= screen_x < left + width
                   and top <= screen_y < top + height)
        search = (vista and VISTA_SEARCH_LEFT <= screen_x < VISTA_SEARCH_RIGHT
                  and VISTA_SEARCH_BOTTOM < menu.h - screen_y <= VISTA_SEARCH_TOP)
        changed = any(sample[i:i + 3] != rgb for sample in other)
        if changed and not (balloon or search):
            raise ValueError(f'{kind} changed outside the search and balloon areas at '
                             f'({screen_x}, {screen_y})')
        on_desktop = baseline is not None and baseline[i:i + 3] == rgb
        if balloon or changed or on_desktop:
            pixels[i:i + 3] = screens.MENU_IGNORED_PIXEL
        elif rgb == screens.MENU_IGNORED_PIXEL and not search:
            raise ValueError(f'{kind} contains the mask color at ({screen_x}, {screen_y})')
    patch = q.Screen(patch.w, patch.h, bytes(pixels))
    if not screens.usable_menu(screens.menu_pixels(patch)):
        reason = 'too few stable menu pixels in ' + kind
        if baseline is not None:
            reason += ' that differ from the desktop'
        raise ValueError(reason)
    return patch


def with_desktop(profile, kind, patch, desktop):
    templates = {kind: patch}
    if profile == 'vista64':
        templates['desktop-vista64'] = screens.captured_patch(desktop, 'desktop-vista64')
    return templates


def make_templates(profile, desktop, menu, variants):
    if desktop is None:
        raise ValueError('a desktop screenshot is required for ' + profile)
    variants = tuple(variants)
    for frame in (menu, desktop, *variants):
        require_capture_size(profile, frame)
    require_capture_desktop(profile, desktop)
    if profile in VISTA_EMPTY_SEARCH:
        if search_caret(menu, VISTA_EMPTY_SEARCH[profile], empty=True) is None:
            raise ValueError('Vista Start Search did not show the focused empty field')
        if len(variants) != len(VISTA_SEARCH_QUERIES):
            raise ValueError('Vista screenshot input requires --verify frames for cmd, D: and E:')
        for frame, (query, digest) in zip(variants, VISTA_SEARCH_QUERIES.items()):
            require_search_query(frame, query, digest)
    kind = screens.SHELL_MENU_TEMPLATES[profile]
    patch = menu_template(kind, menu, desktop=desktop, variants=variants)
    return with_desktop(profile, kind, patch, desktop)


def publish_templates(output, templates):
    parent = Path(tempfile.gettempdir()) if output is None else output.parent
    parent.mkdir(parents=True, exist_ok=True)
    if output is not None and os.path.lexists(output):
        raise FileExistsError('output already exists: ' + str(output))
    with tempfile.TemporaryDirectory(dir=parent, prefix='shell-templates-') as scratch:
        staging = Path(scratch) / 'crops'
        staging.mkdir()
        for kind, patch in templates.items():
            q.write_png(staging / (kind + '.png'), patch)
        if output is None:
            output = parent / (Path(scratch).name + '-output')
        if os.path.lexists(output):
            raise FileExistsError('output already exists: ' + str(output))
        staging.rename(output)
    return [output / (kind + '.png') for kind in templates]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('profile', choices=screens.SHELL_MENU_TEMPLATES)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--screenshot', type=Path)
    source.add_argument('--qmp', type=int, metavar='PORT', help='already booted guest at a clear desktop')
    parser.add_argument('--desktop', type=Path)
    parser.add_argument('--verify', type=Path, action='append', default=[], metavar='SCREENSHOT')
    parser.add_argument('--out', type=Path, help='job output folder (default: new temporary folder)')
    args = parser.parse_args(argv)
    if args.qmp is not None and (args.desktop or args.verify):
        parser.error('--desktop and --verify are for screenshot input')
    if args.screenshot and not args.desktop:
        parser.error('--desktop is required for ' + args.profile + ' screenshot input')
    try:
        if args.qmp is not None:
            with tempfile.TemporaryDirectory() as scratch:
                templates = capture_live(args.profile, args.qmp, str(Path(scratch) / 'screen.ppm'))
        else:
            desktop = read_screen(args.desktop)
            menu = read_screen(args.screenshot)
            variants = [read_screen(path) for path in args.verify]
            templates = make_templates(args.profile, desktop, menu, variants)
        for target in publish_templates(args.out, templates):
            print(target)
    except (ImportError, OSError, ValueError, q.QmpError) as error:
        parser.exit(1, 'capture failed: %s\n' % error)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
