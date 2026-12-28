"""Automated local Steam DLL adaptation, IPC extraction, and ABI guard tool.

Usage examples:
  python tools/adapt_steam.py --steam-dir D:\\software\\steam
  python tools/adapt_steam.py --steam-dir D:\\software\\steam --bundle
  python tools/adapt_steam.py --steam-dir D:\\software\\steam --install
"""
from __future__ import annotations

import argparse
import bisect
import hashlib
import json
import pathlib
import re
import shutil
import struct
import sys
import tomllib

import pefile
from capstone import CS_ARCH_X86, CS_GRP_CALL, CS_GRP_JUMP, CS_MODE_64, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_REG_RIP

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
COMPAT_ROOT = REPO_ROOT / "compatibility" / "opensteamtool"
LEAF_ALLOWED = {"GetAppIDForCurrentPipe", "GetPipeClient"}
IPC_TARGETS = [
    ("IClientUser", 1, b".?AVIClientUserMap@@\0", "GetSteamID"),
    ("IClientUser", 1, b".?AVIClientUserMap@@\0", "GetAppOwnershipTicketExtendedData"),
    ("IClientUser", 1, b".?AVIClientUserMap@@\0", "RequestEncryptedAppTicket"),
    ("IClientUser", 1, b".?AVIClientUserMap@@\0", "GetEncryptedAppTicket"),
    ("IClientUtils", 4, b".?AVIClientUtilsMap@@\0", "GetAppID"),
    ("IClientUtils", 4, b".?AVIClientUtilsMap@@\0", "GetAPICallResult"),
]

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True


def fnv1a(name: str) -> int:
    result = 0x811C9DC5
    for byte in name.encode("ascii"):
        result = ((result ^ byte) * 0x1000193) & 0xFFFFFFFF
    return result


