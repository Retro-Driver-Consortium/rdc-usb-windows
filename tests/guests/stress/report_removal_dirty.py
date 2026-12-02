"""Summarize the three forced-removal evidence directories."""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]

from judge import removal_dirty


MAX_RECEIPT_AGE_S = 0.5


def report(root):
    result = json.loads((root / 'result.json').read_text(encoding='utf-8-sig'))
    if result.get('leg') != '98se-load':
        raise ValueError('expected 98se-load evidence')
    sample = removal_dirty(root)
    before = (sample.get('before_attach') or {}).get('value')
    detach = (sample.get('before_detach') or {}).get('value')
    age = sample.get('receipt_to_detach_s')
    post_error = sample.get('post_detach_disk_error')

    def reading(phase, value):
        error = (sample.get(phase) or {}).get('error')
        if value is not None:
            return f"{value} bytes"
        return f'unavailable ({error})' if error is not None else 'unavailable'

    if (post_error is True and before is not None and detach is not None and detach > before
            and age is not None and 0 <= age <= MAX_RECEIPT_AGE_S):
        conclusion = 'higher reading with verified post-detach popup, lazy-write attribution inconclusive'
    else:
        conclusion = 'lazy-write attribution inconclusive'
    print(f'{root}: before attach={reading("before_attach", before)}, '
          f'before detach={reading("before_detach", detach)}, '
          f'receipt to device_del={f"{age:.3f} s" if age is not None else "unavailable"}, '
          f'post-detach Disk Write Error={post_error if post_error is not None else "unavailable"}'
          f' -> {conclusion}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('evidence', nargs=3, type=Path)
    args = parser.parse_args()
    print('The report flags a higher pre-detach reading than the pre-attach baseline,')
    print('a screenshot-confirmed Disk Write Error observed after confirmed removal,')
    print(f'and a final sample received 0 to {MAX_RECEIPT_AGE_S:g} s before device_del.')
    print('The window covers host handling. The guest-wide VFAT counter may reflect')
    print('an earlier refresh. Lazy-write attribution requires a freshness bound for')
    print('both readings. Driver-side delay remains unassessed.')
    status = 0
    for root in args.evidence:
        try:
            report(root)
        except (OSError, ValueError) as exc:
            print(f'{root}: {exc}')
            status = 1
    return status


if __name__ == '__main__':
    raise SystemExit(main())
