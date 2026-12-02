"""Far Alpine launch and shell over the loopback serial console."""
import re
import socket
import subprocess
import time
import uuid


def guest_args(a):
    # G4 plan R-B uses an Alpine boot with a serial-driven shell.
    iso = str(a.alpine_iso).replace(',', ',,')
    return ['-machine', 'q35', '-display', 'none',
            '-kernel', str(a.alpine_kernel), '-initrd', str(a.alpine_initrd),
            '-append', 'modules=loop,squashfs,sd-mod,usb-storage '
            'console=ttyS0,115200 thunderbolt.dyndbg=+p thunderbolt_net.dyndbg=+p',
            '-drive', f'file={iso},media=cdrom,readonly=on',
            '-serial', f'tcp:127.0.0.1:{a.port + 2},server=on,wait=off',
            '-device', 'usb4-host,id=u4,bus=pcie.0,addr=4.0,profile=usb4-generic']


# The service device is the netdev parent in thunderbolt_net's probe.
# Resolve the live name again on each attempt, including after a cable cycle.
FIND_NETDEV = (
    'ifname=; for path in /sys/class/net/*; do '
    'driver=$(readlink "$path/device/driver" 2>/dev/null) || continue; '
    '[ "${driver##*/}" = thunderbolt-net ] || continue; '
    'if [ -n "$ifname" ]; then echo "multiple thunderbolt-net interfaces"; exit 3; fi; '
    'ifname=${path##*/}; done; '
    'if [ -z "$ifname" ]; then echo "no thunderbolt-net interface"; exit 2; fi; '
    'echo "interface $ifname"; '
)
NETDEV_UP = FIND_NETDEV + 'ip link set "$ifname" up'
PING_PEER = (
    NETDEV_UP + ' && ip addr replace 10.99.0.1/24 dev "$ifname" && '
    'ping -I "$ifname" -c 3 -W 1 10.99.0.2'
)

# The far Linux runtime-suspends an idle NHI (about 20 s after boot: 'suspending switch', control
# channel stopped) and the emulated NHI raises no PME on a later hot plug, so a cable plugged after that
# is never seen and the cold UUID control (X28.4) reads nothing. Keep the far host awake.
KEEP_AWAKE = ('echo on > /sys/bus/pci/devices/0000:00:04.0/power/control; '
              'cat /sys/bus/pci/devices/0000:00:04.0/power/control; '
              'test "$(cat /sys/bus/pci/devices/0000:00:04.0/power/control)" = on')

# Commands in this probe also run after a failed modprobe or service bind.
INVENTORY = [
    'uname -r',
    'grep "^thunderbolt" /proc/modules',
    'ls -l /sys/bus/thunderbolt/devices /sys/bus/thunderbolt/drivers/thunderbolt-net',
    'ip link show',
]


def start(args, log):
    with log.open('wb') as stream:
        return subprocess.Popen(args, stdout=stream, stderr=subprocess.STDOUT)


def connect(port):
    return socket.create_connection(('127.0.0.1', port), timeout=2)


class SerialShell:
    def __init__(self, connection):
        self.connection = connection
        self.pending = bytearray()

    def _read_to(self, marker, deadline):
        while not (match := marker.search(self.pending)):
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError('Alpine serial prompt timed out')
            self.connection.settimeout(remaining)
            data = self.connection.recv(16384)
            if not data:
                raise EOFError('Alpine serial socket closed before the prompt')
            self.pending.extend(data)
        reply = bytes(self.pending[:match.start()])
        groups = match.groups()
        del self.pending[:match.end()]
        return reply.decode('utf-8', errors='replace').replace('\r\n', '\n'), groups

    def login(self, timeout):
        # A newline also wakes getty if the socket connected after its prompt.
        self.connection.settimeout(timeout)
        self.connection.sendall(b'\r')
        self._read_to(re.compile(rb'login: '), time.monotonic() + timeout)
        self.connection.sendall(b'root\r')
        self._read_to(re.compile(rb'(?m)^[^\r\n]*# '), time.monotonic() + timeout)
        status, _ = self.run(["stty -echo && PS1=''"], timeout)
        if status:
            raise RuntimeError('could not configure the Alpine serial shell')

    def run(self, lines, timeout):
        """Send shell lines and return (exit status, serial reply before the marker)."""
        # Match a complete output line so a terminal echo cannot end the read.
        token = 'XD-' + uuid.uuid4().hex
        marker = re.compile(rb'(?m)^' + token.encode('ascii') + rb' ([0-9]+)\r?\n')
        command = '{ ' + '; '.join(lines) + "; }; printf '\\n%s %s\\n' " + token + ' "$?"\r'
        deadline = time.monotonic() + timeout
        self.connection.settimeout(timeout)
        self.connection.sendall(command.encode('ascii'))
        reply, groups = self._read_to(marker, deadline)
        return int(groups[0]), reply
