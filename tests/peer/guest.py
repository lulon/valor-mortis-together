"""Create an isolated guest profile and publish only its launcher export to the test."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from zlib import crc32

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from export import gvas, sample, tag, u32


def prepare(launcher, dest):
    with tempfile.TemporaryDirectory(prefix="VMCoop test guest ") as root:
        profile = Path(root) / "VMCoop/Profile"
        saves = profile / "Saved/SaveGames"
        saves.mkdir(parents=True)
        (profile / "Saved/Config/Windows").mkdir(parents=True)
        slot = sample()
        registry = gvas("SaveSlotRegistry", tag("SelectedSlotID", "IntProperty", u32(2)))
        (saves / "AutosaveRegistry.sav").write_bytes(registry)
        (saves / "Autosave2.sav").write_bytes(slot)
        (saves / "Autosave2.sig").write_bytes(u32(crc32(slot)))
        subprocess.run([str(launcher), "--export"], check=True, timeout=15,
                       env=dict(os.environ, LOCALAPPDATA=root))
        transfer = profile / "Transfer"
        status = (transfer / "status.txt").read_text()
        print(status.strip())
        if not status.startswith("ready slot=2 ") or "vigor=4.00 flasks=2.00" not in status:
            raise RuntimeError("Unexpected guest export")
        with dest.open("xb") as file:
            file.write((transfer / "character.vmb").read_bytes())


if __name__ == "__main__":
    prepare(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]))
