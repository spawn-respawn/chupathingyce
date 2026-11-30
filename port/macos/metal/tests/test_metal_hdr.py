"""Exercise production Metal HDR blending and pre-HUD tone mapping offscreen."""
import os
import platform
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from metal_paths import ROOT


@unittest.skipUnless(platform.system() == "Darwin", "Metal requires macOS")
class MetalHDRTest(unittest.TestCase):
    def test_hdr_scene(self):
        with tempfile.TemporaryDirectory(prefix="metal-hdr-") as folder:
            probe = Path(folder) / "probe"
            subprocess.run(
                [sys.executable, "-c",
                 "from pathlib import Path; import sys; "
                 "from tools.metal_draw_benchmark import build_probe; build_probe(Path(sys.argv[1]))",
                 str(probe)],
                cwd=ROOT, check=True, timeout=120,
            )
            result = subprocess.run([str(probe), "--hdr"], env={**os.environ, "MTL_DEBUG_LAYER": "1"},
                                    capture_output=True, text=True, timeout=30)
            if result.returncode == 77:
                self.skipTest("No Metal device")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertNotIn("validation error", result.stderr.lower())
            self.assertIn("HDR scene: additive color", result.stdout)
            self.assertIn("EDR output: float drawable setup", result.stdout)
