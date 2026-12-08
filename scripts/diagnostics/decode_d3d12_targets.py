"""Decode diagnostic D3D12 surface dumps without interacting with the desktop."""
import argparse
import csv
import io
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


def decode(folder):
    tiles = []
    with (folder / 'surfaces.csv').open(newline='') as stream:
        rows = list(csv.DictReader(line.replace('\0', '') for line in stream))
    for row in rows:
        width, height, fmt = (int(row[k]) for k in ('width', 'height', 'plane_format'))
        data = (folder / row['file']).read_bytes()
        if not width or not height:
            continue
        stride = len(data) // (width * height)
        if fmt in (71, 72, 74, 75, 77, 78):
            fourcc = b'DXT1' if fmt in (71, 72) else b'DXT3' if fmt in (74, 75) else b'DXT5'
            header = [124, 0x81007, height, width, len(data), 0, 1] + [0] * 11
            header += [32, 4, struct.unpack('<I', fourcc)[0], 0, 0, 0, 0, 0]
            header += [0x1000, 0, 0, 0, 0]
            with Image.open(io.BytesIO(b'DDS '+struct.pack('<31I', *header)+data)) as decoded:
                pixels = np.asarray(decoded.convert('RGBA')).astype(np.float32) / 255.
        elif fmt in (28, 29, 87, 88):
            pixels = np.frombuffer(data, np.uint8).reshape(height, width, stride)[..., :4] / 255.
            if fmt in (87, 88):
                pixels = pixels[..., [2, 1, 0, 3]]
        elif fmt in (2, 10, 34, 54, 41, 39, 40, 21):
            dtype = '<f2' if fmt in (10, 34, 54) else '<f4'
            pixels = np.frombuffer(data, dtype).reshape(height, width, -1).astype(np.float32)
            if row['depth'] == '1':
                pixels = pixels[..., :1]
        elif fmt in (44, 46):
            pixels = ((np.frombuffer(data, '<u4').reshape(height, width, -1)[..., :1] & 0xffffff) / 16777215.)
        elif fmt in (61, 49):
            pixels = np.frombuffer(data, np.uint8).reshape(height, width, -1) / 255.
        else:
            print('Unsupported', row)
            continue
        pixels = np.nan_to_num(pixels, nan=0, posinf=1, neginf=0)
        for mode in ('rgb', 'range'):
            values = pixels[..., :3]
            if values.shape[-1] < 3:
                values = np.repeat(values[..., :1], 3, axis=2)
            low, high = float(values.min()), float(values.max())
            if mode == 'range' and high > low:
                values = (values - low) / (high - low)
            image = Image.fromarray((np.clip(values, 0, 1) * 255).astype(np.uint8))
            image.save(folder / f"surface-{row['id']}-{mode}.png")
            image.thumbnail((320, 180))
            tile = Image.new('RGB', (320, 216), '#202020')
            tile.paste(image, (0, 36))
            ImageDraw.Draw(tile).text((3, 2), f"{row['id']} fmt={fmt} depth={row['depth']} {width}x{height}\n{mode} {low:.4g}..{high:.4g}", fill='white')
            tiles.append(tile)
    if tiles:
        sheet = Image.new('RGB', (1280, ((len(tiles) + 3) // 4) * 216))
        for index, tile in enumerate(tiles):
            sheet.paste(tile, ((index % 4) * 320, (index // 4) * 216))
        sheet.save(folder / 'contact-sheet.png')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    decode(parser.parse_args().folder)
