from hashlib import sha256

import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

exe = r"C:\Program Files (x86)\Steam\steamapps\common\Valor Mortis\ValorMortis\Binaries\Win64\ValorMortis-Win64-Shipping.exe"
digest = sha256()
with open(exe, "rb") as game:
    for block in iter(lambda: game.read(1024 * 1024), b""):
        digest.update(block)
if digest.hexdigest() != "d5a30971d14c826a3ba35c75966a08b6ec329b76b40c7793ef701ce12a94799b":
    raise SystemExit("Unsupported game executable. Skipping build-specific disassembly.")
pe = pefile.PE(exe, fast_load=True)
decoder = Cs(CS_ARCH_X86, CS_MODE_64)

# These RVAs are derived from addresses in the same object dump and the
# matching launch's FName::ToString address recorded in docs/NOTES.md.
for name, rva in (("PostLoadActorData", 0x5DFA60), ("TryLoadData", 0x5B2060)):
    offset = pe.get_offset_from_rva(rva)
    with open(exe, "rb") as game:
        game.seek(offset)
        code = game.read(0x180)
    print(f"\n{name}: imagebase=0x{pe.OPTIONAL_HEADER.ImageBase:X} RVA=0x{rva:X} fileoff=0x{offset:X}")
    for instruction in decoder.disasm(code, pe.OPTIONAL_HEADER.ImageBase + rva):
        print(f"{instruction.address:016X}  {instruction.mnemonic:8} {instruction.op_str}")
