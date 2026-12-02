"""Host selftests for the XDomain log evaluator."""
import unittest

from xd_eval import CONNECTED, DISCONNECTED, FAIL, NEAR_UUID, NOT_READ, PASS, RIG
from xd_eval import evaluate, evaluate_logs


DROP = (
    'usb4_icm_event ICM port 1: XDomain connected sent\n'
    'usb4_fault_fire reply fault rule 0 fired: pdf 10 len 64 acts=drop vm_ns=100\n'
)
TRACE = 'usb4_icm_event ICM port 1: XDomain disconnected sent\n' + DROP
GUEST_DOWN = 'cm.xdp.disconnected=01000001\n'
V1_DEBUG = (GUEST_DOWN +
    'cm.icm.xd.nopeer.route=00000001\r\n'
    'cm.icm.xd.nopeer.type=00020100\r\n'
    'cm.icm.xd.nopeer.ask=00000001\r\n'
    'cm.xdp.connected=00000001\r\n'
)
V2_DEBUG = (GUEST_DOWN +
    '[2.125] cm.icm.xd.nopeer.ask=00000001\n'
    '[3] cm.icm.xd.nopeer.ask=00000002\n'
    '[12.125] cm.icm.xd.nopeer.ask=00000001\n'
    'cm.xdp.adopt=00000001\n'
    'cm.icm.xd.unannounced=00000001\n'
)


class RediscoveryTest(unittest.TestCase):
    def assert_verdict(self, expected, reason_text, case, debug, trace=TRACE, **evidence):
        verdict, reason = evaluate_logs(case, debug, trace, **evidence)
        self.assertEqual(verdict, expected, reason)
        self.assertIn(reason_text, reason)

    def v2(self, expected, reason_text, debug=V2_DEBUG, trace=TRACE, complete=True):
        self.assert_verdict(expected, reason_text, 'rediscover-v2', debug, trace,
                            window_complete=complete)

    def test_v1_ordered_rediscovery_and_bidirectional_pings(self):
        self.assert_verdict(PASS, 'both pings', 'rediscover-v1', V1_DEBUG, traffic=True)
        self.assert_verdict(FAIL, 'ping failed', 'rediscover-v1', V1_DEBUG, traffic=False)
        self.assert_verdict(NOT_READ, 'ping result missing', 'rediscover-v1', V1_DEBUG)
        out_of_order = GUEST_DOWN + '\n'.join(reversed(V1_DEBUG.splitlines()[1:]))
        self.assert_verdict(FAIL, 'ordered', 'rediscover-v1', out_of_order, traffic=True)
        self.assert_verdict(NOT_READ, 'one dropped announcement', 'rediscover-v1',
                            V1_DEBUG, TRACE + DROP, traffic=True)

    def test_v2_bounded_per_route_at_exact_limit(self):
        extra = ''.join('[%d.125] cm.icm.xd.nopeer.ask=00000001\n' % stamp
                        for stamp in range(22, 53, 10))
        self.v2(PASS, 'bounded per-route', V2_DEBUG + extra, TRACE + DROP)
        self.v2(PASS, 'remembered-peer', V2_DEBUG.replace('cm.icm.xd.unannounced',
                                                        'cm.net.unannounced'))
        self.v2(FAIL, '7 times', (V2_DEBUG + extra +
                                 '[62.125] cm.icm.xd.nopeer.ask=00000001\n'))

    def test_v2_ask_spacing_and_missing_timestamps(self):
        self.v2(FAIL, 'minimum 10', V2_DEBUG.replace('[12.125]', '[12.124]'))
        self.v2(NOT_READ, 'ask timestamps', V2_DEBUG.replace('[12.125] ', ''))
        self.v2(NOT_READ, 'ask timestamps', V2_DEBUG.replace('[12.125]', '[1]'))
        self.v2(NOT_READ, 'observation window', complete=False)

    def test_v2_needs_adoption_and_unannounced_diagnostic(self):
        self.v2(FAIL, 'cm.xdp.adopt', V2_DEBUG.replace('cm.xdp.adopt=', 'cm.xdp.adopts='))
        self.v2(FAIL, 'unannounced diagnostic', V2_DEBUG.split('cm.icm.xd.unannounced')[0])

    def test_v2_fails_on_network_up_or_approval(self):
        self.v2(FAIL, 'without an announcement', V2_DEBUG + 'cm.net.up=00000001\n')
        self.v2(FAIL, 'without an announcement', trace=TRACE +
                'usb4_icm_command ICM command 0x10 flags 0x0\n')
        self.v2(FAIL, 'without an announcement', trace=TRACE +
                'usb4_icm_event ICM port 1: XDomain approve: paths up\n')

    def test_v2_incomplete_or_contaminated_capture(self):
        self.v2(NOT_READ, 'disconnect', trace=DROP)
        self.v2(NOT_READ, 'unexpected fault', trace=TRACE.replace('acts=drop', 'acts=delay'))
        self.v2(NOT_READ, 'without a matching drop', trace=TRACE + DROP.splitlines()[0])
        self.v2(NOT_READ, 'dropped or truncated', 'flush.dropped=00000001\n' + V2_DEBUG)
        other = DROP.replace('rule 0', 'rule 1')
        self.v2(NOT_READ, 'unexpected fault', trace=TRACE + other)

    def test_rediscovery_scores_only_after_guest_disconnect(self):
        self.assert_verdict(FAIL, 'ordered', 'rediscover-v1',
                            V1_DEBUG[len(GUEST_DOWN):] + GUEST_DOWN, traffic=True)
        self.v2(PASS, 'remembered-peer', 'cm.net.up=00000001\n' + V2_DEBUG)
        self.v2(NOT_READ, 'decoded guest disconnect', V2_DEBUG[len(GUEST_DOWN):])
        self.v2(NOT_READ, 'decoded guest disconnect', GUEST_DOWN + V2_DEBUG)


