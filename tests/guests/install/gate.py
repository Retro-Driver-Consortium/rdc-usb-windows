from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'gate'))
from gate import main

if __name__ == '__main__':
    sys.exit(main(HERE, sys.argv[1:]))
