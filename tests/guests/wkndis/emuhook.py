"""emuhook.py - lane wwlan4: a usb-redir device emulator (usb-wdm-free's axemu.py / ax7emu.py, or the AX88172 emulator
ax172emu.py) in place of QEMU's usb-net for run_wkndis.py and w95_wkndis.py.

The rig starts emuwrap.py (a loop that runs the emulator's main() again after each disconnect, so a replug finds it
listening), QEMU connects a chardev socket to it, a usb-redir device on xHCI port 1 presents the emulated chip, and its
Ethernet side is bridged by UDP (QEMU dgram netdev) into the same hub as QEMU's user network (DHCP, 10.0.2.2 answers pings).
Nothing here is a driver; this file is rig code (rule 12).
"""
import os
import subprocess
import sys
import time

STATE = {}


def configure(a):
    """Called once by the rig's main with the parsed arguments; a no-op without --emu."""
    if not getattr(a, "emu", None):
        return
    base = int(a.port) + 30
    STATE.update(script=a.emu, extra=(a.emu_args or "").split(), tcp=base, udp_emu=base + 1, udp_qemu=base + 2,
                 run=a.run, proc=None)


def active():
    return bool(STATE)


def device():
    return "usb-redir,id=dev1,chardev=ur,bus=xh.0,port=1"


def hub_args():
    """The -netdev / -chardev arguments that replace usb-net's user network."""
    s = STATE
    return ["-netdev", "user,id=u0", "-netdev", "hubport,id=h1,hubid=7,netdev=u0",
            "-netdev", "dgram,id=d0,local.type=inet,local.host=127.0.0.1,local.port=%d,remote.type=inet,"
            "remote.host=127.0.0.1,remote.port=%d" % (s["udp_qemu"], s["udp_emu"]),
            "-netdev", "hubport,id=h2,hubid=7,netdev=d0",
            "-chardev", "socket,id=ur,host=127.0.0.1,port=%d" % s["tcp"]]


def start():
    s = STATE
    wrap = os.path.join(os.path.dirname(os.path.abspath(__file__)), "emuwrap.py")
    cmd = [sys.executable, "-u", "-B", wrap, s["script"], os.path.join(s["run"], "emu"), "--port", str(s["tcp"]),
           "--udp", "%d:%d" % (s["udp_emu"], s["udp_qemu"])] + s["extra"]
    os.makedirs(os.path.join(s["run"], "emu"), exist_ok=True)
    out = open(os.path.join(s["run"], "emu.out"), "ab")
    s["starts"] = s.get("starts", 0) + 1
    env = dict(os.environ, EMUWRAP_FIRST=str(s["starts"] * 10 - 9))   # trace-1, trace-11, trace-21 ...
    s["proc"] = subprocess.Popen(cmd, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env)
    try:
        with open(os.path.join(s["run"], "pids.txt"), "a") as f:
            f.write("%d emulator\n" % s["proc"].pid)
        time.sleep(2)
    except BaseException:
        s["proc"].kill()       # the emulator this rig just started, no other process
        raise


def stop():
    p = STATE.get("proc")
    if p:
        p.terminate()
        try:
            p.wait(15)
        except Exception:
            p.kill()


def replug_prepare(q):
    """Before device_add of a replug: a fresh chardev connection (the old one closed with the device)."""
    log = open(os.path.join(STATE["run"], "emu-replug.log"), "a")

    def step(name, **kw):
        try:
            r = q.cmd(name, **kw)
        except Exception as e:
            r = "ERROR %r" % (e,)
        log.write("%s %s -> %s" % (time.strftime("%H:%M:%S"), name, r) + chr(10))
        log.flush()
    # QEMU deletes the chardev with the usb-redir device but keeps the old TCP connection to the emulator: restart the
    # emulator (its listening socket and a fresh trace) so the replugged device finds a listening one
    stop()
    log.write("%s emulator restarted" % time.strftime("%H:%M:%S") + chr(10))
    start()
    step("chardev-add", id="ur", backend={"type": "socket", "data": {
        "addr": {"type": "inet", "data": {"host": "127.0.0.1", "port": str(STATE["tcp"])}}, "server": False}})
    time.sleep(2)
    log.close()
