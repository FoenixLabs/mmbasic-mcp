# References

This directory holds reference documents and the source files for generated BASIC documentation:

- `hardware/` — Foenix hardware reference manuals:
  - [A2560K_Gen1_K25_Hardware_Reference.pdf](hardware/A2560K_Gen1_K25_Hardware_Reference.pdf)
  - [A2560Me_Hardware_Reference.pdf](hardware/A2560Me_Hardware_Reference.pdf)
- `os/` — Foenix/MCP OS manuals and API references.
- `manual/` — Source files for the generated MMBasic Language Reference PDF ([output/pdf/MMBasic-Language-Reference-Foenix-MCP.pdf](../output/pdf/MMBasic-Language-Reference-Foenix-MCP.pdf)):
  - `previous.md` — Base guide chapters and prose.
  - `program-data.ref`, `flow-storage.ref`, `numbers-text.ref`, `buffers-system.ref`, `audio.ref`, `graphics.ref`, `networking.ref` — Command, function, and syntax reference fragments.
  - `inventory.json` — Reference inventory metadata.
  - `style.css` and `fonts/` — Print layout stylesheet and bundled fonts.

## Rebuilding the Language Reference PDF

Install the Node.js dependencies once in `scripts/`, then run `make manual`:

```sh
npm --prefix scripts install
make manual
```

By default, `scripts/build-reference.cjs` uses `CHROMIUM_PATH` if set, `/usr/bin/chromium` if present, or Playwright's managed Chromium (install with `npx --prefix scripts playwright install chromium` if no system Chromium is available). Intermediate HTML and layout files are written to `build/manual/`.
