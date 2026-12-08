"""Verify a same-frame native D3D12 display dump without using desktop input."""
import argparse
import csv
import hashlib
import json
from pathlib import Path

import numpy as np
from PIL import Image


def load_plane(folder, row):
    width, height = int(row['width']), int(row['height'])
    if int(row['plane_format']) not in (28, 87):
        raise ValueError('Exact SDR presentation comparison requires RGBA8/BGRA8')
    raw = (folder / row['file']).read_bytes()
    if len(raw) != width * height * 4:
        raise ValueError('Unexpected packed image size')
    pixels = np.frombuffer(raw, np.uint8).reshape(height, width, 4)
    if int(row['plane_format']) == 87:
        pixels = pixels[..., [2, 1, 0, 3]]
    return pixels


def compare(folder):
    with (folder / 'surfaces.csv').open(newline='') as stream:
        rows = list(csv.DictReader(stream))
    if [row['id'] for row in rows] != ['0', '1']:
        raise ValueError('Expected paired source and display output')
    source, output = (load_plane(folder, row) for row in rows)
    if source.shape != output.shape:
        raise ValueError('Exact comparison requires an unscaled display frame')
    delta = np.abs(source[..., :3].astype(np.int16) - output[..., :3].astype(np.int16))
    exact = bool(np.array_equal(source[..., :3], output[..., :3]))
    opaque = bool(np.all(output[..., 3] == 255))
    result = dict(result='PASS' if exact and opaque else 'FAIL',
                  width=source.shape[1], height=source.shape[0], rgb_identical=exact,
                  maximum_rgb_error=int(delta.max()), mean_rgb_error=float(delta.mean()),
                  source_alpha_min=int(source[..., 3].min()), source_alpha_max=int(source[..., 3].max()),
                  source_alpha_mean=float(source[..., 3].mean()),
                  output_alpha_min=int(output[..., 3].min()), output_alpha_max=int(output[..., 3].max()),
                  output_opaque=opaque,
                  source_rgb_sha256=hashlib.sha256(source[..., :3].tobytes()).hexdigest(),
                  output_rgb_sha256=hashlib.sha256(output[..., :3].tobytes()).hexdigest())
    Image.fromarray(source[..., :3]).save(folder / 'source-rgb.png')
    Image.fromarray(output).save(folder / 'display.png')
    (folder / 'comparison.json').write_text(json.dumps(result, indent=2))
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    args = parser.parse_args()
    result = compare(args.folder)
    print(json.dumps(result, indent=2))
    raise SystemExit(0 if result['result'] == 'PASS' else 1)
