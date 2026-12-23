# Upgrade evidence fixtures

`xp-fnh-panel.txt` stores one RGB scanline segment from the Windows XP
Luna Found New Hardware wizard. It matches the G8 XP watcher's first
panel pattern and the pixels at (25, 58), zero-based, in the package-set
capture `pkgset-guest8-final.pkgset.l2/xp/screens/bind-a-w001-fnh.png`.

`me-0074-baseline-regs-0.txt` to `-2.txt`, `me-0074-baseline-shutdown.txt` and
`me-0074-serial-baseline.txt` are the register samples, the stall summary and the
serial log of a Windows ME upgrade leg whose baseline power-off stalled as issue
0074 describes, with its register in two of the three samples. The registers' bare carriage
returns, as the monitor writes them, are stored as CRLF.

`me-teardown-serial-final.txt` and `me-teardown-final-qmp-shutdown.json` are the final
phase's serial log and switch-off receipt of a Windows ME upgrade leg whose serial
fixture's connection was reset as QEMU exited after the guest switched itself off.
