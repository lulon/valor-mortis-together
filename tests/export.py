"""Offline export tests against a temporary tagged save, without loading a world."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from zlib import crc32


def u32(n):
    return struct.pack("<I", n)


def name(s):
    return u32(len(s) + 1) + s.encode() + b"\0"


def tag(key, kind, value, *children, flag=0):
    types = name(kind) + u32(len(children))
    if kind == "StructProperty":
        types = name(kind) + u32(1) + name(children[0]) + u32(1) + name(children[1]) + u32(0)
    else:
        types += b"".join(name(c) + u32(0) for c in children)
    return name(key) + types + u32(len(value)) + bytes([flag]) + value


def gvas(kind, fields):
    prefix = b"GVAS" + struct.pack("<IIIHHHI", 3, 522, 1018, 5, 7, 3, 0x80000000 | 37147)
    return (prefix + name("++depot+Release") + u32(3) + u32(0) +
            name("/Script/MinotaurCore." + kind) + b"\0" + fields + name("None") + u32(0))


def sample(more=()):
    pairs = [("HealingFlasks", 2), ("VigorLevel", 4), ("PlayerCharacterLevel", 7),
             ("HeadshotDamageMultiplier", 1), *more]
    attributes = u32(0) + u32(len(pairs)) + b"".join(name(k) + struct.pack("<f", v) for k, v in pairs)
    actor = bytes(range(150))
    player = (tag("ActorData", "ArrayProperty", u32(len(actor)) + actor, "ByteProperty") +
              tag("AttributeData", "MapProperty", attributes, "StrProperty", "FloatProperty") +
              tag("bHasSaveData", "BoolProperty", b"", flag=16) + name("None"))
    return gvas("MTSaveGame", tag("PlayerData", "StructProperty", player,
                                  "SerializedSaveData", "/Script/MinotaurCore") +
                tag("InventoryData", "StructProperty", name("None"),
                    "InventorySaveData", "/Script/MinotaurCore"))

class Export(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="VMCoop export ")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        profile = self.root / "VMCoop/Profile"
        self.dest = profile / "Transfer"
        self.saves = profile / "Saved/SaveGames"
        self.saves.mkdir(parents=True)
        (profile / "Saved/Config/Windows").mkdir(parents=True)
        registry = gvas("SaveSlotRegistry", tag("SelectedSlotID", "IntProperty", u32(2)))
        (self.saves / "AutosaveRegistry.sav").write_bytes(registry)

    def export(self, data, ok=True, valid_crc=True):
        (self.saves / "Autosave2.sav").write_bytes(data)
        (self.saves / "Autosave2.sig").write_bytes(u32(crc32(data) if valid_crc else 0))
        (self.saves / "Autosave0.sav").write_bytes(b"newer, wrong slot")
        result = subprocess.run([str(launcher), "--export"], capture_output=True, timeout=15,
                                env=dict(os.environ, LOCALAPPDATA=str(self.root)))
        self.assertEqual(result.returncode, 0 if ok else 1, result.stderr)
        status = (self.dest / "status.txt").read_text()
        self.assertTrue(status.startswith("ready slot=2 " if ok else "unavailable "), status)
        self.assertEqual((self.saves / "Autosave2.sav").read_bytes(), data)
        return status

    def test_selected_slot(self):
        status = self.export(sample())
        self.assertIn("attributes=3 ambiguous=1", status)
        self.assertIn("level=7.00 vigor=4.00 flasks=2.00", status)
        blob = (self.dest / "character.vmb").read_bytes()
        self.assertEqual(blob[:7], b"VMSY\1\0\1")
        self.assertEqual(blob[7:11], u32(len(blob) - 15))
        self.assertEqual(blob[128:278], bytes(range(150)))
        self.assertIn(b"FlasksAttributeSet::HealingFlasks", blob)
        self.assertEqual(blob[-4:], u32(crc32(blob[:-4])))
        self.assertEqual((self.dest / "inventory.bin").read_bytes(), name("None"))

    def test_invalid_input_never_becomes_ready(self):
        self.export(sample())
        previous = (self.dest / "character.vmb").read_bytes()
        self.export(sample(), False, valid_crc=False)
        self.export(sample()[:-1], False)
        self.export(sample([("VigorLevel", 2)]), False)
        self.export(sample([("ExpPoints", float("nan"))]), False)
        self.export(sample().replace(u32(150) + bytes(range(8)),
                                     u32(0xffffffff) + bytes(range(8))), False)
        self.assertEqual((self.dest / "character.vmb").read_bytes(), previous)


if __name__ == "__main__":
    launcher = Path(sys.argv.pop(1)).resolve(strict=True)
    unittest.main()
