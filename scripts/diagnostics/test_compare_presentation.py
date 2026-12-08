import csv
from pathlib import Path
import tempfile
import unittest

import numpy as np

from compare_presentation import compare


class PresentationComparisonTest(unittest.TestCase):
    def fixture(self, folder, corrupt_rgb=False, transparent=False):
        source = np.array([[[2, 30, 190, 0], [255, 4, 1, 8]],
                           [[7, 8, 9, 200], [11, 12, 13, 255]]], dtype=np.uint8)
        output = source.copy()
        output[..., 3] = source[..., 3] if transparent else 255
        if corrupt_rgb:
            output[0, 0, 0] += 1
        (folder / 'source.bin').write_bytes(source[..., [2, 1, 0, 3]].tobytes())
        (folder / 'output.bin').write_bytes(output.tobytes())
        with (folder / 'surfaces.csv').open('w', newline='') as stream:
            writer = csv.DictWriter(stream, fieldnames=['id', 'plane_format', 'width', 'height', 'file'])
            writer.writeheader()
            for idx, fmt, name in [(0, 87, 'source.bin'), (1, 28, 'output.bin')]:
                writer.writerow(dict(id=idx, plane_format=fmt, width=2, height=2, file=name))

    def test_bgra_rgb_preserved_and_opaque(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            self.fixture(folder)
            result = compare(folder)
            self.assertEqual(result['result'], 'PASS')
            self.assertEqual(result['source_rgb_sha256'], result['output_rgb_sha256'])

    def test_guest_alpha_is_not_window_opacity(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            self.fixture(folder, transparent=True)
            self.assertEqual(compare(folder)['result'], 'FAIL')

    def test_one_bit_rgb_change_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            self.fixture(folder, corrupt_rgb=True)
            self.assertEqual(compare(folder)['result'], 'FAIL')
