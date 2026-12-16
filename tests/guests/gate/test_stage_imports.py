"""Check the local Python imports in every guest gate stage without running rigs."""
import ast
from importlib.util import module_from_spec, spec_from_file_location
import json
import os
from pathlib import Path
import tempfile
import unittest


GUESTS = Path(__file__).resolve().parents[1]
SPEC = spec_from_file_location("stage_gate", Path(__file__).with_name("gate.py"))
gate = module_from_spec(SPEC)
SPEC.loader.exec_module(gate)


def module_files(root, name):
    """Find a module and any package initializers Python loads on the way."""
    parts = name.split(".") if name else []
    files = []
    for index, part in enumerate(parts):
        package = root / part
        initializer = package / "__init__.py"
        module = package.with_suffix(".py")
        if initializer.is_file():
            files.append(initializer)
        elif module.is_file():
            if index == len(parts) - 1:
                return files + [module], False
            return [], False
        elif not package.is_dir():
            return [], False
        root = package
    return files, True


def imported_files(node, roots, relative_root):
    if isinstance(node, ast.Import):
        names = [(alias.name, ()) for alias in node.names]
    elif isinstance(node, ast.ImportFrom):
        names = [(node.module or "", node.names)]
        if node.level:
            source, staged = relative_root
            for _ in range(node.level - 1):
                source, staged = source.parent, staged.parent
            roots = [(source, staged)]
    else:
        return
    for name, members in names:
        for root, staged_root in roots:
            files, package = module_files(root, name)
            if package:
                for member in members:
                    submodule = ".".join(filter(None, (name, member.name)))
                    child_files, _ = module_files(root, submodule)
                    files.extend(child_files)
            if files:
                for path in sorted(set(files)):
                    yield staged_root / path.relative_to(root)
                break


def path_value(node, names):
    """Resolve the path expressions used by rigs without evaluating them."""
    match node:
        case ast.Name(id=name):
            return names.get(name)
        case ast.Constant(value=str() as value):
            return Path(value)
        case ast.BinOp(left=left, op=ast.Div(), right=right):
            base, part = path_value(left, names), path_value(right, names)
            if base is not None and part is not None:
                return base / part
        case ast.Attribute(value=base, attr="parent"):
            value = path_value(base, names)
            if value is not None:
                return value.parent
        case ast.Subscript(
            value=ast.Attribute(value=base, attr="parents"),
            slice=ast.Constant(value=int() as index),
        ) if index >= 0:
            value = path_value(base, names)
            if value is not None and index < len(value.parents):
                return value.parents[index]
        case ast.Call(func=func, args=args, keywords=[]):
            name = ast.unparse(func)
            if name in ("Path", "str", "os.path.abspath", "os.path.normpath") and len(args) == 1:
                return path_value(args[0], names)
            if name == "os.path.dirname" and len(args) == 1:
                value = path_value(args[0], names)
                if value is not None:
                    return value.parent
            if name == "os.path.join" and args:
                parts = [path_value(arg, names) for arg in args]
                if all(part is not None for part in parts):
                    return Path(*parts)
            if not args and isinstance(func, ast.Attribute) and func.attr == "resolve":
                return path_value(func.value, names)
    return None


def added_import_roots(tree, source, guests):
    names = {"__file__": source}
    for statement in tree.body:
        if isinstance(statement, ast.Assign):
            value = path_value(statement.value, names)
            for target in statement.targets:
                if isinstance(target, ast.Name):
                    names[target.id] = value

    for node in sorted(
        (node for node in ast.walk(tree) if isinstance(node, ast.Call)),
        key=lambda node: (node.lineno, node.col_offset),
    ):
        name = ast.unparse(node.func)
        if name == "sys.path.insert" and len(node.args) == 2:
            index, argument = node.args
            if not isinstance(index, ast.Constant) or not isinstance(index.value, int):
                continue
            position = index.value
        elif name == "sys.path.append" and len(node.args) == 1:
            position = None
            argument = node.args[0]
        else:
            continue
        folder = path_value(argument, names)
        if folder is None or not folder.is_absolute():
            continue
        folder = Path(os.path.normpath(folder))
        if folder.is_relative_to(guests) and folder.is_dir():
            yield position, folder


