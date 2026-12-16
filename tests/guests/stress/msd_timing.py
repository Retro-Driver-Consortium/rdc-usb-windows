"""Summarize timestamped QEMU USB mass-storage traces from the stress rig."""

import argparse
from collections import defaultdict
from dataclasses import dataclass
from datetime import datetime, timedelta
import json
from pathlib import Path
import re
from statistics import median


EVENT = re.compile(
    r'^(\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{6})Z\s+'
    r'usb_msd_(cmd_submit|data_in|data_out|send_status|cmd_complete)\b\s*(.*)'
)
SUBMIT = re.compile(r'\btag (0x[0-9a-fA-F]+), flags (0x[0-9a-fA-F]+), len \d+, data-len (\d+)\b')
TAG = re.compile(r'\btag (0x[0-9a-fA-F]+)\b')
MICROSECOND = timedelta(microseconds=1)


@dataclass
class Command:
    tag: int
    size: int
    direction: str
    submit: int
    first_data: int = None
    last_data: int = None
    status: int = None


def distribution(samples):
    if not samples:
        return dict(median=None, p90=None)
    ordered = sorted(samples)
    index, fraction = divmod(9 * (len(ordered) - 1), 10)
    lower = ordered[index]
    upper = ordered[min(index + 1, len(ordered) - 1)]
    return dict(median=median(ordered), p90=lower + (upper - lower) * fraction / 10)


def summarize(lines):
    commands = data_bytes = span = 0
    first = current = None
    timings = {direction: defaultdict(list) for direction in ('reads', 'writes')}
    timed_bytes = dict(reads=0, writes=0)

    for line in lines:
        match = EVENT.match(line)
        if not match:
            continue
        timestamp, event, details = match.groups()
        stamp = datetime.fromisoformat(timestamp)
        if first is None:
            first = stamp
        span = (stamp - first) // MICROSECOND

        if event == 'cmd_submit':
            if current is not None and current.status is not None:
                timings[current.direction]['status_to_next_submit_us'].append(span - current.status)
            current = None
            submit = SUBMIT.search(details)
            if not submit:
                continue
            tag, flags, size = submit.groups()
            size = int(size)
            commands += 1
            data_bytes += size
            if size >= 4096:
                direction = 'reads' if int(flags, 16) & 0x80 else 'writes'
                current = Command(int(tag, 16), size, direction, span)
            continue

        if current is None or current.status is not None:
            continue
        expected = 'data_in' if current.direction == 'reads' else 'data_out'
        if event == expected:
            if current.first_data is None:
                current.first_data = span
            current.last_data = span
        elif event == 'send_status':
            tag = TAG.search(details)
            if not tag or int(tag[1], 16) != current.tag:
                continue
            current.status = span
            samples = timings[current.direction]
            samples['command_us'].append(span - current.submit)
            timed_bytes[current.direction] += current.size
            if current.first_data is not None:
                samples['submit_to_first_data_us'].append(current.first_data - current.submit)
                samples['last_data_to_status_us'].append(span - current.last_data)

    report = dict(commands=commands, data_bytes=data_bytes, span_us=span)
    for direction, samples in timings.items():
        whole = samples['command_us']
        total_us = sum(whole)
        report[direction] = {
            'submit_to_first_data_us': distribution(samples['submit_to_first_data_us']),
            'last_data_to_status_us': distribution(samples['last_data_to_status_us']),
            'status_to_next_submit_us': distribution(samples['status_to_next_submit_us']),
            'median_command_us': median(whole) if whole else None,
            # Bytes per microsecond is numerically equal to decimal MB/s.
            'throughput_mb_s': timed_bytes[direction] / total_us if total_us > 0 else None,
        }
    return report


def print_report(report):
    def number(value):
        return 'n/a' if value is None else f'{value:.12g}'

    print(report['log'])
    print(f"  Commands: {report['commands']}, data: {report['data_bytes']} bytes, "
          f"span: {report['span_us']} us")
    for direction in ('reads', 'writes'):
        print(f'  {direction.capitalize()} (data-len >= 4096):')
        stats = report[direction]
        for key, label in (
            ('submit_to_first_data_us', 'Submit to first data'),
            ('last_data_to_status_us', 'Last data to status'),
            ('status_to_next_submit_us', 'Status to next submit'),
        ):
            values = stats[key]
            print(f"    {label}: median {number(values['median'])} us, "
                  f"p90 {number(values['p90'])} us")
        print(f"    Submit to status: median {number(stats['median_command_us'])} us")
        print(f"    Throughput: {number(stats['throughput_mb_s'])} MB/s")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--json', action='store_true', help='output JSON')
    args = parser.parse_args(argv)
    reports = []
    for path in args.logs:
        try:
            with path.open(encoding='ascii', errors='replace') as source:
                reports.append(dict(log=str(path), **summarize(source)))
        except OSError as error:
            parser.error(str(error))
    if args.json:
        print(json.dumps(reports, indent=2))
    else:
        for report in reports:
            print_report(report)


if __name__ == '__main__':
    main()
