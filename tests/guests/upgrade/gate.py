"""Entry point for the release upgrade gate."""
import sys
from pathlib import Path
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from package_input import Package, plan_warnings
from profiles import drivers, previous_route

sys.path.insert(0, str(HERE.parent / "gate"))
from gate import main, parser, read_json, write_json

argv = sys.argv[1:]
code = main(HERE, argv)
if code == 0 and argv and argv[0] == "plan":
    args = parser().parse_args(argv)
    try:
        plan_path = args.out / "plan.json"
        plan = read_json(plan_path)
        native = [leg for leg in plan["legs"] if "previous" in leg["needs"]]
        if native:
            with Package(Path(plan["previous"]["path"])) as previous:
                for leg in native:
                    leg["previous_route"] = previous_route(leg["id"], previous)
                write_json(plan_path, plan)
                for leg in native:
                    print(f'{leg["id"]} previous_route: {leg["previous_route"]}')
                    for row in drivers(leg["id"], previous):
                        files = [path if path in previous.inventory else f"{path} (missing)"
                                 for path in (row.inf, row.image) if path]
                        print(f'{leg["id"]} previous {row.role}: ' + (", ".join(files) or f"in-box {row.service}"))
        for warning in plan_warnings(plan):
            print("WARNING: " + warning)
    except (OSError, ValueError, KeyError, zipfile.BadZipFile) as exc:
        print(f"WARNING: could not compare upgrade role files: {exc}")
sys.exit(code)
