"""Generate ABI-preserving x64 MSVC thunks from the shared lazy import list."""
import pathlib
import re
import sys

source = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8")
names = re.findall(r"^\s*X\(\w+,\s*(\w+),\s*\w+\)", source, re.MULTILINE)
if not names or len(names) != len(set(names)):
    raise SystemExit("Invalid lazy import list")
lines = ["; Generated from uwp_lazyimports.c. Do not edit.", "OPTION CASEMAP:NONE", "EXTERN uwp_lazy_resolve:PROC"]
lines += [f"EXTERN uwp_lazy_{name}:BYTE" for name in names]
lines += [".code"]
for name in names:
    lines += [
        f"PUBLIC {name}", f"{name} PROC FRAME",
        "    sub rsp, 88h", "    .allocstack 88h", "    .endprolog",
        f"    mov rax, QWORD PTR [uwp_lazy_{name} + 24]",
        "    test rax, rax", f"    jnz ready_{name}",
        "    mov QWORD PTR [rsp + 20h], rcx", "    mov QWORD PTR [rsp + 28h], rdx",
        "    mov QWORD PTR [rsp + 30h], r8", "    mov QWORD PTR [rsp + 38h], r9",
        "    movdqu XMMWORD PTR [rsp + 40h], xmm0", "    movdqu XMMWORD PTR [rsp + 50h], xmm1",
        "    movdqu XMMWORD PTR [rsp + 60h], xmm2", "    movdqu XMMWORD PTR [rsp + 70h], xmm3",
        f"    lea rcx, uwp_lazy_{name}", "    call uwp_lazy_resolve",
        "    movdqu xmm0, XMMWORD PTR [rsp + 40h]", "    movdqu xmm1, XMMWORD PTR [rsp + 50h]",
        "    movdqu xmm2, XMMWORD PTR [rsp + 60h]", "    movdqu xmm3, XMMWORD PTR [rsp + 70h]",
        "    mov rcx, QWORD PTR [rsp + 20h]", "    mov rdx, QWORD PTR [rsp + 28h]",
        "    mov r8, QWORD PTR [rsp + 30h]", "    mov r9, QWORD PTR [rsp + 38h]",
        f"ready_{name}:", "    add rsp, 88h", "    jmp rax", f"{name} ENDP",
    ]
lines += ["END", ""]
pathlib.Path(sys.argv[2]).write_text("\n".join(lines), encoding="ascii")