class PEAnalyzer:
    def __init__(self, path: pathlib.Path):
        raw = path.read_bytes()
        self.path = path
        self.sha256 = hashlib.sha256(raw).hexdigest()
        self.pe = pefile.PE(data=raw)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.image = self.pe.get_memory_mapped_image()
        self.exec_sections = [
            (s.VirtualAddress, s.get_data())
            for s in self.pe.sections
            if s.Characteristics & 0x20000000
        ]
        self.unwind = sorted(
            (e.struct.BeginAddress, e.struct.EndAddress, e.struct.UnwindData)
            for e in self.pe.DIRECTORY_ENTRY_EXCEPTION
        )
        self.starts = [row[0] for row in self.unwind]
        self._primary_cache: dict[int, int] = {}
        self.groups: dict[int, list[tuple[int, int, int]]] = {}
        for row in self.unwind:
            self.groups.setdefault(self.primary(row), []).append(row)

    def primary(self, row: tuple[int, int, int]) -> int:
        if row[0] in self._primary_cache:
            return self._primary_cache[row[0]]
        header = self.pe.get_data(row[2], 4)
        if (header[0] >> 3) & 4:
            chain_offset = row[2] + 4 + ((header[2] + 1) & ~1) * 2
            parent = struct.unpack("<III", self.pe.get_data(chain_offset, 12))
            res = self.primary(parent)
        else:
            res = row[0]
        self._primary_cache[row[0]] = res
        return res

    def owner(self, rva: int) -> tuple[int, int, int] | None:
        idx = bisect.bisect_right(self.starts, rva) - 1
        if idx >= 0 and rva < self.unwind[idx][1]:
            return self.unwind[idx]
        return None

    def fn_insns(self, start_rva: int) -> list:
        out = []
        for b, e, _ in self.groups[start_rva]:
            out.extend(md.disasm(self.image[b:e], b))
        return out

    def search_pattern(self, pattern_tokens: list[str]) -> list[int]:
        regex = b"".join(
            b"." if tok in ("?", "??") else re.escape(bytes.fromhex(tok))
            for tok in pattern_tokens
        )
        hits = []
        for sec_rva, data in self.exec_sections:
            for m in re.finditer(regex, data, flags=re.DOTALL):
                hits.append(sec_rva + m.start())
        return hits

    @staticmethod
    def mask_sig_from_bytes(
        raw_bytes: bytes,
        base_rva: int,
        mask_large_disp: bool = False,
        keep_tail_opcodes: int = 0,
    ) -> list[str]:
        tokens: list[str] = []
        consumed = 0
        for insn in md.disasm(raw_bytes, base_rva):
            encoded = [f"{b:02X}" for b in insn.bytes]
            if any(op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP for op in insn.operands):
                for off in range(insn.disp_offset, insn.disp_offset + insn.disp_size):
                    encoded[off] = "??"
            if mask_large_disp and insn.disp_size == 4 and any(
                op.type == X86_OP_MEM and op.mem.base != X86_REG_RIP and abs(op.mem.disp) >= 0x100
                for op in insn.operands
            ):
                for off in range(insn.disp_offset, insn.disp_offset + insn.disp_size):
                    encoded[off] = "??"
            if (insn.group(CS_GRP_CALL) or insn.group(CS_GRP_JUMP)) and any(
                op.type == X86_OP_IMM for op in insn.operands
            ):
                for off in range(insn.imm_offset, insn.imm_offset + insn.imm_size):
                    encoded[off] = "??"
            tokens.extend(encoded)
            consumed += insn.size
        if keep_tail_opcodes > 0 and consumed < len(raw_bytes):
            tail = raw_bytes[consumed:]
            for idx, b in enumerate(tail):
                tokens.append(f"{b:02X}" if idx < keep_tail_opcodes else "??")
        return tokens

    def find_rip_refs(self, target_rva: int) -> list[int]:
        hits = []
        for sec_rva, data in self.exec_sections:
            for m in re.finditer(
                rb"[\x48\x4c][\x8d\x8b][\x05\x0d\x15\x1d\x25\x2d\x35\x3d]....",
                data,
                re.DOTALL,
            ):
                rva = sec_rva + m.start()
                if rva + 7 + struct.unpack("<i", m[0][3:])[0] == target_rva:
                    hits.append(rva)
        return hits

    def string_at(self, rva: int) -> str | None:
        if rva < 0 or rva >= len(self.image):
            return None
        val = self.image[rva : rva + 300].split(b"\0", 1)[0]
        if 3 <= len(val) <= 250 and all(32 <= c < 127 or c in (9, 10, 13) for c in val):
            return val.decode("ascii")
        return None

    def make_unique_sig(self, rva: int) -> str:
        for size in (32, 48, 64, 96, 128):
            sig_bytes = self.image[rva : rva + size]
            hits = sum(data.count(sig_bytes) for _, data in self.exec_sections)
            if hits == 1:
                return sig_bytes.hex(" ").upper()
        raise RuntimeError(f"Could not find unique exact signature <= 128B at {rva:#x}")


def pick_latest_baseline(component: str) -> pathlib.Path:
    files = sorted(
        (COMPAT_ROOT / "pattern" / component).glob("*.toml"),
        key=lambda p: p.stat().st_mtime,
        reverse=True,
    )
    if not files:
        raise FileNotFoundError(f"No baseline TOML in {COMPAT_ROOT / 'pattern' / component}")
    return files[0]


def disambiguate_utlmemory_grow(cl: PEAnalyzer, candidates: list[int]) -> int:
    """Pick the CUtlMemory<AppId_t>::Grow instantiation (4-byte element stride)."""
    stride4 = []
    for rva in candidates:
        insns = cl.fn_insns(rva)
        has_r9_4 = any(i.mnemonic == "mov" and i.op_str == "r9d, 4" for i in insns)
        has_shl2 = any(i.mnemonic == "shl" and i.op_str == "rdx, 2" for i in insns)
        has_utl = any(
            (s := cl.string_at(i.address + i.size + op.mem.disp)) is not None and "utlmemory.h" in s
            for i in insns
            for op in i.operands
            if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP
        )
        if has_r9_4 and has_shl2 and has_utl:
            stride4.append(rva)
    if not stride4:
        raise RuntimeError(f"No 4-byte stride CUtlMemoryGrow candidate among {[hex(x) for x in candidates]}")
    # All 4-byte instantiations are semantically identical; pick lowest RVA for determinism.
    return min(stride4)


