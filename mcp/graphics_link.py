"""Reserve PGZ-owned graphics memory in the display engines' memory banks."""
from pathlib import Path
import sys


def reserve(script, label, address, capacity):
    header = "    data PT_LOAD FLAGS(6);"
    assert script.count(header) == 1 and script.rstrip().endswith("}")
    script = script.replace(header, header + f"\n    {label} PT_LOAD FLAGS(6);")
    return script.rstrip()[:-1] + (
        f"    .{label}_marker {address:#010x} : {{ KEEP(*(.{label}_marker)) }} :{label}\n"
        f'    ASSERT(SIZEOF(.{label}_marker) == 1, "Missing {label} segment marker")\n'
        f"    .{label}_memory ALIGN(32) (NOLOAD) : {{ KEEP(*(.{label}_memory)) }} :{label}\n"
        f'    ASSERT(SIZEOF(.{label}_memory) <= {capacity}, "{label} segment too large")\n'
        "}\n"
    )


sdk, output = map(Path, sys.argv[1:3])
gen1 = sys.argv[3] == "1"
script = reserve(sdk.read_text(), "gfx", 0x03000000 if gen1 else 0x02000000, 0x800000)
script = reserve(script, "game", 0x00500000 if gen1 else 0x02800000, 0x300000 - 32)
output.write_text(script)
