# 0198. Accept the Windows 98 SE controller restart

Status: agreed under the maintainers' blanket decision.

The shakedown reached the controller restart question and the wizard's
closing wait expired. The final frame (SHA-256
9ae983f06d967939c1ea9078ac9015a98e0fea7d10f325f5c345f017c77b8720)
shows the System Settings Change question with Yes focused. The
release relay and storage rigs used Enter at this controller prompt.

On the 98 SE shakedown's post-install boot, answer the owned restart
question with Enter when its painted Yes focus is verified across the
existing foreground refresh. A changed foreground withholds the key.
The verified answer starts a new closing wait. Reobserve for up to the
existing wizard progress limit of 60 seconds after the key. Repeats and
repaints send no second key. A persistent question at expiry is STUCK.
If the question closes, wait for process exit within the shutdown stage limit.
Whether exit occurs during post-key reobservation or during shutdown,
require a zero exit and a guest-originated QMP SHUTDOWN with reason
guest-reset. QEMU's reboot=shutdown already turns this guest reset into
a process exit. Record the key and reset receipt. An exit before the key,
a timeout, a host stop or an ordinary power-off cannot authorize this
relaunch. A second request fails.

Relaunch the same disk after the verified reset, then use the existing
live binding, helper measurement, guest power-off and cache publication
checks. Keep the installer boot, XP and default wizard policy. Only
the explicit restart path accepts guest-reset. Existing readiness and
shutdown stage limits also apply.

Replay the real final frame and passing control, with a changed
foreground, unverified focus, repeated samples, expiry, and both
departure and immediate process exit. Exercise the assembled restart
walk through binding, helper and snapshot publication using host
substitutes. Check that missing or wrong events and host stops cannot
publish a cache entry. The live cold and snapshot readings are a
separate queue run.
