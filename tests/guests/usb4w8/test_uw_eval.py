"""Host self-test of the Windows 8.1/10 x64 Thunderbolt reading's judge and plan.

Made-up guest text for a passing run, then each required piece taken away or
a contrary value put in, one at a time: the named row must leave PASS. No guest.
  python -B -m unittest discover -s tests/guests/usb4w8 -p "test_*.py" -v
"""
import copy
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import uw_eval as E  # noqa: E402
import run_usb4w8 as R  # noqa: E402

CM = 'a' * 64
NET = 'b' * 64
NHI_OK = ('--- nhi\ndevice PCI\\VEN_8086&DEV_15BF&SUBSYS_00000000&REV_06\\3&0&0\n'
          '  status = 0180600A, problem = 0 (started)\n  service = "rdcucm"\n')
SVC_RUN = '--- svc rdcucm\nservice rdcucm: state 4 (1 stopped, 4 running), win32 exit 0, service exit 0\n'
SVC_GONE = '--- svc %s\nservice %s: not opened, error 1060\n'
TREE = '0 | status=00000000 | problem=0 | ROOT\\ACPI_HAL\\0000 | HAL\n1 | status=0 | problem=0 | PCI\\VEN_8086&DEV_15BF\\X | NHI\n'


def tb(nhi, svc_cm, drivers, store='', folder=''):
    return (svc_cm + SVC_GONE % ('rdcunet', 'rdcunet') + SVC_GONE % ('rdcuxhci', 'rdcuxhci') + nhi +
            '--- ports\n--- net\n--- oem\noem1.inf\n--- drivers\n' + drivers +
            '--- store rdcunet\n' + store + '--- store rdcucm\n' + store + '--- install folder\n' + folder)


def good():
    snaps = [1, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1]
    lines = ['R PHASE 1 uw-install', 'R EXIT install 0', 'R EXIT verifier-on 0', 'R PHASE 2 uw-xdomain',
             'R EXIT netaddr 0', 'R EXIT netfw 0', 'R EXIT netup 0', 'R WANT xd-up']
    lines += ['R SNAP %d ping=%d adapter=1 rdcucm=1' % (i + 1, p) for i, p in enumerate(snaps)]
    lines += ['R EXIT uninstall 3', 'R RESTART', 'R PHASE 3 uw-afterrestart', 'R END']
    logs = {
        'ver': 'Microsoft Windows [Version 10.0.19045.1]\narch AMD64\n',
        'out-list-whole': ('Experimental support for Thunderbolt / USB4\n'
                           '  Thunderbolt / USB4 controller found: Base System\n  Device.\n'),
        'tb-boot': tb(NHI_OK, SVC_RUN, 'rdcucm.sys\nrdcunet6.sys\n'),
        'hashes': '--- rdcucm.sys\nSHA256 hash of file x:\n%s\nCertUtil: -hashfile command completed successfully.\n'
                  '--- rdcunet6.sys\nSHA256 hash of file y:\n%s\n' % (' '.join(CM[i:i + 2] for i in range(0, 64, 2)), NET),
        'tree-before': TREE,
        'tree-boot': TREE,
        'tree-afterrestart': TREE,
        'verifier-query': '[X] 0x00000001 Special pool.\n  Driver Verification List\n    MODULE: rdcucm.sys (load: 1 / unload: 0)\n',
        'verifier-query-end': '[X] 0x00000001 Special pool.\n  Driver Verification List\n    MODULE: rdcucm.sys (load: 1 / unload: 0)\n    MODULE: rdcunet6.sys (load: 1 / unload: 0)\n',
        'events-phase2': '--- bugcheck 1001\n--- kernel-power 41\n--- dumps\nFile Not Found\n',
        'events-phase3': '--- bugcheck 1001\n--- kernel-power 41\n--- dumps\nFile Not Found\n',
        'tb-afterrestart': (SVC_GONE % ('rdcucm', 'rdcucm') + SVC_GONE % ('rdcunet', 'rdcunet') +
                            SVC_GONE % ('rdcuxhci', 'rdcuxhci') +
                            '--- nhi\ndevice PCI\\VEN_8086&DEV_15BF\\X\n  status = 01806400, problem = 28 (not started)\n'
                            '--- drivers\nFile Not Found\n--- store rdcunet\nFile Not Found\n'
                            '--- store rdcucm\nFile Not Found\n--- install folder\nFile Not Found\n'
                            '--- install folder exists\nABSENT\n'),
    }
    host = {'pkg': {'rdcucm.sys': CM, 'rdcunet6.sys': NET},
            'cycles': [{'unplug': True, 'replug': True, 'far_ping': True}] * 2,
            'baseline': {'far_ping': True, 'login': True}, 'far': {'netdev': True}, 'bugcheck_host': False, 'guest': '10'}
    return lines, logs, host


