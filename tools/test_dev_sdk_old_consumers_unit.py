from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_dev_sdk_old_consumers as old

LIBC = Path("/work/sdk/lib/libc.so")
MAPS = "7f00-7f10 r-xp 00000000 08:02 42 %s\nsdk_c_provider: ok\n"


class ProgramCheck(unittest.TestCase):
    def test_success_with_the_replaced_library_passes(self):
        old.check_c_program(0, MAPS % LIBC, LIBC)

    def test_failure_missing_marker_or_another_libc_is_refused(self):
        for code, output in ((1, MAPS % LIBC), (0, "7f00-7f10 r-xp 00000000 08:02 42 %s\n" % LIBC),
                             (0, MAPS % "/other/lib/libc.so"), (0, "sdk_c_provider: ok\n")):
            with self.assertRaises(ValueError):
                old.check_c_program(code, output, LIBC)


if __name__ == "__main__":
    unittest.main()
