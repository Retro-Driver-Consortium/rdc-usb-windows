# 0273. Separate the 98 SE ICH9 keyboard and storage wizards

Status: agreed for the directed rig correction.

The older ICH9 shakedown records a pass with both devices present at
power-on. In the later reported use starts, the driver started and
enumerated the stick, but the hardware wizard stayed on its search
page. The screens are unavailable. The hand-driven ICH9 readings in
docs/testing/rdcuehci-dev-readings.md identify separate HID and storage
wizards and record cancelling the storage wizard in the release run.
The rig currently offers its HID search to every non-companion welcome
page. On 98 SE without a storage class driver, that sends the stick
through a search it does not need and can put it ahead of the keyboard.

On the 98 SE ICH9 use start with an enumeration-only stick, boot with
the full-speed keyboard alone and let its HID wizard settle before
typing the token. Then attach the stick at its existing EHCI port,
using the hotplug path already used on xHCI. Escape the storage wizard
from the stable welcome page, using the rig's existing marks. Wait for
the desktop to settle before the use snapshot, which still reads the
stick instance, and send RD END. Omit the guest write/read command for
this leg. A wizard that blocks either stage at the deadline leaves the
reading incomplete with a screen. The drive-required, real-device, ME,
other controller, install and fault paths keep their device timing and
wizard answers. The evaluator keeps the enumeration and token checks.

Run the host regression on the original rig and again after the change.
Exercise the cold command line, use-stage ordering, HID and storage
answers, and RD END. Vary the controller, guest, stick mode and fixture,
and hold a screen short of a stable welcome page. A guest run is needed
to verify the Windows wizard, token, stick enumeration and RD END.
