"""Add a program-owned DDR3 segment to the MCP SDK linker layout."""

from pathlib import Path
import sys


def pcm_linker_script(sdk_script, address, payload_bytes, buffer_bytes=0):
    script = sdk_script.read_text().rstrip()
    header = "    data PT_LOAD FLAGS(6);"
    if script.count(header) != 1 or not script.endswith("}"):
        raise ValueError("Cannot extend SDK linker script for PCM DMA")
    script = script.replace(header, header + "\n    pcm PT_LOAD FLAGS(6);")
    script = script[:-1] + (
        f"    .pcm_dma {address:#010x} : {{ KEEP(*(.pcm_dma)) }} :pcm\n"
        f'    ASSERT(SIZEOF(.pcm_dma) == {payload_bytes}, "Bad PCM segment marker")\n'
    )
    if buffer_bytes:
        script += (
            "    .pcm_buffer ALIGN(128) (NOLOAD) : { KEEP(*(.pcm_buffer)) } :pcm\n"
            f'    ASSERT(SIZEOF(.pcm_buffer) == {buffer_bytes}, "Bad PCM buffer size")\n'
        )
    return script + "}\n"


if __name__ == "__main__":
    sdk_script, output = map(Path, sys.argv[1:])
    output.write_text(pcm_linker_script(sdk_script, 0x01000000, 1, 512 * 1024))
