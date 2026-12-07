"""Regression checks for diagnostic failures and owned-process cleanup.

Run: python -m unittest discover -s scripts/diagnostics -p test_diagnostics.py -v
"""
import base64
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

from isolated_process import run
from rpcs3_xbox import unpack_and_verify


class DiagnosticsTests(unittest.TestCase):
    def test_rejects_changed_payload(self):
        original = b'original payload'
        digest = base64.b64encode(hashlib.sha256(original).digest()).decode()
        blockmap = ('<BlockMap xmlns="http://schemas.microsoft.com/appx/2010/blockmap" '
                    'HashMethod="http://www.w3.org/2001/04/xmlenc#sha256">'
                    f'<File Name="payload.bin" Size="{len(original)}"><Block Hash="{digest}"/>'
                    '</File></BlockMap>')
        with tempfile.TemporaryDirectory(prefix='rpcs3-test-') as temp:
            root = Path(temp)
            with zipfile.ZipFile(root / 'bad.msix', 'w') as archive:
                archive.writestr('payload.bin', b'altered! payload')
                archive.writestr('AppxBlockMap.xml', blockmap)
            with self.assertRaisesRegex(RuntimeError, 'Block hash mismatch'):
                unpack_and_verify(root / 'bad.msix', root / 'layout')

    def test_rejects_zip_path_escape(self):
        with tempfile.TemporaryDirectory(prefix='rpcs3-test-') as temp:
            root = Path(temp)
            with zipfile.ZipFile(root / 'bad.msix', 'w') as archive:
                archive.writestr('../escaped.txt', b'bad')
            with self.assertRaisesRegex(RuntimeError, 'Unsafe package path'):
                unpack_and_verify(root / 'bad.msix', root / 'layout')
            self.assertFalse((root / 'escaped.txt').exists())

    def test_timeout_kills_only_its_owned_tree(self):
        with tempfile.TemporaryDirectory(prefix='rpcs3-test-') as temp:
            root = Path(temp)
            sentinel = root / 'escaped-child.txt'
            child = f'import time,pathlib;time.sleep(2);pathlib.Path({str(sentinel)!r}).write_text("escaped")'
            parent = ('import subprocess,sys,time;'
                      f'p=subprocess.Popen([sys.executable,"-c",{child!r}]);'
                      'print(p.pid,flush=True);time.sleep(30)')
            with ThreadPoolExecutor(max_workers=2) as pool:
                timed = pool.submit(run, [sys.executable, '-c', parent], root, root / 'timeout.log', 1)
                control = pool.submit(run, [sys.executable, '-c', 'import time;time.sleep(3);print("CONTROL_PASS")'],
                                      root, root / 'control.log', 10)
                timeout_result, control_result = timed.result(), control.result()
            self.assertTrue(timeout_result['timed_out'])
            self.assertEqual(timeout_result['exit_code'], 124)
            self.assertEqual(control_result['exit_code'], 0)
            self.assertIn('CONTROL_PASS', (root / 'control.log').read_text())
            self.assertFalse(sentinel.exists(), 'A child escaped the timed-out job')
            self.assertNotEqual(timeout_result['private_desktop'], control_result['private_desktop'])

    def test_private_desktop_and_job_are_observed_by_child(self):
        with tempfile.TemporaryDirectory(prefix='rpcs3-test-') as temp:
            root = Path(temp)
            result = run([sys.executable, Path(__file__).with_name('probe_isolation.py')],
                         root, root / 'isolation.log', 10)
            self.assertEqual(result['exit_code'], 0)
            text = (root / 'isolation.log').read_text()
            data = json.loads(text.splitlines()[0])
            self.assertTrue(data['in_job'])
            self.assertNotEqual(data['process_desktop'], data['input_desktop'])
            self.assertEqual(data['process_desktop'], result['private_desktop'])


if __name__ == '__main__':
    unittest.main()
