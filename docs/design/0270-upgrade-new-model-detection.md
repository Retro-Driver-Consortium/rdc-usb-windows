# 0270 - Detect the new serial model from staged upgrade inputs

For 98se-upg, enable the Pico serial fixture when the candidate archive's
USBDRV/serial/98-me/rdcuser9.inf lists USB\VID_2E8A&PID_000A and the
previous archive does not. Use the upgrade rig's package inventory and
verified INF reads. Missing or unreadable archives leave automatic
detection disabled. The newmodel.flag file continues to enable the
fixture explicitly.

Keep the release gate's input hash checks, the fixture's final-boot
placement, and the final binding evidence checks. Carry an explicit flag
into the run directory and let the verified archive copies supply the
automatic decision there.

Host tests cover the candidate-only model, the model in both packages,
unreadable archives, and the explicit override. The native upgrade and
x98 rig host suites check the existing fixture and evidence paths.