def resolve_patterns(component: str, an: PEAnalyzer, baseline_path: pathlib.Path) -> dict[str, int]:
    baseline = tomllib.loads(baseline_path.read_text(encoding="utf-8"))
    resolved: dict[str, int] = {}
    for _, entry in sorted(baseline.items(), key=lambda kv: kv[1]["name"]):
        name = entry["name"]
        old_rva = int(entry["rva"], 16)
        raw_sig = bytes.fromhex(entry["sig"])

        exact_hits = an.search_pattern(entry["sig"].split())
        if len(exact_hits) == 1:
            rva = exact_hits[0]
        else:
            def filter_valid(hits: list[int]) -> list[int]:
                out = []
                for h in hits:
                    row = an.owner(h)
                    if name in LEAF_ALLOWED and row is None:
                        if h % 16 == 0 and an.image[h - 1] == 0xCC:
                            out.append(h)
                    elif row is not None and row[0] == h and an.primary(row) == h:
                        out.append(h)
                return out

            valid_hits: list[int] = []
            for mask_disp, tail_n in ((False, 0), (False, 2), (True, 0), (True, 2)):
                cand = filter_valid(
                    an.search_pattern(an.mask_sig_from_bytes(raw_sig, old_rva, mask_disp, tail_n))
                )
                if len(cand) == 1 or (name == "CUtlMemoryGrow" and cand):
                    valid_hits = cand
                    break
                if cand and not valid_hits:
                    valid_hits = cand
            if len(valid_hits) == 1:
                rva = valid_hits[0]
            elif name == "CUtlMemoryGrow" and valid_hits:
                rva = disambiguate_utlmemory_grow(an, valid_hits)
            else:
                raise RuntimeError(
                    f"[{component}] Failed to uniquely resolve {name}: "
                    f"exact={len(exact_hits)}, valid_masked={[hex(x) for x in valid_hits[:8]]}"
                )

        # Final entry alignment / unwind check
        row = an.owner(rva)
        if name in LEAF_ALLOWED and row is None:
            assert rva % 16 == 0 and an.image[rva - 1] == 0xCC, f"Bad leaf entry: {name} {hex(rva)}"
        else:
            assert row is not None and row[0] == rva and an.primary(row) == rva, f"Not unwind root: {name} {hex(rva)}"
        resolved[name] = rva
    return resolved


