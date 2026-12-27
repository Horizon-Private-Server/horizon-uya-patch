#!/usr/bin/env python3
"""Assemble the approved Gears or RoboSkidd model for the skin loader."""
import argparse
from pathlib import Path
import zlib

def bundle(folder, skidd=False):
    def read(name, length):
        data = (folder / name).read_bytes()
        if len(data) != length:
            raise ValueError(f'{name} needs {length} bytes')
        return data
    model = read('moby.bin', 119744 if skidd else 142880)
    pages = [f'tex.{i:04d}.' for i in range(2)]
    return (model + bytes(-len(model) % 64) +
            b''.join(read(p+'0.bin', 16384) + read(p+'1.bin', 4096) for p in pages) +
            b''.join(read(p+'palette', 1024) + read(p+'2.bin', 1024) for p in pages))


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder', type=Path)
    cli.add_argument('output', type=Path)
    cli.add_argument('--roboskidd', action='store_true')
    args = cli.parse_args()
    data = bundle(args.folder, args.roboskidd)
    print(f'{len(data)} bytes CRC32 {zlib.crc32(data):08x}')
    if zlib.crc32(data) != (0x3913b365 if args.roboskidd else 0xb64cda66):
        cli.error('Unexpected checkpoint or textures for this skin')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)
