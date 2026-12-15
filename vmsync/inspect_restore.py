import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

exe = r"C:\Program Files (x86)\Steam\steamapps\common\Valor Mortis\ValorMortis\Binaries\Win64\ValorMortis-Win64-Shipping.exe"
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
