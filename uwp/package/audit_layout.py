"""Check packaged PE architecture, AppContainer flags and desktop DLL imports.

This is a static dependency check, not a substitute for WACK or Xbox execution.
"""
import json
import pathlib
import struct
import sys

layout = pathlib.Path(sys.argv[1]).resolve()
desktop = {"user32.dll", "gdi32.dll", "winmm.dll", "shell32.dll", "dbghelp.dll",
           "pdh.dll", "psapi.dll", "opengl32.dll", "vulkan-1.dll", "crypt32.dll"}
rows = []
errors = []
for path in sorted(layout.iterdir()):
    if path.suffix.lower() not in {".exe", ".dll"}:
        continue
    data = path.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    if data[pe:pe+4] != b"PE\0\0":
        errors.append(f"{path.name}: invalid PE header")
        continue
    machine, count = struct.unpack_from("<HH", data, pe+4)
    optional_size = struct.unpack_from("<H", data, pe+20)[0]
    optional = pe+24
    if machine != 0x8664 or struct.unpack_from("<H", data, optional)[0] != 0x20b:
        errors.append(f"{path.name}: expected x64 PE32+")
        continue
    flags = struct.unpack_from("<H", data, optional+70)[0]
    if path.suffix.lower() == ".exe" and not flags & 0x1000:
        errors.append(f"{path.name}: AppContainer flag is not set")
    sections = []
    for n in range(count):
        offset = optional+optional_size+n*40
        virtual_size, rva, raw_size, raw = struct.unpack_from("<IIII", data, offset+8)
        sections.append((rva, max(virtual_size, raw_size), raw))
    def file_offset(rva):
        for start, size, raw in sections:
            if start <= rva < start+size:
                return raw+rva-start
        raise ValueError(f"Invalid RVA {rva:#x}")
    imports = []
    import_rva = struct.unpack_from("<I", data, optional+120)[0]
    if import_rva:
        offset = file_offset(import_rva)
        while any(data[offset:offset+20]):
            name_rva = struct.unpack_from("<I", data, offset+12)[0]
            begin = file_offset(name_rva)
            name = data[begin:data.index(b"\0", begin)].decode("ascii").lower()
            imports.append(name)
            if name in desktop:
                errors.append(f"{path.name}: desktop DLL import {name}")
            if name.startswith(("msvcp", "vcruntime", "concrt", "vccorlib")) and not (layout/name).exists():
                errors.append(f"{path.name}: missing packaged CRT {name}")
            offset += 20
    rows.append({"file": path.name, "appcontainer": bool(flags & 0x1000), "imports": imports})
report = {"files": rows, "errors": errors}
(layout.parent/(layout.name+"-audit.json")).write_text(json.dumps(report, indent=2), encoding="utf-8")
for error in errors:
    print(error, file=sys.stderr)
if errors:
    raise SystemExit(1)
print(f"UWP_STATIC_IMPORTS_PASS: {len(rows)} x64 PE files")
