
"""Copy files and folders between two local trees standing in for the machines."""
from pathlib import Path
import shutil
import sys


source, destination = map(Path, sys.argv[1:])
if source.is_dir():
    shutil.copytree(source, destination)
else:
    shutil.copy2(source, destination)
