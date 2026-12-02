"""Collect phase-scoped evidence from a local WHPX XDomain pair."""
from contextlib import ExitStack
import json
import re
import time

import far_linux as far
import near_leg as near
import xd_eval as judge

CABLE_DOWN = re.compile(r'usb4_xd_link\b[^\n]*\bport 1 transport [01] open [01] cable 0\b')
# Both event names come from hw/usb4/trace-events in the QEMU model.
CTL_OUT = re.compile(r'usb4_xd_ctl\b.*control packet out port 1\b')
OBSERVE = {'drops': 180, 'rediscover-v2': 75}
UNPLUG_SECONDS = 5


def save(folder, name, text):
    (folder / name).write_text(text, encoding='utf-8')


class Pair:
    def __init__(self, a, folder, shell):
        self.folder = folder
        self.shell = shell
        self.layout = a.layout
        self.far_qmp = a.port + 1
        self.near_qmp = a.port + 3
        self.debug = folder / 'debugcon.log'
        self.ping_attempt = 0
        self.trace = folder / 'near-trace.log'

    def property(self, port, path, name):
        return near.qmp(port, 'qom-get', {'path': path, 'property': name})

    def set_property(self, port, path, name, value):
        near.qmp(port, 'qom-set', {'path': path, 'property': name, 'value': value})
        if self.property(port, path, name) != value:
            raise RuntimeError('QMP readback mismatch for ' + name)

    def far_inventory(self, name):
        status, output = self.shell.run(far.INVENTORY, 10)
        save(self.folder, name, f'Alpine inventory status {status}\n' + output)

    def load_far_network(self):
        awake, output = self.shell.run([far.KEEP_AWAKE], 10)
        save(self.folder, 'far-keepawake.log', f'Alpine keep-awake status {awake}\n' + output)
        if awake:
            raise RuntimeError('the far host could not be kept out of runtime suspend (far-keepawake.log)')
        status, output = self.shell.run(['modprobe -v thunderbolt_net'], 15)
        save(self.folder, 'far-modprobe.log', f'Alpine modprobe status {status}\n' + output)
        self.far_inventory('far-startup.log')
        if status:
            raise RuntimeError('Alpine thunderbolt_net did not load (far-modprobe.log)')

    def dmesg(self):
        status, output = self.shell.run(['dmesg -c'], 10)
        if status:
            raise RuntimeError('Alpine dmesg failed')
        return output

    def start_drop_stimulus(self):
        deadline = time.monotonic() + 60
        while time.monotonic() < deadline:
            status, output = self.shell.run(['( ' + far.NETDEV_UP + ' )'], 10)
            save(self.folder, 'drop-stimulus.log', f'Alpine status {status}\n' + output)
            if status == 0:
                return
            time.sleep(1)
        raise RuntimeError('Alpine Thunderbolt netdev did not come up for X28.1 (drop-stimulus.log)')

    def traffic(self, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            # A subshell keeps an absent or ambiguous netdev from exiting the serial shell.
            status, output = self.shell.run(['( ' + far.PING_PEER + ' )'], 10)
            with (self.folder / 'ping.log').open('a', encoding='utf-8') as log:
                self.ping_attempt += 1
                log.write(f'Attempt {self.ping_attempt}, Alpine status {status}\n')
                log.write(output.rstrip('\n') + '\n')
            # Windows must actually reply in both directions using the
            # isolated Thunderbolt adapter.
            if status == 0 and near.probe(self.near_qmp, self.folder, self.layout, 'ping'):
                return True
            time.sleep(1)
        return False

    def ready(self, process):
        near.provision(process, self.near_qmp, self.folder, self.layout)
        deadline = time.monotonic() + 180
        offset = 0
        cm_started = False
        while time.monotonic() < deadline and process.poll() is None:
            if not cm_started:
                chunk, offset = near.read_text(self.debug, offset)
                cm_started = bool(judge.values(near.debug_records(chunk), 'cm.start'))
            # Retry only after a response so a second command cannot land
            # in an unacknowledged Run dialog or console.
            if cm_started and near.probe(self.near_qmp, self.folder, self.layout, 'ready'):
                return
            time.sleep(1)
        raise RuntimeError('XP did not report CM startup and readiness')

    def cable(self, plugged):
        self.set_property(self.far_qmp, near.CABLE, 'plugged', plugged)
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            if self.property(self.near_qmp, near.CABLE, 'plugged') is plugged:
                return
            time.sleep(0.25)
        raise RuntimeError('near XDomain cable did not follow far readback')

    def replug(self, case, evidence):
        def count():
            stats = self.property(self.near_qmp, near.CABLE, 'stats')
            match = re.search(r'(?:^|;)ctl-out=(\d+)(?:;|$)', stats)
            if not match:
                raise RuntimeError('near XDomain stats lack ctl-out')
            return int(match[1])

        if case == 'teardown':
            _, before = near.read_text(self.trace, self.trace_start)
        self.cable(False)
        if case == 'teardown':
            evidence['down_ctl'] = [count()]
        time.sleep(UNPLUG_SECONDS)
        if case == 'teardown':
            evidence['down_ctl'].append(count())
            unplug_trace, _ = near.read_text(self.trace, before)
            # Use the cable trace transition to include control events
            # between physical unplug and the first QMP counter read.
            if down := CABLE_DOWN.search(unplug_trace):
                evidence['down_control_tx'] = bool(CTL_OUT.search(unplug_trace, down.end()))
        self.cable(True)
        evidence['replug'] = True

    def collect(self, case, process, properties, rule, reconnect, evidence):
        for name, expected in properties.items():
            if self.property(self.near_qmp, near.HOST, name) != expected:
                raise RuntimeError('wrong near firmware option ' + name)
        if reconnect:
            if self.property(self.near_qmp, near.HOST, 'x-reply-faults'):
                raise RuntimeError('near fault already armed before baseline')
        elif rule:
            self.set_property(self.near_qmp, near.HOST, 'x-reply-faults', rule)

        near.qmp(self.near_qmp, 'cont')
        self.ready(process)
        evidence['prepared'] = True
        self.debug_start = self.trace_start = 0
        if case == 'uuid-cold':
            # Linux's first UUID retry window must start after XP can receive.
            self.cable(True)
        if reconnect:
            traffic = self.traffic(60)
            baseline_trace, self.trace_start = near.read_text(self.trace)
            baseline_debug, self.debug_start = near.read_text(self.debug)
            debug = list(near.debug_records(baseline_debug))
            baseline = evidence['baseline'] = {
                'traffic': traffic,
                'connected': judge.CONNECTED in baseline_trace and
                             bool(judge.values(debug, 'cm.net.up')),
                'fires': judge.fires(baseline_trace),
                **judge.baseline_markers(debug, baseline_trace),
            }
            save(self.folder, 'baseline-debugcon.log', baseline_debug)
            save(self.folder, 'baseline-trace.log', baseline_trace)
            save(self.folder, 'baseline-dmesg.log', self.dmesg())
            self.far_inventory('baseline-far-net.log')
            if judge.backward_generation(baseline):
                return
            if not traffic or not baseline['connected'] or baseline['fires']:
                raise RuntimeError('clean XP and Alpine baseline was not established '
                                   '(baseline-far-net.log, ping.log)')
            if rule:
                self.set_property(self.near_qmp, near.HOST, 'x-reply-faults', rule)
            self.replug(case, evidence)
        evidence['armed'] = True

        if case == 'drops':
            # An interface left down neither sends Login retries nor answers Login.
            self.start_drop_stimulus()
        if case in ('rediscover-v1', 'teardown', 'login-id'):
            evidence['traffic'] = self.traffic(75)
        else:
            time.sleep(OBSERVE.get(case, 60))
        if process.poll() is not None:
            raise RuntimeError('XP exited during the scored observation')
        # Capture while the guests still own the link. The XP PnP stop below
        # can emit its own disconnect, flush and peer counter records.
        self.far_inventory('phase-far-net.log')
        evidence['dmesg'] = self.dmesg()
        if rule:
            evidence['fault_state'] = self.property(self.near_qmp, near.HOST, 'x-reply-fault-state')
        debug, debug_end = near.read_text(self.debug, self.debug_start)
        evidence['debug_clock'] = 'guest-ms'
        evidence['debug'] = list(near.debug_records(debug))
        evidence['trace'] = near.read_text(self.trace, self.trace_start)[0]
        save(self.folder, 'phase-debugcon.log', debug)
        save(self.folder, 'phase-trace.log', evidence['trace'])

        # Each fresh snapshot must record a successful stop in this run.
        # An already-disabled NHI cannot establish this counter harvest.
        if not near.probe(self.near_qmp, self.folder, self.layout, 'stop', timeout=60):
            raise RuntimeError('XP could not stop the Alpine Ridge NHI for counter harvest')
        near.run_guest(self.near_qmp, self.layout, 'shutdown -s -t 0')
        process.wait(timeout=90)
        end = near.read_text(self.debug, debug_end)[0]
        evidence['end_debug'] = list(near.debug_records(end))
        save(self.folder, 'cleanup-debugcon.log', end)
        if not judge.values(evidence['end_debug'], 'cm.stop'):
            raise RuntimeError('CM stop record missing from cleanup')
        evidence['window_complete'] = True


def run_case(a, folder, case, launch_args, properties, rule, reconnect):
    try:
        folder.mkdir(parents=True, exist_ok=False)
        verdict, reason = collect_case(a, folder, case, launch_args, properties, rule, reconnect)
    except (OSError, near.subprocess.TimeoutExpired) as exc:
        verdict, reason = judge.RIG, str(exc)
    if verdict not in judge.EXIT_STATUS:
        verdict, reason = judge.RIG, 'unexpected evaluator verdict ' + str(verdict)
    print(f'{case}: {verdict} - {reason}', flush=True)
    return judge.EXIT_STATUS[verdict]


def collect_case(a, folder, case, launch_args, properties, rule, reconnect):
    evidence = {'prepared': False, 'armed': False, 'debug': [], 'end_debug': [], 'trace': ''}
    with ExitStack() as resources:
        pair = xp = None
        try:
            near.stage_medium(a.near_package, folder, a.near_tool)
            alpine = far.start(launch_args(a, folder, case, True), folder / 'far-qemu.log')
            resources.callback(near.stop, alpine)
            connection = near.wait_ready(alpine, lambda: far.connect(a.port + 2), 30)
            resources.enter_context(connection)
            shell = far.SerialShell(connection)
            shell.login(150)
            pair = Pair(a, folder, shell)
            pair.load_far_network()
            xp = near.start(launch_args(a, folder, case, False), folder / 'near-qemu.log')
            resources.callback(near.stop, xp)
            near.wait_ready(xp, lambda: near.qmp(a.port + 3, 'query-status'), 30)
            pair.collect(case, xp, properties, rule, reconnect, evidence)
        except (OSError, RuntimeError, EOFError, KeyError, ValueError,
                near.q.QmpError, near.subprocess.TimeoutExpired) as exc:
            evidence['error'] = str(exc)
            if xp is not None and xp.poll() is None:
                near.save_screen(a.port + 3, folder)
            if pair is not None and 'dmesg' not in evidence:
                try:
                    evidence['dmesg'] = pair.dmesg()
                except (OSError, RuntimeError, EOFError):
                    pass
    if 'dmesg' in evidence:
        save(folder, 'dmesg.log', evidence['dmesg'])
    save(folder, 'evidence.json', json.dumps({'case': case, 'evidence': evidence}, indent=2) + '\n')
    return judge.evaluate(case, evidence)


def run_leg(a, cases, launch_args, firmware, rules, replug):
    missing = near.missing_inputs(a)
    missing.extend(path for path in (a.alpine_iso, a.alpine_kernel, a.alpine_initrd)
                   if not path.is_file())
    if missing:
        print('NOT READ (RIG) - missing launch inputs: ' + ', '.join(map(str, missing)))
        return 3
    results = []
    for case in cases:
        # All listeners belong to this pair. Avoid talking to an older VM
        # when a bind fails or a previous run is still cleaning up.
        # A failed bind also covers ports the host has yet to release.
        if not all(near.q.port_free(port) for port in range(a.port, a.port + 4)):
            print(f'{case}: NOT READ (RIG) - pair ports are already in use', flush=True)
            results.append(3)
            continue
        results.append(run_case(a, a.out / case, case, launch_args, firmware(case),
                                rules.get(case), case in replug))
    return 2 if 2 in results else max(results)
