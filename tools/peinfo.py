"""Minimal PE header dump (no dependencies). Usage: python -I peinfo.py <file>"""
import struct, sys, hashlib, datetime, json

path = sys.argv[1]
data = open(path, "rb").read()
out = {"file": path, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}
e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
assert data[e_lfanew:e_lfanew + 4] == b"PE\0\0"
machine, nsec, ts, _, _, opt_size, chars = struct.unpack_from("<HHIIIHH", data, e_lfanew + 4)
out["machine"] = hex(machine)
out["machine_name"] = {0x14C: "i386 (x86, 32-bit)", 0x8664: "AMD64"}.get(machine, "?")
out["timestamp"] = datetime.datetime.fromtimestamp(ts, datetime.UTC).isoformat()
out["characteristics"] = hex(chars)
opt = e_lfanew + 24
magic = struct.unpack_from("<H", data, opt)[0]
out["opt_magic"] = hex(magic)
if magic == 0x10B:
    (linker_maj, linker_min) = struct.unpack_from("<BB", data, opt + 2)
    entry, = struct.unpack_from("<I", data, opt + 16)
    image_base, = struct.unpack_from("<I", data, opt + 28)
    sect_align, file_align = struct.unpack_from("<II", data, opt + 32)
    size_of_image, = struct.unpack_from("<I", data, opt + 56)
    subsystem, dllchars = struct.unpack_from("<HH", data, opt + 68)
    ndirs, = struct.unpack_from("<I", data, opt + 92)
    dirs = [struct.unpack_from("<II", data, opt + 96 + 8 * i) for i in range(ndirs)]
    out.update(linker=f"{linker_maj}.{linker_min}", entry_rva=hex(entry), image_base=hex(image_base),
               size_of_image=hex(size_of_image), subsystem=subsystem, dll_characteristics=hex(dllchars),
               aslr_dynamic_base=bool(dllchars & 0x40), nx_compat=bool(dllchars & 0x100),
               large_address_aware=bool(chars & 0x20))
names = ["export", "import", "resource", "exception", "security", "basereloc", "debug", "arch",
         "globalptr", "tls", "load_config", "bound_import", "iat", "delay_import", "clr", "reserved"]
out["data_dirs"] = {names[i]: [hex(a), hex(s)] for i, (a, s) in enumerate(dirs) if a or s}
sec_off = opt + opt_size
sections = []
for i in range(nsec):
    name, vsize, va, rsize, rptr = struct.unpack_from("<8sIIII", data, sec_off + 40 * i)
    ch, = struct.unpack_from("<I", data, sec_off + 40 * i + 36)
    blob = data[rptr:rptr + rsize]
    # Shannon entropy: high values (>7.2) in code sections suggest packing/encryption.
    import math
    ent = 0.0
    if blob:
        counts = [0] * 256
        for b in blob:
            counts[b] += 1
        ent = -sum(c / len(blob) * math.log2(c / len(blob)) for c in counts if c)
    sections.append({"name": name.rstrip(b"\0").decode(errors="replace"), "va": hex(va), "vsize": hex(vsize),
                     "raw_ptr": hex(rptr), "raw_size": hex(rsize), "chars": hex(ch), "entropy": round(ent, 3)})
out["sections"] = sections


def rva2off(rva):
    for s in sections:
        va, vs, rp = int(s["va"], 16), max(int(s["vsize"], 16), int(s["raw_size"], 16)), int(s["raw_ptr"], 16)
        if va <= rva < va + vs:
            return rva - va + rp
    return None


def cstr(off):
    end = data.index(b"\0", off)
    return data[off:end].decode(errors="replace")


imports = {}
imp_rva = dirs[1][0]
if imp_rva:
    off = rva2off(imp_rva)
    while True:
        oft, _, _, name_rva, ft = struct.unpack_from("<IIIII", data, off)
        if name_rva == 0:
            break
        dll = cstr(rva2off(name_rva))
        funcs = []
        thunk = rva2off(oft or ft)
        while thunk is not None:
            v, = struct.unpack_from("<I", data, thunk)
            if v == 0:
                break
            funcs.append(f"#ord{v & 0xFFFF}" if v & 0x80000000 else cstr(rva2off(v) + 2))
            thunk += 4
        imports[dll] = funcs
        off += 20
out["imports"] = {k: len(v) for k, v in imports.items()}
interesting = ("DirectInput8Create", "XInputGetState", "Direct3DCreate9", "GetAsyncKeyState", "GetKeyState",
               "CreateFileA", "CreateFileW", "QueryPerformanceCounter", "timeGetTime", "LoadLibraryA",
               "GetProcAddress", "IsDebuggerPresent", "WSAStartup", "socket", "DirectSoundCreate8")
out["notable_imports"] = sorted({f"{d}!{f}" for d, fs in imports.items() for f in fs if f in interesting})
json.dump(out, sys.stdout, indent=2)
if len(sys.argv) > 2:
    json.dump(imports, open(sys.argv[2], "w"), indent=1)
