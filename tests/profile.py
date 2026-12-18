"""Run against the installed launcher and game files with disposable profiles."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class ProfileCopy(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="VMCoop test ")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.source = self.root / "ValorMortis/Saved/SaveGames"
        self.dest = self.root / "VMCoop/Profile/Saved/SaveGames"

    def prepare(self, expected=0):
        result = subprocess.run(
            [str(launcher), "--prepare"],
            env=dict(os.environ, LOCALAPPDATA=str(self.root)),
            capture_output=True,
            timeout=30,
        )
        self.assertEqual(result.returncode, expected, result.stderr)

    def test_seed_and_reuse(self):
        self.source.mkdir(parents=True)
        for name in ("Autosave0.sav", "Autosave0.sig", "Autosave0.bak",
                     "ignored.log", "steam_autocloud.vdf"):
            (self.source / name).write_bytes(b"solo")
        config = self.source.parent / "Config/Windows"
        config.mkdir(parents=True)
        (config / "Input.ini").write_bytes(b"settings")
        self.prepare()
        self.assertEqual({f.name for f in self.dest.iterdir()},
                         {"Autosave0.sav", "Autosave0.sig", "Autosave0.bak"})
        self.assertEqual((self.dest.parent / "Config/Windows/Input.ini").read_bytes(), b"settings")
        self.assertEqual((self.dest / "Autosave0.sav").read_bytes(), b"solo")
        (self.dest / "Autosave0.sav").write_bytes(b"coop")
        self.prepare()
        self.assertEqual((self.dest / "Autosave0.sav").read_bytes(), b"coop")
        self.assertEqual((self.source / "Autosave0.sav").read_bytes(), b"solo")

    def test_empty_profile(self):
        self.prepare()
        self.assertTrue(self.dest.is_dir())
        self.assertFalse(self.source.exists())

    def test_incomplete_profile(self):
        self.dest.parent.mkdir(parents=True)
        self.prepare(expected=1)
        self.assertFalse(self.dest.exists())


if __name__ == "__main__":
    launcher = Path(sys.argv.pop(1)).resolve(strict=True)
    unittest.main()
