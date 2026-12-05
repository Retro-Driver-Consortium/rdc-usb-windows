"""Run the TreeFreeze fresh UAS diagnostic against the staged candidate."""
import argparse
import json
from pathlib import Path
import shutil
import sys

FORBIDDEN = {"updated-driver", "select-driver", "select-disk"}
EXPECTED = ["welcome", "search-choice", "search-locations", "driver-ready", "finish"]
FIXTURE_SHA256 = "98671f38c526cbcf734844e1e242a5fe84e15aeb3d5a92e0e21ccce24fafdfb8"


def assess(verdict, record, work, observed, rejected):
    if rejected:
        return {"status": "FAIL", "reason": "UAS updated-driver/model-selection page appeared"}
    problems = []
    if (len(observed) != 1 or observed[0]["pages"] != EXPECTED
            or not observed[0].get("inf")):
        problems.append("complete guarded UAS wizard sequence and RDCUAS.INF proof missing")
    elif any(not (work / "98se/screens" / name).is_file()
             or not (work / "98se/screens" / name).with_suffix(".txt").is_file()
             for name in observed[0]["screens"]):
        problems.append("UAS screenshot or OCR evidence missing")
    install_log = work / "98se/serial-install.log"
    if install_log.is_file():
        raw = install_log.read_text(encoding="ascii", errors="replace")
        _, _, before = raw.partition("E0 LOG-BEGIN before")
        before, closed, _ = before.partition("E0 LOG-END before")
        before = before.splitlines() if closed else []
    else:
        before = []
    stock = {"os\t98se\tx86\t4.10.2222\t", "fresh-target\tTrue", "installdir\t"}
    if not stock.issubset(before):
        problems.append("stock 98 SE and clean installer target unconfirmed")
    install_problem = verdict.install_problem(record.get("install") or {})
    if install_problem or record.get("install_shutdown"):
        problems.append(install_problem or "install boot did not shut down")
    if record.get("topology_ok") is not True:
        problems.append("QEMU UAS attachment and topology unconfirmed")
    rows = verdict.rows_of(record)
    begin, start = verdict.event(rows, r"BEGIN \d+ .*")
    _, mount = verdict.event(rows, r"MOUNTED ([D-Z]:)")
    if not start or not mount:
        problems.append("mounted UAS disk evidence missing")
    else:
        window, _ = verdict.event(rows, r"WINDOW \d+ .*", begin)
        _, binding_problem = verdict.disk_binding(
            rows[begin + 1:window if window >= 0 else len(rows)], mount[1], "uas")
        hash_problem = verdict.check_hashes(record, rows, record["leg"])
        problems.extend(problem for problem in (binding_problem, hash_problem) if problem)
    if record.get("powered_off") is not True:
        problems.append("clean guest shutdown unconfirmed")
    if record.get("gui_wizard_problem") or record.get("error"):
        problems.append(record.get("gui_wizard_problem") or record["error"])
    return {"status": "INCOMPLETE" if problems else "PASS", "problems": problems}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rig", type=Path, required=True)
    parser.add_argument("--assets", type=Path, required=True)
    parser.add_argument("--leg", choices=["a-uas-disk"], required=True)
    for key in ("base", "qemu", "cdrom", "work", "package", "port"):
        parser.add_argument("--" + key, required=True)
    args = parser.parse_args()

    work = Path(args.work)
    rig = work.with_name("treefreeze-rig")
    shutil.copytree(args.rig, rig)
    for name in ("E0HELP.EXE", "GUIEJ.EXE", "fixtures/uas.img"):
        shutil.copyfile(args.assets / name, rig / name)
    sys.path.insert(0, str(rig))
    import run_treefreeze as tree
    from tree_wizard import UAS as uas

    # Use the gate-verified candidate for this job's package pin.
    pin = rig / "package.pin"
    tree.stage.make_package_pin(Path(args.package), pin, rig / "pin-input")
    shutil.rmtree(rig / "pin-input")
    sessions, forbidden = [], []

    class FreshWizard(tree.rig.GuiWizard98):
        def start(self, window, name, now):
            super().start(window, name, now)
            if self.owner == uas:
                self.uas_session = {"boot": self.tag, "pages": [], "screens": []}
                sessions.append(self.uas_session)

        def keep(self, window, kind):
            super().keep(window, kind)
            if self.owner == uas and self.stage != "complete" and kind in FORBIDDEN:
                forbidden.append({"boot": self.tag, "page": kind, "screen": self.evidence})
                self.fail(window, "record 0085: UAS updated-driver/model-selection page appeared")

        def action(self, window, name):
            super().action(window, name)
            if (self.owner == uas and self.last_action == name
                    and self.action_identity == window.identity):
                receipt = self.uas_session
                receipt["pages"].append(name)
                receipt["screens"].append(self.evidence)
                if name == "driver-ready":
                    receipt["inf"] = self.proof

    class FreshReading(tree.Reading):
        def stage_gui(self, run_id):
            source = rig / "fixtures/uas.img"
            target = Path(self.dir, "uas.img")
            shutil.copyfile(source, target)
            if tree.stage.sha(target) != FIXTURE_SHA256:
                raise RuntimeError("UAS fixture differs from its pinned digest")
            self.fixtures = [target]
            medium = Path(self.medium)
            (medium / "E0LEG.BAT").unlink(missing_ok=True)
            return tree.stage.guest_media(medium, self.a.leg, rig, run_id)

    tree.rig.GuiWizard98 = FreshWizard
    tree.Reading = FreshReading
    sys.argv = [str(rig / "run_treefreeze.py")]
    for key in ("leg", "base", "qemu", "cdrom", "work", "package", "port"):
        sys.argv += ["--" + key, getattr(args, key)]
    rig_exit = tree.main()
    path = work / "result.json"
    record = json.loads(path.read_text(encoding="ascii"))
    result = assess(tree.verdict, record, work, sessions, forbidden)
    result.update(sessions=sessions, forbidden=forbidden, treefreeze_exit=rig_exit)
    record["fresh_uas"] = result
    path.write_text(json.dumps(record, indent=2) + "\n", encoding="ascii")
    print("fresh UAS " + json.dumps(result), flush=True)
    return {"PASS": 0, "FAIL": 1, "INCOMPLETE": 4}[result["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
