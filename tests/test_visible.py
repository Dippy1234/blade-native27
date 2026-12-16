import subprocess
import unittest

class VisibleSurvey(unittest.TestCase):
    def test_firmware_display_and_timeout(self):
        subprocess.run(['clang','-Wall','-Wextra','-Werror','-O2','-fshort-wchar',
                        'tests/visible.c','-o','build/test-visible'],check=True)
        subprocess.run(['build/test-visible'],check=True,timeout=5)
