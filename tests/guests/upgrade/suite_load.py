"""Load the upgrade suite and resolve the xHCI98 include."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from legs_x98 import expand


def load_suite(suite_dir):
    root = Path(suite_dir)
    suite = json.loads((root / "suite.json").read_text(encoding="ascii"))
    for spec in suite["include"]:
        if spec["adapter"] != "x98":
            raise ValueError(f"unknown upgrade adapter {spec['adapter']}")
        suite["legs"].extend(expand(root / spec["path"], spec["required"]))
    return suite
