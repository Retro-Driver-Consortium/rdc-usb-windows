# 0196. Allow the Windows 98 SE wizard time to advance

Status: agreed under the maintainers' blanket decision.

The shakedown ended with "98 SE wizard STUCK: driver-ready". The
captured screen (SHA-256
b777ba376637e85585813bba19d5c266fdcfdebff70c0edd6e362746c292d5d4)
shows an enabled Next and the RDC INF. Repeating the captured frame
reproduces the duplicate-action stop immediately after one Enter.

Only the Windows 98 SE shakedown opts in, through the Wizard
constructor. After one guarded Enter on driver-ready, withhold a
second key on driver-ready at that title and position, even if the
page repaints or briefly shows file-search progress. Start the
existing 60-second wizard progress limit when the guarded action
returns, independently of any wait for the button to enable. If
the ready page returns before a new owned welcome, the same action
deadline applies and expiry reports STUCK. Later pages such as
Finish proceed on their own evidence. A successfully advanced owned
welcome starts a new search. Keep duplicate handling for other pages and callers.
Keep the readiness, installer, shutdown and queue deadlines,
foreground checks, live binding gates and package inputs.

Replay the real shakedown frames and serial receipts on the host.
Verify readiness, the exit-3 installer receipt and shutdown, the
first-boot wizard sequence, a repeated driver-ready observation, and
the Finish and restart decisions. Verify a repaint sends no second
key, and the pending action expires at the progress limit. Record
archive prefixes only up to their last observation. Use identified
auxiliary archive frames for pages missing from the shakedown
recordings, and state which walks are assembled. Running the replay
requires no guest.
