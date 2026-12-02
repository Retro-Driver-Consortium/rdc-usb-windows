"""Installer observation gate shared by opted-in rigs."""
from dataclasses import dataclass


@dataclass(frozen=True)
class InstallGate:
    verdict: str | None
    exit_code: int | None
    changes: int | None
    reason: str


# stor1w rig12-check/shipped/run_stress.py:431 checks install receipts;
# relgates shake1-upg-REPORT.txt:42 records a no-change install.
def install_gate(exit_code, changes):
    """Admit with verdict None. Receipts require plain integers, excluding bool and enums."""
    if type(exit_code) is not int or exit_code != 0:
        return InstallGate("RIG", exit_code, changes, "installer requires an observed exit of zero")
    if type(changes) is not int or changes <= 0:
        return InstallGate("RIG", exit_code, changes, "installer requires an observed positive change count")
    return InstallGate(None, exit_code, changes, "install gate satisfied")


def apply_gate(gate, measured_verdict):
    return gate.verdict or measured_verdict
