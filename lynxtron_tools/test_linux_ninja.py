# Copyright 2026 The Lynxtron Authors. All rights reserved.
# Licensed under the Apache License Version 2.0 that can be found in the
# LICENSE file in the root directory of this source tree.
import contextlib
import io
import sys
import threading
import unittest
from unittest import mock

from lynxtron_tools import linux_ninja


class NinjaMonitorTest(unittest.TestCase):
    def test_memory_and_cpu_limits(self):
        self.assertEqual(linux_ninja.job_limit(4, 16000), 4)
        self.assertEqual(linux_ninja.job_limit(8, 8192), 3)
        self.assertEqual(linux_ninja.job_limit(4, 1024), 1)

    @unittest.skipUnless(sys.platform == "linux", "Reads Linux /proc")
    def test_reports_during_silent_step_and_preserves_failure(self):
        sampled = threading.Event()

        def output():
            yield "[1/2] CXX first.o\n"
            self.assertTrue(sampled.wait(timeout=5))
            yield "FAILED: second.o\n"

        log = io.StringIO()
        with (
            mock.patch.object(linux_ninja.subprocess, "Popen") as popen,
            mock.patch.object(linux_ninja.subprocess, "check_output", return_value=b"2"),
            mock.patch.object(linux_ninja, "report_processes", sampled.set),
            contextlib.redirect_stdout(log),
        ):
            ninja = popen.return_value.__enter__.return_value
            ninja.stdout = output()
            ninja.wait.return_value = 1
            self.assertEqual(linux_ninja.run(".", "app", interval=0.01), 1)

        text = log.getvalue()
        self.assertLess(text.index("[runner] ninja=1/2"), text.index("FAILED: second.o"))
        for field in ("cpu=", "ram_available=", "swap_used=", "disk_free="):
            self.assertIn(field, text)
        self.assertIn("ninja_exit=1", text)


if __name__ == "__main__":
    unittest.main()
