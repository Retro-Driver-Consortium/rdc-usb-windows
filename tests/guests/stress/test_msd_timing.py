import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest

import msd_timing


TRACE = """usb_msd_cmd_submit lun 0, tag 0x9, flags 0x00000080, len 10, data-len 4096
2000-01-01T00:00:00.000000Z usb_msd_cmd_submit lun 0, tag 0x1, flags 0x00000080, len 10, data-len 4096
2000-01-01T00:00:00.000010Z usb_msd_data_in 2048/4096 (scsi 4096)
2000-01-01T00:00:00.000030Z usb_msd_data_in 2048/2048 (scsi 2048)
2000-01-01T00:00:00.000040Z usb_msd_cmd_complete status 0, tag 0x1
2000-01-01T00:00:00.000050Z usb_msd_send_status status 0, tag 0x1, len 13
2000-01-01T00:00:00.000055Z usb_msd_cmd_submit lun 0, tag 0x2, flags 0x00000080, len 12, data-len 36
2000-01-01T00:00:00.000061Z usb_msd_data_in 36/36 (scsi 36)
2000-01-01T00:00:00.000070Z usb_msd_send_status status 0, tag 0x2, len 13
2000-01-01T00:00:00.000100Z usb_msd_cmd_submit lun 0, tag 0x3, flags 0x00000080, len 10, data-len 8192
2000-01-01T00:00:00.000130Z usb_msd_data_in 8192/8192 (scsi 8192)
2000-01-01T00:00:00.000135Z usb_msd_send_status status 0, tag 0x4, len 13
2000-01-01T00:00:00.000140Z usb_msd_send_status status 0, tag 0x3, len 13
2000-01-01T00:00:00.000165Z usb_msd_cmd_submit lun 0, tag 0x5, flags 0x00000000, len 10, data-len 4096
2000-01-01T00:00:00.000170Z usb_msd_data_in 4096/4096 (scsi 4096)
2000-01-01T00:00:00.000185Z usb_msd_data_out 4096/4096
2000-01-01T00:00:00.000205Z usb_msd_send_status status 0, tag 0x5, len 13
2000-01-01T00:00:00.000210Z usb_msd_cmd_complete status 0, tag 0x5
"""


class MsdTimingTests(unittest.TestCase):
    def test_timing_and_throughput_by_direction(self):
        report = msd_timing.summarize(TRACE.splitlines())
        self.assertEqual((4, 16420, 210),
                         (report['commands'], report['data_bytes'], report['span_us']))
        self.assertEqual({
            'submit_to_first_data_us': dict(median=20, p90=28),
            'last_data_to_status_us': dict(median=15, p90=19),
            'status_to_next_submit_us': dict(median=15, p90=23),
            'median_command_us': 45,
            'throughput_mb_s': 12288 / 90,
        }, report['reads'])
        self.assertEqual({
            'submit_to_first_data_us': dict(median=20, p90=20),
            'last_data_to_status_us': dict(median=20, p90=20),
            'status_to_next_submit_us': dict(median=None, p90=None),
            'median_command_us': 40,
            'throughput_mb_s': 102.4,
        }, report['writes'])

    def test_incomplete_command_counts_without_timing(self):
        report = msd_timing.summarize(TRACE.splitlines()[:3])
        self.assertEqual((1, 4096, 10),
                         (report['commands'], report['data_bytes'], report['span_us']))
        for direction in ('reads', 'writes'):
            self.assertIsNone(report[direction]['median_command_us'])
            self.assertIsNone(report[direction]['throughput_mb_s'])

    def test_multiple_logs_in_text_and_json(self):
        with tempfile.TemporaryDirectory() as directory:
            first = Path(directory, 'msd-trace-stress.log')
            second = Path(directory, 'msd-trace-stress-repeat.log')
            first.write_text(TRACE, encoding='ascii')
            second.write_text(TRACE.splitlines()[0], encoding='ascii')
            paths = [str(first), str(second)]
            with contextlib.redirect_stdout(io.StringIO()) as output:
                msd_timing.main(['--json', *paths])
            reports = json.loads(output.getvalue())
            self.assertEqual(paths, [report['log'] for report in reports])
            self.assertEqual([4, 0], [report['commands'] for report in reports])
            with contextlib.redirect_stdout(io.StringIO()) as output:
                msd_timing.main(paths)
            self.assertIn('span: 210 us', output.getvalue())
            self.assertIn('Throughput: 102.4 MB/s', output.getvalue())
            self.assertIn('Commands: 0, data: 0 bytes, span: 0 us', output.getvalue())


if __name__ == '__main__':
    unittest.main()
