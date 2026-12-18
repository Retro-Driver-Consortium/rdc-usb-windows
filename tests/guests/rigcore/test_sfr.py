"""Host tests of the start-failure record reader (sfr.py; design record
0261). Run with python -B -I."""
import sys
import unittest
from pathlib import Path

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS))

from rigcore import sfr

VER = sfr.version_word(0, 1, 7, 0)


def record(step=14, status=0xC0000001, detail=3, text=b'other', flags=0x80000003, attempt=1, length=96,
           vector=0x93, bar_low=0xFEBF0000, bar_high=0):
    w = [0x52465352, 1, length, 1, VER, step, status, detail, 0, bar_low, bar_high, 0x4000, 11, vector, flags, attempt]
    b = b''.join(x.to_bytes(4, 'little') for x in w)
    return b + text + b'\0' * (32 - len(text)) + b'\0' * (length - 96)


def rdcudev_line(b):
    words = ' '.join('%08X' % int.from_bytes(b[i:i + 4], 'little') for i in range(0, len(b) - len(b) % 4, 4))
    tail = ''.join(' %02X' % x for x in b[len(b) - len(b) % 4:])
    return '    RdcUsbStartFailure = binary, %d bytes: %s%s\n' % (len(b), words, tail)


def regexport(b):
    hexs = ','.join('%02x' % x for x in b)
    out, line = [], '"RdcUsbStartFailure"=hex:'
    for part in hexs.split(','):
        if len(line) > 70:
            out.append(line + ',\\')
            line = '  ' + part
        else:
            line += ('' if line.endswith(':') else ',') + part
    out.append(line)
    return '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0001]\r\n' + \
        '\r\n'.join(out) + '\r\n"DriverDesc"="x"\r\n'


class SfrTests(unittest.TestCase):
    def test_a_failed_test_record_read_from_rdcudev_passes(self):
        b = record()
        rec = sfr.parse(sfr.from_rdcudev('device x\n  status = 1, problem = 10\n' + rdcudev_line(b)))
        self.assertEqual(sfr.check_failed_test(rec, VER), [])

    def test_version_2_with_the_original_fields_passes(self):
        b = record(length=300)
        b = b[:4] + (2).to_bytes(4, 'little') + b[8:]
        self.assertEqual(sfr.check_failed_test(sfr.parse(sfr.from_rdcudev(rdcudev_line(b))), VER), [])

    def test_version_2_evidence_from_both_guest_paths(self):
        b = bytearray(record(length=300, flags=0x30))
        b[4:8] = (2).to_bytes(4, 'little')
        words = [0x01100040] + [0] * 7 + [0x10000, 0, 0, 0, 1234, 0x1101, 7]
        words += [19, 16, 3, 1] + [0x03100501, 0x203] * 16
        b[96:] = b''.join(w.to_bytes(4, 'little') for w in words)
        for dump, extract in ((rdcudev_line, sfr.from_rdcudev), (regexport, sfr.from_regexport)):
            rec = sfr.parse(extract(dump(b)))
            self.assertEqual(rec['init']['identity'][0], 0x01100040)
            self.assertEqual(rec['init']['words'], [0x10000, 0, 0, 0])
            self.assertEqual(rec['init']['waited_us'], 1234)
            self.assertEqual(rec['init']['valid'], 0x1101)
            self.assertEqual(rec['init']['step'], 7)
            self.assertEqual(rec['ports'], dict(count=19, skipped=3, trimmed=1,
                                                 entries=[(0x03100501, 0x203)] * 16))
        b[160:164] = (17).to_bytes(4, 'little')
        self.assertNotIn('ports', sfr.parse(b))
        self.assertIsNone(sfr.parse(b[:-1]))
        b[8:12] = (155).to_bytes(4, 'little')
        self.assertNotIn('init', sfr.parse(b))

    def test_a_failed_test_record_read_from_a_regedit_export_passes(self):
        rec = sfr.parse(sfr.from_regexport(regexport(record())))
        self.assertEqual(sfr.check_failed_test(rec, VER), [])

    def test_the_cleared_record_passes_and_a_failure_does_not(self):
        c = record(step=0, status=0, detail=0, text=b'cleared', flags=0x80000000, attempt=0)
        c = c[:36] + b'\0' * 20 + c[56:]
        self.assertEqual(sfr.check_cleared(sfr.parse(sfr.from_rdcudev(rdcudev_line(c))), VER), [])
        self.assertNotEqual(sfr.check_cleared(sfr.parse(record()), VER), [])
        flagged = c[:56] + (0x80000001).to_bytes(4, 'little') + c[60:]
        self.assertTrue(any('flags' in x for x in sfr.check_cleared(sfr.parse(flagged), VER)))

    def test_each_field_that_differs_is_named(self):
        for kw, field in ((dict(flags=0x80000001), 'interrupt'), (dict(vector=0), 'interrupt'), (dict(flags=0x80000013), 'flags'),
                          (dict(step=13), 'step'), (dict(detail=2), 'detail'), (dict(status=0xC000009A), 'status'),
                          (dict(text=b'oth'), 'text'), (dict(flags=3), 'test build'), (dict(attempt=0), 'attempt')):
            bad = sfr.check_failed_test(sfr.parse(record(**kw)), VER)
            self.assertTrue(any(field in x for x in bad), (kw, bad))
        self.assertTrue(sfr.check_failed_test(sfr.parse(record()), VER + 1))
        self.assertEqual(sfr.check_failed_test(sfr.parse(record(bar_low=0, bar_high=1)), VER), [])
        self.assertEqual(sfr.check_failed_test(sfr.parse(record(flags=0x80000007)), VER), [])

    def test_what_is_not_the_layout_is_refused(self):
        b = record()
        self.assertIsNone(sfr.parse(b[:95]))
        self.assertIsNone(sfr.parse(b'\0' + b[1:]))
        self.assertIsNone(sfr.parse(b[:4] + (0).to_bytes(4, 'little') + b[8:]))
        self.assertIsNone(sfr.parse(record(length=96)[:8] + (100).to_bytes(4, 'little') + b[12:]))
        self.assertIsNotNone(sfr.parse(record(length=100)))
        self.assertEqual(sfr.check_failed_test(None, VER), ['no record of the layout'])

    def test_the_value_must_be_on_its_own_named_line(self):
        b = record()
        other = rdcudev_line(b).replace('RdcUsbStartFailure', 'RdcUsbMode4Refusal')
        self.assertIsNone(sfr.from_rdcudev(other))
        self.assertIsNone(sfr.from_rdcudev(rdcudev_line(b).replace('96 bytes', '100 bytes')))
        self.assertIsNone(sfr.from_regexport('"RdcUsbMode4Refusal"=hex:52,53\r\n'))

    def test_the_repository_version_is_read(self):
        v = sfr.repo_version(str(GUESTS.parents[1]))
        self.assertEqual(v >> 24, 0)


if __name__ == '__main__':
    unittest.main()
