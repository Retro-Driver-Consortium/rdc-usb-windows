# 0150. Recognize XP Run with AutoComplete open

Status: agreed in the rig fix request.

In the ehcirm lane, typing D into XP Run opens the AutoComplete list
with devmgmt.msc visible. The next focus check fails on the combo box's
lower border. The capture is retained as xp-run-autocomplete.png.b64
in tests/guests/stress/fixtures/keyguard. The decoded 1024 x 768 PNG
has SHA-256
3abbb749d84d3bd041b460dedea91f01a57800502e3e76df3a388f6e512eeb66.

Read the pixels with the fixture PNG reader, using the active caption
as the origin. Keep the 340-pixel caption and Open: label fingerprint.
Keep RGB (127, 157, 185) at offsets 54, 180 and 310 on row 86.
On row 106, accept that same border pattern or the captured list
pattern: border at 54 and 310, white (255, 255, 255) at 180, and black
(0, 0, 0) at the list edges 56 and 307. Continue to recheck before
each character and Enter. The desktop and both XP setup errors retain
their separate classifications.

Replay the original Run, the AutoComplete capture, the desktop and both
errors on the host. Replay the list appearing after the first character
and check that every character and Enter reach QMP. Replay focus loss
after the list appears and check that the remaining input is refused.
