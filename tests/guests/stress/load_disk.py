"""Build the step-8 MBR/FAT32 disk with the same seed files as step 3."""
from pathlib import Path
import struct
import subprocess

SECTOR = 512
DISK_SECTORS = (2 << 30) // SECTOR
START = 63
PART_SECTORS = DISK_SECTORS - START
SPC = 8
CLUSTER = SPC * SECTOR
RESERVED = 32
FAT_SECTORS = (PART_SECTORS // SPC * 4 + SECTOR - 1) // SECTOR
DATA_START = START + RESERVED + 2 * FAT_SECTORS
CLUSTERS = (DISK_SECTORS - DATA_START) // SPC


def create(qimg, target, files):
    target = Path(target)
    raw = target.with_suffix('.raw')
    mbr = bytearray(SECTOR)
    struct.pack_into('<B3sB3sII', mbr, 446, 0, b'\x01\x01\x00', 0x0c,
                     b'\xfe\xff\xff', START, PART_SECTORS)
    mbr[510:512] = b'\x55\xaa'
    boot = bytearray(SECTOR)
    boot[:11] = b'\xeb\x58\x90MSWIN4.1'
    struct.pack_into('<HBHBHHBHHHII', boot, 11, SECTOR, SPC, RESERVED, 2, 0, 0,
                     0xf8, 0, 63, 255, START, PART_SECTORS)
    struct.pack_into('<IHHIHH', boot, 36, FAT_SECTORS, 0, 0, 2, 1, 6)
    struct.pack_into('<BBBI11s8s', boot, 64, 0x80, 0, 0x29, 0x08006224,
                     b'NO NAME    ', b'FAT32   ')
    boot[510:512] = b'\x55\xaa'
    fat = bytearray(FAT_SECTORS * SECTOR)
    eoc = 0x0fffffff
    struct.pack_into('<III', fat, 0, 0x0ffffff8, eoc, eoc)
    root = bytearray(CLUSTER)
    free = 3
    with raw.open('xb') as disk:
        try:
            disk.truncate(DISK_SECTORS * SECTOR)
            for n, (name, data) in enumerate(files.items()):
                stem, ext = name.split('.')
                count = (len(data) + CLUSTER - 1) // CLUSTER
                assert 0 < len(data) and n < CLUSTER // 32 - 1 and free + count < CLUSTERS
                assert len(stem) <= 8 and len(ext) <= 3
                entry = n * 32
                root[entry:entry + 11] = (stem.ljust(8) + ext.ljust(3)).encode('ascii')
                root[entry + 11] = 0x20
                struct.pack_into('<H', root, entry + 20, free >> 16)
                struct.pack_into('<HI', root, entry + 26, free & 65535, len(data))
                for i in range(free, free + count):
                    struct.pack_into('<I', fat, i * 4, i + 1 if i + 1 < free + count else eoc)
                disk.seek((DATA_START + (free - 2) * SPC) * SECTOR)
                disk.write(data)
                free += count
            info = bytearray(SECTOR)
            struct.pack_into('<I', info, 0, 0x41615252)
            struct.pack_into('<IIII', info, 484, 0x61417272, CLUSTERS - (free - 2), free, 0)
            info[510:512] = b'\x55\xaa'
            for lba, data in ((0, mbr), (START, boot), (START + 1, info), (START + 6, boot),
                              (START + 7, info), (START + RESERVED, fat),
                              (START + RESERVED + FAT_SECTORS, fat), (DATA_START, root)):
                disk.seek(lba * SECTOR)
                disk.write(data)
            disk.flush()
        except BaseException:
            disk.close()
            raw.unlink()
            raise
    try:
        subprocess.run([qimg, 'convert', '-f', 'raw', '-O', 'qcow2', str(raw), str(target)],
                       check=True, capture_output=True, timeout=180)
    finally:
        raw.unlink()