def extract_ipc(cl: PEAnalyzer) -> tuple[dict[str, tuple[int, int]], list[dict]]:
    vtables: dict[str, tuple[int, int]] = {}
    for iface, iid, td_name, _ in IPC_TARGETS:
        if iface in vtables:
            continue
        name_rva = cl.image.find(td_name)
        assert name_rva != -1, f"RTTI TypeDescriptor not found: {td_name!r}"
        td_rva = name_rva - 16
        packed_td = struct.pack("<I", td_rva)
        col_rva = None
        pos = 0
        while True:
            idx = cl.image.find(packed_td, pos)
            if idx == -1:
                break
            pos = idx + 1
            cand = idx - 12
            if cand < 0:
                continue
            sig, off, cd_off, p_td, _, p_self = struct.unpack_from("<6I", cl.image, cand)
            if sig == 1 and off == 0 and cd_off == 0 and p_td == td_rva and p_self == cand:
                col_rva = cand
                break
        assert col_rva is not None, f"RTTI CompleteObjectLocator not found: {iface}"
        meta_ptr = cl.image.find(struct.pack("<Q", cl.base + col_rva))
        assert meta_ptr != -1, f"Vtable meta pointer not found: {iface}"
        vtables[iface] = (iid, meta_ptr + 8)

    records = []
    common_transports = set()
    for iface, iid, _, method in IPC_TARGETS:
        _, vtable_rva = vtables[iface]
        candidates = set()
        for m in re.finditer(b"\0" + re.escape(method.encode() + b"\0"), cl.image):
            for ref in cl.find_rip_refs(m.start() + 1):
                row = cl.owner(ref)
                if row:
                    candidates.add(cl.primary(row))
        matched = []
        for fn in sorted(candidates):
            ptr = struct.pack("<Q", cl.base + fn)
            for loc in [m.start() for m in re.finditer(re.escape(ptr), cl.image)]:
                if vtable_rva <= loc < vtable_rva + 400 * 8 and (loc - vtable_rva) % 8 == 0:
                    matched.append(((loc - vtable_rva) // 8, fn))
        assert len(matched) == 1, f"Expected unique vtable slot for {iface}.{method}, got {matched}"
        method_index, wrapper_rva = matched[0]
        insns = cl.fn_insns(wrapper_rva)

        # Find the first call preceded by loading both iface (r9) and method strings
        transport_call = None
        for idx_i, insn in enumerate(insns):
            if insn.mnemonic == "call" and insn.op_str.startswith("0x"):
                window = insns[max(0, idx_i - 10) : idx_i]
                seen = set()
                for w in window:
                    for op in w.operands:
                        if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP:
                            s = cl.string_at(w.address + w.size + op.mem.disp)
                            if s in (iface, method):
                                seen.add(s)
                if seen == {iface, method}:
                    transport_call = insn
                    break
        assert transport_call is not None, f"Transport call not found in {iface}.{method}"
        transport_rva = int(transport_call.op_str, 16)
        common_transports.add(transport_rva)

        request = [i for i in insns if i.address < transport_call.address]
        byte_app = None
        for idx_i, insn in enumerate(request):
            if insn.mnemonic == "call" and insn.op_str.startswith("0x"):
                window = request[max(0, idx_i - 4) : idx_i]
                if any(w.mnemonic == "mov" and w.op_str == "dl, 1" for w in window):
                    byte_app = int(insn.op_str, 16)
                    break
        assert byte_app is not None
        byte_calls = [i for i in request if i.mnemonic == "call" and i.op_str == hex(byte_app)]
        assert len(byte_calls) == 2
        bc2 = request.index(byte_calls[1])
        assert any(w.mnemonic == "mov" and w.op_str == f"dl, {iid}" for w in request[max(0, bc2 - 4) : bc2])

        after_hdr = [i for i in request if i.address > byte_calls[1].address]
        counts: dict[int, int] = {}
        for i in after_hdr:
            if i.mnemonic == "call" and i.op_str.startswith("0x"):
                t = int(i.op_str, 16)
                if t != byte_app:
                    counts[t] = counts.get(t, 0) + 1
        buf_app = max(counts, key=lambda k: counts[k])
        buf_calls = [i for i in after_hdr if i.mnemonic == "call" and i.op_str == hex(buf_app)]
        assert len(buf_calls) >= 3
        argc = len(buf_calls) - 3

        def imm32_before(call_insn) -> int:
            ci = request.index(call_insn)
            for w in reversed(request[max(0, ci - 8) : ci]):
                if w.mnemonic == "mov" and len(w.operands) == 2:
                    dst, src = w.operands
                    if dst.type == X86_OP_MEM and src.type == X86_OP_IMM and dst.size == 4:
                        return src.imm & 0xFFFFFFFF
            raise RuntimeError(f"No imm32 store before {hex(call_insn.address)}")

        func_hash = imm32_before(buf_calls[1])
        fencepost = imm32_before(buf_calls[-1])
        records.append({
            "interface": iface,
            "interface_id": iid,
            "vtable_rva": vtable_rva,
            "method": method,
            "method_index": method_index,
            "wrapper_rva": wrapper_rva,
            "funcHash": func_hash,
            "fencepost": fencepost,
            "argc": argc,
            "transport_rva": transport_rva,
        })
    assert len(common_transports) == 1, f"Inconsistent IPC transports: {[hex(x) for x in common_transports]}"
    return vtables, records


def run_abi_guards(ui: PEAnalyzer, ui_rvas: dict[str, int], cl: PEAnalyzer, cl_rvas: dict[str, int]) -> dict:
    checks = {}

    # 1. SteamUI RepeatedFieldUint32_Add must use 4-byte stride
    rf_insns = ui.fn_insns(ui_rvas["RepeatedFieldUint32_Add"])
    assert any("*4" in i.op_str for i in rf_insns), "RepeatedFieldUint32_Add missing 4-byte stride!"
    checks["RepeatedFieldUint32_Add"] = "PASS (4-byte stride)"

    # 2. SendCallbackToPipe must call GetPipeClient
    sc_insns = cl.fn_insns(cl_rvas["SendCallbackToPipe"])
    pipe_hex = hex(cl_rvas["GetPipeClient"])
    assert any(i.mnemonic == "call" and i.op_str == pipe_hex for i in sc_insns), (
        f"SendCallbackToPipe does not call GetPipeClient ({pipe_hex})"
    )
    checks["SendCallbackToPipe"] = f"PASS (calls GetPipeClient {pipe_hex})"

    # 3. BuildSpawnEnvBlock must still use 3-arg packed params ([rdx] + [rdx + 0x10])
    bse_insns = cl.fn_insns(cl_rvas["BuildSpawnEnvBlock"])[:40]
    reads_rdx0 = any("qword ptr [rdx]" in i.op_str for i in bse_insns)
    reads_rdx10 = any("qword ptr [rdx + 0x10]" in i.op_str for i in bse_insns)
    assert reads_rdx0 and reads_rdx10, (
        "ABI CHANGE DETECTED: BuildSpawnEnvBlock no longer reads [rdx] and [rdx + 0x10] in prologue!"
    )
    checks["BuildSpawnEnvBlock"] = "PASS (3-arg packed params: gameId=[rdx], overlayGameId=[rdx+0x10])"

    # 4. Native CNetPacket payload offset check (+0x10 ptr, +0x18 size)
    msg_cpp = cl.image.find(b"\\common\\msg.cpp\0")
    assert msg_cpp != -1, "Could not find common\\msg.cpp string for NetPacket ABI check"
    str_start = cl.image.rfind(b"\0", 0, msg_cpp) + 1
    pkt_ok = False
    for ref in cl.find_rip_refs(str_start):
        row = cl.owner(ref)
        if not row:
            continue
        fn_insns = cl.fn_insns(cl.primary(row))[:30]
        has_size18 = any("dword ptr [rcx + 0x18]" in i.op_str for i in fn_insns)
        has_data10 = any("qword ptr [rcx + 0x10]" in i.op_str for i in fn_insns)
        if has_size18 and has_data10:
            pkt_ok = True
            checks["NetPacketLayout"] = f"PASS (data=+0x10, size=+0x18 verified at {cl.primary(row):#x})"
            break
    assert pkt_ok, "ABI CHANGE DETECTED: could not confirm CNetPacket data=+0x10 / size=+0x18!"

    # 5. Check whether the new steamclient64.dll hash is registered in source headers
    net_hdr = (REPO_ROOT / "src/Steam/NetPacket.h").read_text(encoding="utf-8")
    env_hdr = (REPO_ROOT / "src/Steam/SpawnEnv.h").read_text(encoding="utf-8")
    checks["registered_in_NetPacket_h"] = cl.sha256 in net_hdr
    checks["registered_in_SpawnEnv_h"] = cl.sha256 in env_hdr
    return checks


def render_pattern_toml(component: str, filename: str, an: PEAnalyzer, rvas: dict[str, int]) -> str:
    lines = [
        f"# Exact {filename} SHA-256 {an.sha256}.",
        "# Generated and ABI-verified locally by tools/adapt_steam.py.",
        "",
    ]
    for name in sorted(rvas):
        rva = rvas[name]
        sig = an.make_unique_sig(rva)
        lines += [
            f"[0x{fnv1a(name):08X}]",
            f'name = "{name}"',
            f'rva = "0x{rva:X}"',
            f'sig = "{sig}"',
            "",
        ]
    return "\n".join(lines)


def render_ipc_toml(cl: PEAnalyzer, vtables: dict[str, tuple[int, int]], records: list[dict]) -> str:
    lines = [
        f"# Exact steamclient64.dll SHA-256 {cl.sha256}.",
        "# Extracted and verified locally from RTTI vtables and wrapper disassembly by tools/adapt_steam.py.",
        "",
    ]
    for iface in ("IClientUser", "IClientUtils"):
        iid, vtable_rva = vtables[iface]
        lines += [f"[{iface}]", f"interface_id = {iid}", f'vtable_rva = "0x{vtable_rva:X}"', ""]
        for rec in records:
            if rec["interface"] != iface:
                continue
            lines += [
                f'[{iface}.{rec["method"]}]',
                f'method_index = {rec["method_index"]}',
                f'funcHash = "0x{rec["funcHash"]:08X}"',
                f'wrapper_rva = "0x{rec["wrapper_rva"]:X}"',
                f'fencepost = "0x{rec["fencepost"]:08X}"',
                f'argc = {rec["argc"]}',
                "",
            ]
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--steam-dir", type=pathlib.Path, default=pathlib.Path(r"D:\software\steam"))
    parser.add_argument("--baseline-ui", type=pathlib.Path, default=None)
    parser.add_argument("--baseline-client", type=pathlib.Path, default=None)
    parser.add_argument("--out-dir", type=pathlib.Path, default=None, help="Write generated TOMLs under this opensteamtool root")
    parser.add_argument("--bundle", action="store_true", help="Write generated TOMLs into repo compatibility/opensteamtool")
    parser.add_argument("--install", action="store_true", help="Install generated TOMLs into <steam-dir>/opensteamtool")
    args = parser.parse_args()

    ui_path = args.steam_dir / "steamui.dll"
    cl_path = args.steam_dir / "steamclient64.dll"
    baseline_ui = args.baseline_ui or pick_latest_baseline("steamui")
    baseline_cl = args.baseline_client or pick_latest_baseline("steamclient")

    print(f"Analyzing {ui_path} (baseline {baseline_ui.name})...")
    ui = PEAnalyzer(ui_path)
    ui_rvas = resolve_patterns("steamui", ui, baseline_ui)

    print(f"Analyzing {cl_path} (baseline {baseline_cl.name})...")
    cl = PEAnalyzer(cl_path)
    cl_rvas = resolve_patterns("steamclient", cl, baseline_cl)
    vtables, ipc_records = extract_ipc(cl)
    abi = run_abi_guards(ui, ui_rvas, cl, cl_rvas)

    ui_toml = render_pattern_toml("steamui", "steamui.dll", ui, ui_rvas)
    cl_toml = render_pattern_toml("steamclient", "steamclient64.dll", cl, cl_rvas)
    ipc_toml = render_ipc_toml(cl, vtables, ipc_records)

    # Parse back to guarantee syntactic validity
    assert len(tomllib.loads(ui_toml)) == len(ui_rvas)
    assert len(tomllib.loads(cl_toml)) == len(cl_rvas)
    assert len(tomllib.loads(ipc_toml)) == 2

    outputs = {
        pathlib.Path("pattern/steamui") / f"{ui.sha256}.toml": ui_toml,
        pathlib.Path("pattern/steamclient") / f"{cl.sha256}.toml": cl_toml,
        pathlib.Path("ipc/steamclient") / f"{cl.sha256}.toml": ipc_toml,
    }

    destinations: list[pathlib.Path] = []
    if args.out_dir:
        destinations.append(args.out_dir)
    if args.bundle:
        destinations.append(COMPAT_ROOT)
    if args.install:
        destinations.append(args.steam_dir / "opensteamtool")

    for root in destinations:
        for rel, content in outputs.items():
            target = root / rel
            target.parent.mkdir(parents=True, exist_ok=True)
            if target.exists() and args.install and root == args.steam_dir / "opensteamtool":
                shutil.copy2(target, target.with_suffix(".toml.bak"))
            target.write_text(content, encoding="utf-8")
            print(f"Wrote {target}")

    summary = {
        "steamui_sha256": ui.sha256,
        "steamclient_sha256": cl.sha256,
        "ui_functions": len(ui_rvas),
        "client_functions": len(cl_rvas),
        "ipc_methods": len(ipc_records),
        "abi_guards": abi,
    }
    print(json.dumps(summary, indent=2))
    if not abi["registered_in_NetPacket_h"] or not abi["registered_in_SpawnEnv_h"]:
        print(
            "\nNOTE: This steamclient64.dll SHA-256 is not yet listed in src/Steam/NetPacket.h "
            "or src/Steam/SpawnEnv.h. Add it and rebuild before shipping a new DLL release.",
            file=sys.stderr,
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
