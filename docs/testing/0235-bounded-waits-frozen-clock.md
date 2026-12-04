# Record 0235 host tests for bounded Windows waits

The Windows host suites used the paired rdc-usb-core checkout at
09ae30323f6123091dc0de6df13a09d8e8c4e032.

- The event loop reached its cap on fixed samples and samples that
  stopped advancing. On a coarse clock, repeated early returns across
  two clock ticks still reached the signal. The sleep model returned
  early from the kernel waits and held the sampled clock fixed. A
  separate elapsed-time counter verified the 25 ms minimum. Cancellation
  during the fallback returned RDCU_WAIT_CANCELLED.
- The production worker gate wrapper timed out without acquiring or
  releasing the gate, took a signal on the final look, and released the
  gate when stop arrived at acquisition. It accepted a signal after
  five seconds on an advancing clock. Forwarded START accepted a
  completion after sixty seconds on an advancing clock. On a stopped
  clock its cap latched STATUS_IO_TIMEOUT and the completion fence
  retained the original IRP and its event until the lower stack
  returned ownership.
- The detach model ran the Windows worker join, the root-hub detach
  helper, and the paired core's detach and drop bodies. With stop
  paused after join, the helper timed out and retained the PDOs. After
  the drop published acknowledgement, retry released the PDOs.
- The focused suite reported 1,486 checks per test_wsvc leg and 28 per
  test_injgate leg on x86 and amd64 with zero failures.
- MSVC 6.0 and WDK 7.1 rejected all 22 altered copies. The variants
  changed budget size, skipped clock verification, bypassed the event,
  sleep and kernel caps, skipped the sleep fallback, bypassed the
  worker gate and START waits, ignored stop after gate acquisition,
  and treated worker join as the detach acknowledgement.
- The x86 and amd64 release and QEMU xHCI drivers linked with zero
  compiler or linker warning lines. All four import checks passed.
- The default host runner stopped in the release-gate fixture with
  Python temporary-directory access denied. Explicitly selecting all
  139 registered suites yielded 165 passing legs and six skips. One
  suite needed function-driver headers and five checks needed pinned
  inputs or a function-driver checkout.
- The text, roadmap and live arrival checks passed. The first-arrival
  evidence check still reported the two installer region-count
  mismatches in unchanged inputs.
- No Windows guest or physical hardware run was made.
