# Reduced EHCI box observations

These fixtures are facts extracted from the saved emulator readings under
rd-ehci/results in the scratch workspace. Each JSON identifies its source
leg. No binary, screenshot or complete registry export is carried here.

nusb-present.json keeps the PCI instances (including the old DEV_24CD),
class Driver/NTMPDriver mappings and controller subtrees from tree-before,
enum-before and class-before. Root hubs embed PCI ids in their instances.
98se-no-storage.json keeps the corresponding devices state and the stick
CHECK lines, including the USB device with problem 28. The files inventory
keeps its section headings and examples needed by the inventory check.
setup-stops.json keeps each base, the initial machine arguments, the
set-up stop lines and the set-up protocol lines (none arrived).
me-restart.json keeps the measured screen classifier inputs from watch.ppm:
its dimensions, title bar, grey-face share and lack of a white edit field.
The saved setup-w001-box.png shows System Settings Change asking to restart.

The tests combine these observations with synthetic complete phases where
needed. A successful retry is simulated; these tests are host self-tests,
not new guest readings.
