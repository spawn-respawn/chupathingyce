"""Exercise production HDR and BC7 paths offscreen."""
import os
import platform
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from metal_paths import ROOT


@unittest.skipUnless(platform.system() == "Darwin", "Metal requires macOS")
class MetalGPUFormatTest(unittest.TestCase):
    def run_probe(self, option):
        with tempfile.TemporaryDirectory(prefix="metal-hdr-") as folder:
            probe = Path(folder) / "probe"
            subprocess.run(
                [sys.executable, "-c",
                 "from pathlib import Path; import sys; "
                 "from tools.metal_draw_benchmark import build_probe; build_probe(Path(sys.argv[1]))",
                 str(probe)],
                cwd=ROOT, check=True, timeout=120,
            )
            result = subprocess.run([str(probe), option], env={**os.environ, "MTL_DEBUG_LAYER": "1"},
                                    capture_output=True, text=True, timeout=30)
            if result.returncode == 77:
                self.skipTest("Metal device or requested texture format unavailable")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertNotIn("validation error", result.stderr.lower())
            return result.stdout

    def test_hdr_scene(self):
        output = self.run_probe("--hdr")
        self.assertIn("HDR scene: additive color", output)
        self.assertIn("EDR output: float drawable setup", output)

    def test_bc7_mip_sampling(self):
        self.assertIn("BC7 upload and sampling passed", self.run_probe("--bc7"))