def missing_imports(catalog, stage):
    suite_dir = catalog.parent
    guests = suite_dir.parent
    suite = json.loads(catalog.read_text(encoding="ascii"))
    gate.stage_suite_sources(suite_dir, suite, stage)

    # Inspect every staged Python file, including imported modules themselves,
    # so each link of a transitive import gets checked without executing code.
    for staged in sorted(stage.rglob("*.py")):
        suite_file = staged.is_relative_to(stage / "suite")
        staged_root = stage / ("suite" if suite_file else "guests")
        source = (suite_dir if suite_file else guests) / staged.relative_to(staged_root)
        relative_root = (source.parent, staged.parent)
        roots = [relative_root]
        tree = ast.parse(staged.read_bytes(), filename=str(source))
        for position, folder in added_import_roots(tree, source, guests):
            if suite_file and folder.is_relative_to(suite_dir):
                destination = stage / "suite" / folder.relative_to(suite_dir)
            else:
                destination = stage / "guests" / folder.relative_to(guests)
            if position is None:
                roots.append((folder, destination))
            else:
                roots.insert(position, (folder, destination))
        # Treefreeze includes a vendored import root for its pinned libraries.
        vendor = guests / "treefreeze" / "rigcore_vendor"
        if source.is_relative_to(vendor.parent) and vendor.is_dir():
            roots.append((vendor, stage / "guests" / vendor.relative_to(guests)))
        roots.append((guests, stage / "guests"))
        for node in ast.walk(tree):
            for expected in imported_files(node, roots, relative_root):
                if not expected.is_file():
                    yield (f"{staged.relative_to(stage).as_posix()}:{node.lineno}: "
                           f"missing {expected.relative_to(stage).as_posix()}")


class StageImportsTest(unittest.TestCase):
    def test_repository_suites(self):
        for catalog in sorted(GUESTS.rglob("suite.json")):
            with self.subTest(suite=catalog.relative_to(GUESTS)), tempfile.TemporaryDirectory() as tmp:
                missing = list(missing_imports(catalog, Path(tmp) / "stage"))
                self.assertFalse(missing, "\n".join(missing))

    def test_omitted_sibling_import(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            suite = root / "installer"
            suite.mkdir()
            catalog = suite / "suite.json"
            sibling = root / "ehci"
            sibling.mkdir()
            (sibling / "run_ehci.py").touch()
            for index, setup in enumerate((
                "from pathlib import Path\n"
                "HERE = Path(__file__).resolve().parent\n"
                "sys.path.insert(0, str(HERE.parent / 'ehci'))\n",
                "import os\n"
                "HERE = os.path.dirname(os.path.abspath(__file__))\n"
                "sys.path.append(os.path.join(HERE, '..', 'ehci'))\n",
            )):
                with self.subTest(setup=setup):
                    script = "import sys\n" + setup + "import run_ehci\n"
                    (suite / "run.py").write_text(script, encoding="ascii")
                    catalog.write_text('{"shared": []}', encoding="ascii")
                    self.assertEqual(list(missing_imports(catalog, root / f"mutant-{index}")), [
                        "suite/run.py:5: missing guests/ehci/run_ehci.py",
                    ])
                    catalog.write_text('{"shared": ["ehci/run_ehci.py"]}', encoding="ascii")
                    self.assertEqual(list(missing_imports(catalog, root / f"complete-{index}")), [])

    def test_omitted_transitive_import(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            suite = root / "fixture"
            suite.mkdir()
            (suite / "run.py").write_text("from helpers import first, second\n", encoding="ascii")
            helpers = root / "helpers"
            helpers.mkdir()
            (helpers / "__init__.py").touch()
            (helpers / "first.py").write_text("def check():\n    import helpers.last\n", encoding="ascii")
            (helpers / "second.py").write_text("from helpers.last import VALUE\n", encoding="ascii")
            (helpers / "last.py").write_text("VALUE = 1\n", encoding="ascii")
            entries = ["helpers/__init__.py", "helpers/first.py", "helpers/second.py", "nested/suite.json"]
            nested = root / "nested"
            nested.mkdir()
            (nested / "suite.json").write_text(json.dumps({"shared": ["helpers/last.py"]}), encoding="ascii")
            catalog = suite / "suite.json"
            catalog.write_text(json.dumps({"shared": entries}), encoding="ascii")
            self.assertEqual(list(missing_imports(catalog, root / "mutant")), [
                "guests/helpers/first.py:2: missing guests/helpers/last.py",
                "guests/helpers/second.py:1: missing guests/helpers/last.py",
            ])
            catalog.write_text(json.dumps({"shared": entries + ["helpers/last.py"]}), encoding="ascii")
            self.assertEqual(list(missing_imports(catalog, root / "complete")), [])
            entries.remove("helpers/second.py")
            catalog.write_text(json.dumps({"shared": entries + ["helpers/last.py"]}), encoding="ascii")
            self.assertEqual(list(missing_imports(catalog, root / "missing-member")), [
                "suite/run.py:1: missing guests/helpers/second.py",
            ])


if __name__ == "__main__":
    unittest.main()
