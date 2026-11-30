# 0004 - Carried from xHCI98: a controller wedged after hot plugs on real machines

**State:** closed in xHCI98; the fix is in the controller logic this project takes from rdc-usb-core. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/02-bare-metal-wedge-and-portsc-watchdog.md` (xHCI98's issue 2).

## What xHCI98 recorded

On two Intel xHCI generations (a Skylake and a Comet Lake laptop), never in the emulator, a few hot plugs of devices of different speeds at one root port left the whole controller deaf until a cold start. A timer that acknowledged port change bits seemed to cure it, but the cause was a recovery path that marked the controller failed and waited for a stop and start that no operating system sends. xHCI98 replaced it with a recovery in place, starting from the command ring abort the xHCI specification gives as the first remedy.

## Whether it applies here

- The recovery is controller logic: it belongs to rdc-usb-core (`AGENTS.md`, "The rules that define this repository"), whose candidate xHCI core is xHCI98's and carries xHCI98's repair. Nothing of it belongs in this repository.
- Its lesson stands for this repository's own recovery paths: a failure path whose recovery step nobody sends is not a recovery path.
- Whether the case recurs with this project's drivers on those machines is not read.