def rows(lines, logs, host, verify=True):
    return dict((c[0], c[1]) for c in E.checks(lines, logs, host, verify))


class Judge(unittest.TestCase):
    def test_row_names_are_unique(self):
        names = [c[0] for c in E.checks(*good(), True)]
        self.assertEqual(len(names), len(set(names)))

    def test_every_log_the_judge_reads_is_needed(self):
        for name in ('tb-boot', 'tree-boot', 'tree-before', 'out-list-whole', 'ver', 'verifier-query',
                     'verifier-query-end', 'events-phase2', 'events-phase3', 'tb-afterrestart', 'hashes',
                     'tree-afterrestart'):
            lines, logs, host = good()
            logs.pop(name)
            self.assertNotEqual(E.verdict(E.checks(lines, logs, host, True))[0], 'PASS', name)

    def test_no_phase_two_is_not_a_clean_host(self):
        self.assert_leaves('c-no-bugcheck-host', lambda l, g, h: l.__setitem__(
            l.index('R PHASE 2 uw-xdomain'), 'R NOTE x'), want=None)

    def test_pass(self):
        cs = E.checks(*good(), True)
        self.assertEqual(E.verdict(cs), ('PASS', []), [c for c in cs if c[1] is not True])

    def assert_leaves(self, row, mutate, verify=True, want=False):
        lines, logs, host = good()
        mutate(lines, logs, host)
        got = rows(lines, logs, host, verify)
        self.assertIs(got[row], want, (row, got[row]))
        self.assertNotEqual(E.verdict(E.checks(lines, logs, host, verify))[0], 'PASS')

    def test_install_exit(self):
        self.assert_leaves('a-install-exit', lambda l, g, h: l.__setitem__(1, 'R EXIT install 1'))

    def test_no_controller_in_list(self):
        self.assert_leaves('a-list-controller', lambda l, g, h: g.__setitem__(
            'out-list-whole', 'No Thunderbolt / USB4 controller run by this package was found.\n'))

    def test_nhi_problem(self):
        self.assert_leaves('a-nhi-bound', lambda l, g, h: g.__setitem__(
            'tb-boot', g['tb-boot'].replace('problem = 0 (started)', 'problem = 10 (not started)')))

    def test_nhi_other_service(self):
        self.assert_leaves('a-nhi-bound', lambda l, g, h: g.__setitem__(
            'tb-boot', g['tb-boot'].replace('"rdcucm"', '"pci"')))

    def test_service_stopped(self):
        self.assert_leaves('a-rdcucm-running', lambda l, g, h: g.__setitem__(
            'tb-boot', g['tb-boot'].replace('state 4', 'state 1')))

    def test_xhci_installed(self):
        self.assert_leaves('a-xhci-box-unticked', lambda l, g, h: g.__setitem__(
            'tb-boot', g['tb-boot'].replace(SVC_GONE % ('rdcuxhci', 'rdcuxhci'),
                                            '--- svc rdcuxhci\nservice rdcuxhci: state 4 (1 stopped, 4 running)\n')))

    def test_wrong_image(self):
        self.assert_leaves('a-image-hash-rdcucm.sys', lambda l, g, h: h['pkg'].__setitem__('rdcucm.sys', 'c' * 64))

    def test_hash_unread(self):
        self.assert_leaves('a-image-hash-rdcunet6.sys', lambda l, g, h: g.pop('hashes'), want=None)

    def test_new_problem(self):
        self.assert_leaves('a-no-new-problems', lambda l, g, h: g.__setitem__(
            'tree-boot', TREE + '1 | status=0 | problem=31 | PCI\\VEN_8086&DEV_15C0\\Y | port\n'))

    def test_login_missing(self):
        self.assert_leaves('b-xdomain-login', lambda l, g, h: h['baseline'].__setitem__('login', False))

    def test_login_unread(self):
        self.assert_leaves('b-xdomain-login', lambda l, g, h: h['baseline'].__setitem__('login', None), want=None)

    def test_far_ping(self):
        self.assert_leaves('b-far-ping', lambda l, g, h: h['baseline'].__setitem__('far_ping', False))

    def test_guest_never_pings(self):
        def m(lines, logs, host):
            lines[:] = [l.replace('ping=1', 'ping=0') for l in lines]
        self.assert_leaves('b-guest-ping', m)

    def test_one_cycle_only(self):
        self.assert_leaves('c-cycles', lambda l, g, h: h['cycles'].pop())

    def test_no_second_down_run(self):
        def m(lines, logs, host):
            lines[:] = [l.replace('R SNAP 8 ping=0', 'R SNAP 8 ping=1').replace('R SNAP 9 ping=0', 'R SNAP 9 ping=1')
                        for l in lines]
        self.assert_leaves('c-down-up-twice', m)

    def test_not_back_at_end(self):
        def m(lines, logs, host):
            i = max(k for k, l in enumerate(lines) if l.startswith('R SNAP'))
            lines[i] = 'R SNAP 11 ping=0 adapter=1 rdcucm=1'
        self.assert_leaves('c-back-after', m)

    def test_far_ping_after_replug(self):
        def m(lines, logs, host):
            host['cycles'] = [dict(c) for c in host['cycles']]
            host['cycles'][1]['far_ping'] = False
        self.assert_leaves('c-far-ping-after', m)

    def test_cm_stopped_in_a_snap(self):
        def m(lines, logs, host):
            lines[8] = lines[8].replace('rdcucm=1', 'rdcucm=0')
        self.assert_leaves('c-cm-running', m)

    def test_bugcheck_event(self):
        self.assert_leaves('c-no-bugcheck', lambda l, g, h: g.__setitem__(
            'events-phase2', '--- bugcheck 1001\nEvent ID: 1001\n--- dumps\nMEMORY.DMP\n'))

    def test_dump_file(self):
        self.assert_leaves('c-no-bugcheck', lambda l, g, h: g.__setitem__(
            'events-phase3', '--- bugcheck 1001\n--- dumps\nMEMORY.DMP\n'))

    def test_events_unread(self):
        self.assert_leaves('c-no-bugcheck', lambda l, g, h: g.pop('events-phase3'), want=None)

    def test_host_crash(self):
        self.assert_leaves('c-no-bugcheck-host', lambda l, g, h: h.__setitem__('bugcheck_host', True))

    def test_verifier_not_listing_driver(self):
        self.assert_leaves('c-verifier', lambda l, g, h: g.__setitem__('verifier-query-end', 'No drivers are verified.\n'))

    def test_verifier_second_driver_missing(self):
        self.assert_leaves('c-verifier', lambda l, g, h: g.__setitem__('verifier-query-end', '[X] 0x00000001 Special pool.\nMODULE: rdcucm.sys (load: 1)\n'))

    def test_verifier_enable_failed(self):
        self.assert_leaves('c-verifier', lambda l, g, h: l.__setitem__(l.index('R EXIT verifier-on 0'), 'R EXIT verifier-on 1'))

    def test_verifier_restart_needed_exit_is_accepted(self):
        lines, logs, host = good()
        lines[lines.index('R EXIT verifier-on 0')] = 'R EXIT verifier-on 2'
        self.assertIs(rows(lines, logs, host)['c-verifier'], True)

    def test_verifier_81_format(self):
        lines, logs, host = good()
        logs['verifier-query'] = 'Flags: 0x000209BB\nVerified drivers:\nName: rdcucm.sys, loads: 1, unloads: 0\n'
        logs['verifier-query-end'] = logs['verifier-query'] + 'Name: rdcunet6.sys, loads: 1, unloads: 0\n'
        self.assertIs(rows(lines, logs, host)['c-verifier'], True)
        logs['verifier-query-end'] = logs['verifier-query-end'].replace('0x000209BB', '0x000209BA')
        self.assertIs(rows(lines, logs, host)['c-verifier'], False)

    def test_verifier_one_query_empty(self):
        self.assert_leaves('c-verifier', lambda l, g, h: g.__setitem__('verifier-query', 'No drivers are verified.\n'))

    def test_duplicate_snap_numbers(self):
        def m(lines, logs, host):
            lines[:] = [l.replace('R SNAP 9 ', 'R SNAP 8 ') for l in lines]
        self.assert_leaves('c-down-up-twice', m)

    def test_netfw_failed(self):
        self.assert_leaves('b-netup', lambda l, g, h: l.__setitem__(l.index('R EXIT netfw 0'), 'R EXIT netfw 1'))

    def test_os_is_not_the_requested_one(self):
        self.assert_leaves('system', lambda l, g, h: h.__setitem__('guest', '81'))

    def test_bugcheck_query_denied(self):
        self.assert_leaves('c-no-bugcheck', lambda l, g, h: g.__setitem__(
            'events-phase2', '--- bugcheck 1001\nError: Access is denied.\n--- dumps\nFile Not Found\n'), want=None)

    def test_dump_listed_beside_not_found(self):
        self.assert_leaves('c-no-bugcheck', lambda l, g, h: g.__setitem__(
            'events-phase2', '--- bugcheck 1001\n--- dumps\nFile Not Found\nMEMORY.DMP\n'))

    def test_store_listed_beside_not_found(self):
        self.assert_leaves('d-store-gone', lambda l, g, h: g.__setitem__(
            'tb-afterrestart', g['tb-afterrestart'].replace('--- store rdcunet\nFile Not Found',
                                                            '--- store rdcunet\nFile Not Found\nC:\\x\\rdcunet.inf')))

    def test_store_section_missing(self):
        self.assert_leaves('d-store-gone', lambda l, g, h: g.__setitem__(
            'tb-afterrestart', g['tb-afterrestart'].replace('--- store rdcucm\nFile Not Found\n', '')), want=None)

    def test_nhi_other_device_block(self):
        self.assert_leaves('a-nhi-bound', lambda l, g, h: g.__setitem__(
            'tb-boot', g['tb-boot'].replace('device PCI\\VEN_8086&DEV_15BF', 'device PCI\\VEN_8086&DEV_15C0')), want=None)

    def test_end_already_is_not_end(self):
        self.assert_leaves('end', lambda l, g, h: l.__setitem__(l.index('R END'), 'R END already'))

    def test_verifier_row_absent_without_flag(self):
        lines, logs, host = good()
        self.assertNotIn('c-verifier', rows(lines, logs, host, verify=False))

    def test_uninstall_exit(self):
        self.assert_leaves('d-uninstall-exit', lambda l, g, h: l.__setitem__(l.index('R EXIT uninstall 3'),
                                                                              'R EXIT uninstall 2'))

    def test_service_left(self):
        self.assert_leaves('d-services-gone', lambda l, g, h: g.__setitem__(
            'tb-afterrestart', g['tb-afterrestart'].replace(SVC_GONE % ('rdcucm', 'rdcucm'), SVC_RUN)))

    def test_driver_file_left(self):
        self.assert_leaves('d-drivers-gone', lambda l, g, h: g.__setitem__(
            'tb-afterrestart', g['tb-afterrestart'].replace('--- drivers\nFile Not Found', '--- drivers\nrdcucm.sys')))

    def test_store_left(self):
        self.assert_leaves('d-store-gone', lambda l, g, h: g.__setitem__(
            'tb-afterrestart', g['tb-afterrestart'].replace('--- store rdcunet\nFile Not Found',
                                                            '--- store rdcunet\nC:\\Windows\\rdcunet.inf_amd64')))

    def test_install_folder_left(self):
        self.assert_leaves('d-install-folder-gone', lambda l, g, h: g.__setitem__(
            'tb-afterrestart', g['tb-afterrestart'].replace('--- install folder exists\nABSENT',
                                                            '--- install folder exists\nEXISTS')))

    def test_nhi_still_rdcucm(self):
        self.assert_leaves('d-nhi-unbound', lambda l, g, h: g.__setitem__(
            'tb-afterrestart', g['tb-afterrestart'].replace('problem = 28 (not started)',
                                                            'problem = 0 (started)\n  service = "rdcucm"')))

    def test_phase3_unread(self):
        self.assert_leaves('d-after-restart', lambda l, g, h: g.pop('tb-afterrestart'), want=None)

    def test_no_end(self):
        self.assert_leaves('end', lambda l, g, h: l.remove('R END'))

    def test_wrong_system(self):
        self.assert_leaves('system', lambda l, g, h: g.__setitem__(
            'ver', 'Microsoft Windows [Version 6.1.7601]\narch AMD64\n'))

    def test_x86_system(self):
        self.assert_leaves('system', lambda l, g, h: g.__setitem__(
            'ver', 'Microsoft Windows [Version 10.0.19045.1]\narch x86\n'))

    def test_episodes(self):
        self.assertEqual(E.episodes([1, 1, 0, 1]), [(1, 0, 1), (0, 2, 2), (1, 3, 3)])


