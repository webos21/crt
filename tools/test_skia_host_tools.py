"""Build-host tool pinning for a reused Skia checkout."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_skia


class SkiaHostPythonTests(unittest.TestCase):
    def test_windows_launcher_is_idempotent_and_repairs_duplicate_paths(self):
        rule = r'  command = "$shell python3 \"$rm_py\" \"{{output}}\" && $ar rcs {{output}}"' + '\n'
        launcher = 'C:/HOSTED~1/Python/arm64/python3.exe'
        expected = rule.replace('python3', launcher)
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)
            toolchain = source / 'gn/toolchain/BUILD.gn'
            toolchain.parent.mkdir(parents=True)
            toolchain.write_text(rule, encoding='utf-8')
            with patch.object(build_skia, 'windows_short_path', return_value=launcher.replace('/', '\\')):
                build_skia.pin_gcc_toolchain_python(source, launcher)
                self.assertEqual(expected, toolchain.read_text(encoding='utf-8'))
                first_pin = toolchain.stat().st_mtime_ns
                build_skia.pin_gcc_toolchain_python(source, launcher)
                self.assertEqual(first_pin, toolchain.stat().st_mtime_ns)
                toolchain.write_text(expected.replace('python3.exe', launcher + '.exe'), encoding='utf-8')
                build_skia.pin_gcc_toolchain_python(source, launcher)
                self.assertEqual(expected, toolchain.read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