def debug_records(**records):
    return [(None, name.replace('_', '.') + '=%08x' % value)
            for name, value in records.items()]


def fault(rule, action, length=72):
    return ('usb4_fault_fire reply fault rule %d fired: pdf 7 len %d '
            'acts=%s vm_ns=100\n' % (rule, length, action))


def login_request(command_id, command=0):
    length = 96 if command == 0 else 76
    suffix = ' 00000001 00000008 00000000 00000000 00000000' if command == 0 else ''
    return (
        f'usb4_ctl_tx CM->fabric xdomain-req pdf 6 route 0x0000000000000001 len {length}: '
        '00000000 00000001 00000014 9e588f79 478a1636 6456c697 ddc820a9 '
        '44332211 88776655 ccbbaa99 00ffeedd 46f4dca2 78a4b080 ffffffff ffffffff '
        f'{command:08x} {command_id:08x}{suffix} 00000000\n'
    )


def login_poke(command_id):
    return fault(0, f'poke=16:{command_id:#x}', length=104)


def mailbox(command, stage, ok=1):
    return 'usb4_icm_mailbox ICM mailbox command 0x%x data 0x%08x ok %d\n' % (command, stage, ok)


class XDomainTest(unittest.TestCase):
    def setUp(self):
        self.evidence = dict(prepared=True, armed=True, debug=[],
                             end_debug=debug_records(flush_dropped=0, flush_truncated=0),
                             baseline=dict(traffic=True, connected=True, fires=[]),
                             replug=True, traffic=True, dmesg='', trace=TRACE)

    def assert_verdict(self, case, expected, reason_text, **evidence):
        verdict, reason = evaluate(case, dict(self.evidence, **evidence))
        self.assertEqual(verdict, expected, reason)
        self.assertIn(reason_text, reason)

    def test_rediscovery_uses_exact_guest_clock_spacing(self):
        ask = 'cm.icm.xd.nopeer.ask=00000001'
        debug = [(2125, GUEST_DOWN.strip()), (2125, ask), (12125, ask),
                 (12125, 'cm.xdp.adopt=00000001'),
                 (12125, 'cm.icm.xd.unannounced=00000001')]
        self.assert_verdict('rediscover-v2', PASS, 'bounded per-route',
                            debug=debug, debug_clock='guest-ms', window_complete=True)
        receipt_debug = [(ms / 1000, line) for ms, line in debug]
        self.assert_verdict('rediscover-v2', RIG, 'ask timestamps',
                            debug=receipt_debug, window_complete=True)
        debug[2] = (12124, ask)
        self.assert_verdict('rediscover-v2', FAIL, 'minimum 10',
                            debug=debug, debug_clock='guest-ms', window_complete=True)
        receipt_debug[2] = (12.124, ask)
        self.assert_verdict('rediscover-v2', RIG, 'ask timestamps',
                            debug=receipt_debug, window_complete=True)

    def test_incomplete_evidence_is_rig(self):
        for key in ('debug', 'end_debug', 'trace', 'prepared', 'armed'):
            with self.subTest(key=key):
                evidence = dict(self.evidence)
                del evidence[key]
                self.assertEqual(evaluate('rediscover-v2', evidence)[0], RIG)
        self.assertEqual(evaluate('teardown', {'error': ''})[0], RIG)

    def test_cached_uuid_requires_both_guest_records_and_linux_uuid(self):
        case = 'uuid-cached'
        request = debug_records(cm_icm_xd_nopeer_type=0x020100)
        debug = request + debug_records(cm_icm_xd_nopeer_uuid=1)
        linux = 'thunderbolt 0-1: remote UUID: ' + NEAR_UUID.upper() + '\n'
        self.assert_verdict(case, PASS, 'matching Linux', debug=debug, dmesg=linux)
        self.assert_verdict(case, FAIL, 'cached UUID reply', debug=request, dmesg=linux)
        self.assert_verdict(case, FAIL, 'matching Linux', debug=debug, dmesg='')
        self.assert_verdict(case, FAIL, 'matching Linux', debug=debug,
                            dmesg=linux.replace('11223344', 'deadbeef'))
        self.assert_verdict(case, RIG, 'decoded UUID Request', debug=debug[1:], dmesg=linux)
        self.assert_verdict(case, RIG, 'clean baseline', debug=debug, dmesg=linux, baseline={})
        self.assert_verdict(case, RIG, 'announcement', debug=debug, dmesg=linux,
                            trace=DROP + DISCONNECTED)
        self.assert_verdict(case, RIG, 'announcement', debug=debug, dmesg=linux,
                            trace=TRACE + CONNECTED)

    def test_cold_uuid_requires_zero_replies(self):
        case = 'uuid-cold'
        self.evidence.update(trace=DROP, baseline={},
                             debug=debug_records(cm_icm_xd_nopeer_type=0x020c00))
        end = self.evidence['end_debug']
        zero = end + debug_records(cm_icm_xd_nopeer_uuids=0)
        self.assert_verdict(case, PASS, 'zero UUID replies', end_debug=zero)
        self.assert_verdict(case, FAIL, 'no cached domain', end_debug=zero,
                            debug=self.evidence['debug'] + debug_records(cm_icm_xd_nopeer_uuid=1))
        self.assert_verdict(case, FAIL, 'Linux reported a remote UUID', end_debug=zero,
                            dmesg='remote UUID: ' + NEAR_UUID)
        self.assert_verdict(case, FAIL, 'is nonzero',
                            end_debug=end + debug_records(cm_icm_xd_nopeer_uuids=1))
        # No record, so no counter dump: the absent first-reply log with a complete console is zero replies.
        self.assert_verdict(case, PASS, 'no UUID reply logged', window_complete=True)
        self.assert_verdict(case, RIG, 'observation window is incomplete', window_complete=False)
        self.assert_verdict(case, FAIL, 'during cleanup', window_complete=False,
                            end_debug=self.evidence['end_debug'] + debug_records(cm_icm_xd_nopeer_uuid=1))
        self.assert_verdict(case, RIG, 'flush', end_debug=debug_records(flush_dropped=1, flush_truncated=0))
        self.assert_verdict(case, RIG, 'flush', end_debug=[])
        self.assert_verdict(case, RIG, 'decoded UUID Request', end_debug=zero, debug=[])

    def teardown_evidence(self, before):
        self.evidence.update(trace=DISCONNECTED + '\n' + before + CONNECTED + '\n',
                             debug=debug_records(cm_net_teardown_gone=1, cm_net_up=1),
                             down_ctl=[41, 41], down_control_tx=False)

    def test_teardown_requires_fresh_login_and_no_unplugged_control(self):
        case = 'teardown'
        self.teardown_evidence(mailbox(0x10, 1) + mailbox(0x10, 2))
        self.assert_verdict(case, PASS, 'new login and both pings')
        self.assert_verdict(case, FAIL, 'teardown.gone', debug=debug_records(cm_net_up=1))
        self.assert_verdict(case, FAIL, 'new login', debug=debug_records(cm_net_teardown_gone=1))
        self.assert_verdict(case, FAIL, 'ping failed', traffic=False)
        self.assert_verdict(case, FAIL, 'control transmitted', down_ctl=[41, 42])
        self.assert_verdict(case, FAIL, 'control transmitted', down_control_tx=True)
        self.assert_verdict(case, RIG, 'missing ctl-out', down_ctl=[41, None])
        self.assert_verdict(case, RIG, 'missing ctl-out', down_ctl=None)
        self.assert_verdict(case, RIG, 'missing unplugged control', down_control_tx=None)
        evidence = dict(self.evidence)
        del evidence['down_control_tx']
        self.assertEqual(evaluate(case, evidence)[0], RIG)
        self.assert_verdict(case, FAIL, 'new login', debug=debug_records(
            cm_net_up=1, cm_net_teardown_gone=1))
        self.assert_verdict(case, RIG, 'ping result missing', traffic=None)
        self.assert_verdict(case, RIG, 'readback unverified', armed=False)

    def test_teardown_requires_ordered_successful_mailbox_on_same_port(self):
        case = 'teardown'
        first = mailbox(0x11, 1)
        second = mailbox(0x11, 2)
        self.teardown_evidence(first + second)
        self.assert_verdict(case, PASS, 'ordered mailbox')
        for before in (second + first, first + mailbox(0x10, 2),
                       first + mailbox(0x11, 2, ok=0), first + CONNECTED + '\n' + second):
            with self.subTest(before=before):
                self.teardown_evidence(before)
                self.assert_verdict(case, FAIL, 'mailbox data 1 then 2')
        self.teardown_evidence(first + second)
        self.assert_verdict(case, FAIL, 'before reannouncement', trace=DISCONNECTED + '\n' + first + second)
        self.assert_verdict(case, FAIL, 'mailbox data 1 then 2',
                            trace=first + second + DISCONNECTED + '\n' + CONNECTED)

    def test_drops_require_bounded_diagnostics_and_all_faults_counted(self):
        case = 'drops'
        pokes = fault(0, 'poke=1:0x2') + fault(1, 'poke=3:0x0')
        truncation = fault(2, 'trunc=16')
        drops = debug_records(cm_xdp_drop=1) * 16
        diagnostics = debug_records(cm_icm_xd_nopeer_route=0x07000002)
        end = self.evidence['end_debug']
        self.evidence.update(trace=pokes + truncation * 20, debug=drops + diagnostics,
                             end_debug=end + debug_records(cm_xdp_n_malformed=0x02000014))
        self.assert_verdict(case, PASS, 'truncations counted')
        self.assert_verdict(case, FAIL, 'silent drop', debug=diagnostics)
        self.assert_verdict(case, FAIL, '16-line cap', debug=drops + diagnostics + drops[:1])
        self.assert_verdict(case, FAIL, 'missing ICM no-peer diagnostic', debug=drops)
        self.assert_verdict(case, FAIL, 'all truncations', trace=pokes + truncation * 21)
        self.assert_verdict(case, RIG, 'twenty aligned truncations', trace=pokes + truncation * 19)
        self.assert_verdict(case, RIG, 'twenty aligned truncations',
                            trace=pokes + fault(2, 'trunc=13') * 20)
        self.assert_verdict(case, RIG, 'cm.xdp.n.malformed', end_debug=end)
        self.assert_verdict(case, RIG, 'flush loss',
                            end_debug=self.evidence['end_debug'] + debug_records(flush_dropped=1))

    def test_login_id_requires_injected_id_counter_network_up_and_both_pings(self):
        case = 'login-id'
        login_id = debug_records(cm_net_login_id=0x01bcdef1)
        up = debug_records(cm_net_up=1)
        end = self.evidence['end_debug']
        requests = login_request(1) + login_request(0x21)
        self.evidence.update(trace=requests + login_poke(0x7abcdef1), debug=login_id + up,
                             end_debug=end + debug_records(cm_net_n_loginid=0x01000001))
        self.assert_verdict(case, PASS, 'both pings')
        self.assert_verdict(case, FAIL, 'injected ID', debug=debug_records(cm_net_login_id=8) + up)
        self.assert_verdict(case, FAIL, 'usable login', debug=up + login_id)
        self.assert_verdict(case, FAIL, 'usable login', traffic=False)
        self.assert_verdict(case, FAIL, 'retry window',
                            debug=login_id + up + debug_records(cm_net_login_none=1))
        self.assert_verdict(case, FAIL, 'did not count',
                            end_debug=end + debug_records(cm_net_n_loginid=0x01000000))
        self.assert_verdict(case, RIG, 'cm.net.n.loginid', end_debug=end)
        self.assert_verdict(case, RIG, 'ping result missing', traffic=None)
        self.assert_verdict(case, RIG, 'was not served', trace=requests + fault(0, 'poke=15:0x8'))

    def test_login_id_rejects_in_range_pokes_before_scoring_driver_records(self):
        for ids, poked in (((1, 9, 0x21), 9), ((1, 0x21), 9),
                           ((1, 0x21), 1), ((1, 0x21), 0x21),
                           ((0xfffffffe, 2), 0)):
            with self.subTest(ids=ids, poked=poked):
                requests = ''.join(login_request(command_id) for command_id in ids)
                reason = f'poked ID {poked:#x} is within near Login retry range {ids[0]:#x}..{ids[-1]:#x}'
                self.assert_verdict('login-id', RIG, reason, trace=requests + login_poke(poked))

    def test_login_id_needs_near_requests_in_the_current_sequence_before_the_poke(self):
        poke = login_poke(0x7abcdef1)
        request = login_request(1)
        for trace in (poke + request, request + DISCONNECTED + '\n' + poke,
                      request + login_request(2, command=2) + poke,
                      request.replace('9e588f79', '0ed738b6') + poke,
                      request.replace('usb4_ctl_tx CM->fabric', 'usb4_ctl_rx fabric->CM') + poke):
            with self.subTest(trace=trace):
                self.assert_verdict('login-id', RIG, 'no Login Request IDs', trace=trace)

        # The full operand is foreign even when its logged low 24 bits are in range.
        trace = login_request(1) + CONNECTED + '\n' + login_request(8) + login_poke(0x01000009)
        self.assert_verdict('login-id', PASS, 'both pings', trace=trace,
                            debug=debug_records(cm_net_login_id=0x01000009, cm_net_up=1),
                            end_debug=self.evidence['end_debug'] +
                            debug_records(cm_net_n_loginid=0x01000001))


if __name__ == '__main__':
    unittest.main()