class Rejudge(unittest.TestCase):
    def test_rejudge_reads_result_and_logs(self):
        import json
        import tempfile
        lines, logs, host = good()
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        d = td.name
        os.makedirs(os.path.join(d, 'logs'))
        for k, v in logs.items():
            with open(os.path.join(d, 'logs', k + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        rec = {'logs': sorted(logs), 'package_images': host['pkg'], 'cycles': host['cycles'],
               'baseline': host['baseline'], 'far': host['far'], 'lines': lines, 'verify': True, 'guest': '10'}
        path = os.path.join(d, 'result.json')
        with open(path, 'w') as f:
            json.dump(rec, f)
        cs, (v, bad) = E.rejudge(path)
        self.assertEqual((v, bad), ('PASS', []))
        rec['lines'] = [l for l in lines if l != 'R END']
        with open(path, 'w') as f:
            json.dump(rec, f)
        self.assertEqual(E.rejudge(path)[1][0], 'FAIL')


class Plan(unittest.TestCase):
    ARGS = ['--base', 'b', '--qemu', 'q', '--bios', 'x', '--package-zip', 'z', '--package-sha', 's', '--bin', 'b',
            '--alpine-iso', 'i', '--alpine-kernel', 'k', '--alpine-initrd', 'n', '--work', 'w', '--port', '47500']

    def test_profiles(self):
        self.assertEqual(R.parse(['--guest', '81'] + self.ARGS).guest, '8164')
        self.assertEqual(R.parse(['--guest', '10'] + self.ARGS).guest, '1064')

    def test_ports_distinct(self):
        a = R.parse(['--guest', '10'] + self.ARGS)
        ports = {a.port, a.port + 1, a.cable_port, a.far_qmp, a.far_base + 2}
        self.assertEqual(len(ports), 5)
        self.assertTrue(all(a.port <= p < a.port + 20 for p in ports))

    def test_near_is_q35_with_nhi_and_cable(self):
        a = R.parse(['--guest', '10'] + self.ARGS)
        text = ' '.join(R.near_devices(a))
        self.assertIn('usb4-host,id=u4', text)
        self.assertIn('reconnect-ms=1000', text)
        self.assertIn('usb4-xdomain,id=xd0', text)
        self.assertEqual(R.run_rdcu.PROFILES['1064']['board'], 'q35')
        self.assertEqual(R.run_rdcu.PROFILES['8164']['board'], 'q35')

    def test_far_is_the_cable_server(self):
        a = R.parse(['--guest', '81'] + self.ARGS)
        text = ' '.join(R.far_args(a))
        self.assertIn('server=on,wait=off', text)
        self.assertIn('port=%d' % a.cable_port, text)
        self.assertIn('tcp:127.0.0.1:%d' % (a.far_base + 2), text)

    def test_leg_script_has_every_marker_the_judge_reads(self):
        with open(os.path.join(HERE, 'guest', 'UWLEG.CMD')) as f:
            text = f.read()
        for marker in ('R EXIT %1 %ERRORLEVEL%', 'R EXIT netup', 'R EXIT netaddr', 'R WANT xd-up', 'R SNAP %N%',
                       'hashes', 'events-%1', 'tb-%1', 'tree-afterrestart', 'R END', 'R RESTART', 'verifier-query-end',
                       'out-list-%1', 'call :list whole'):
            self.assertIn(marker, text)
        for call in ('call :inst install', 'call :inst uninstall'):
            self.assertIn(call, text)
        self.assertNotIn('/xhci', text.replace('no /xhci', ''))

    def test_package_hash_pin_is_checked(self):
        import tempfile
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        d = td.name
        z = os.path.join(d, 'x.zip')
        import zipfile
        with zipfile.ZipFile(z, 'w') as f:
            f.writestr('nt-x64/rdcutest.cer', 'c')
        with self.assertRaises(SystemExit):
            R.unpack_package(z, '0' * 64, os.path.join(d, 'out'))


if __name__ == '__main__':
    unittest.main()
