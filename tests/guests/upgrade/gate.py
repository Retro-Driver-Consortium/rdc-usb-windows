"""Entry point for the release upgrade gate."""
import json
import sys
from pathlib import Path
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from package_input import plan_warnings

sys.path.insert(0, str(HERE.parent / "gate"))
from gate import main, parser

argv = sys.argv[1:]
code = main(HERE, argv)
if code == 0 and argv and argv[0] == "plan":
    args = parser().parse_args(argv)
    try:
        plan = json.loads((args.out / "plan.json").read_text(encoding="utf-8-sig"))
        for warning in plan_warnings(plan):
            print("WARNING: " + warning)
    except (OSError, ValueError, KeyError, zipfile.BadZipFile) as exc:
        print(f"WARNING: could not compare upgrade role files: {exc}")
sys.exit(code)
