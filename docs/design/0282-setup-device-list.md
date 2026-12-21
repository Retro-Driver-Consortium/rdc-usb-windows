# 0282 - Allocate Setup's device list on first scan

The upgrade finisher can scan before a Setup entry point has allocated
the device list. Every scan reserves room before writing an entry,
including the registry pass on Windows 98 SE and ME. The first entry
allocates the usual starting capacity. NT can then grow the list to
its existing limit. Windows 98 SE and ME keep their existing limit.

A failed allocation leaves the list and its capacity intact and marks
the scan incomplete. NT keeps its separate messages for memory
exhaustion and a full list. The scan callers and Setup entry points
keep their existing flow. On NT the finisher's name pass
now gets a device list too: before, the empty list made the NT scan
refuse and the pass changed nothing, so it now writes the controller
names and the saved-name records it was written for.

The host suite checks initial allocation, growth, retention of entries
and refusal at capacity. It also checks that each scan path reserves
room through the same function. A guest upgrade check can exercise the
first scan in the finisher on Windows 98 SE, ME and NT.
