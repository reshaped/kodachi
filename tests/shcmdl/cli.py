"""Inspect SHCMDL's intermediate trees, symbols and register assignments."""

from __future__ import annotations

from pathlib import Path
from struct import pack, unpack_from
import tempfile
from typing import Any

from pipeline import RELEASES, CMN_FRT, CMN_MDL, ERROR, FATAL, OK, WARN, Stage, cmn_field, make_request

# .ilb opcodes and type masks used by the binary stream verifiers.
IL_FILE, IL_E_FILE, IL_FUNC, IL_ASM = 0x00, 0x01, 0x04, 0x05
IL_BLOCK, IL_E_BLOCK, IL_EMPTY, IL_SWITCH = 0x08, 0x09, 0x0F, 0x10
IL_IF, IL_FOR, IL_WHILE, IL_DO = 0x12, 0x14, 0x16, 0x17
IL_BREAK, IL_CONTINUE, IL_GOTO, IL_GLABEL = 0x19, 0x1A, 0x1B, 0x1C
IL_CLABEL, IL_DLABEL, IL_CALL, IL_QUALIFY = 0x1D, 0x1E, 0x30, 0x34
IL_B_QUALIFY, IL_PRI, IL_PRD, IL_POI, IL_POD = 0x35, 0x38, 0x39, 0x3C, 0x3D
IL_A_ADD, IL_A_SUB, IL_A_MUL, IL_A_DIV = 0x50, 0x51, 0x54, 0x56
IL_ASSIGN, IL_COMMA, IL_NULL, IL_ID, IL_CONST = 0x5F, 0x6C, 0x6F, 0x70, 0x71
IL_ARG, IL_E_ARG = 0x78, 0x79

EMPTY_OPS = {
    IL_FILE, IL_E_FILE, IL_E_BLOCK, IL_EMPTY, IL_IF, IL_FOR, IL_WHILE, IL_DO,
    IL_BREAK, IL_CONTINUE, IL_NULL, IL_ARG, IL_E_ARG,
}
SYMX_OPS = {
    IL_FUNC, IL_BLOCK, IL_SWITCH, IL_GOTO, IL_GLABEL, IL_CLABEL, IL_DLABEL,
    IL_ID,
}
FR0_OPS = {IL_ID, IL_COMMA, IL_ASSIGN, IL_A_ADD, IL_A_SUB, IL_A_MUL, IL_A_DIV}

SYM_INLINE_EXPANDED = 0x01
SYM_ADDRESS_TAKEN = 0x02
SPLIT_COPY = 0x08
SPLIT_FIELDS = 0x10


def _read_type_spec(blob: bytes, pos: int) -> tuple[int, int, int]:
    ty = blob[pos]
    pos += 1
    agg_size = 0
    if (ty & 0xF0) in (0x60, 0x70, 0x80, 0x90):
        agg_size, = unpack_from("<i", blob, pos)
        pos += 4
    return ty, agg_size, pos


def parse_ilb(blob: bytes) -> list[dict[str, Any]]:
    """Deserialize every preorder .ilb record and assert exact framing to EOF."""
    pos = 0
    nodes: list[dict[str, Any]] = []
    while pos < len(blob):
        op = blob[pos]
        pos += 1
        rec: dict[str, Any] = {"op": op}
        if op in EMPTY_OPS:
            pass
        elif op in SYMX_OPS:
            rec["symx"], = unpack_from("<h", blob, pos)
            pos += 2
        elif op == IL_ASM:
            rec["val"], rec["val2"] = unpack_from("<ii", blob, pos)
            pos += 8
        elif op == IL_CALL:
            rec["type"], rec["val"], pos = _read_type_spec(blob, pos)
            rec["param_count"], rec["call_flags"] = unpack_from("<bB", blob, pos)
            pos += 2
        elif op == IL_QUALIFY:
            rec["type"], rec["val"], pos = _read_type_spec(blob, pos)
            rec["offset"], = unpack_from("<i", blob, pos)
            pos += 4
        elif op == IL_B_QUALIFY:
            rec["type"], rec["val"], pos = _read_type_spec(blob, pos)
            rec["offset"], rec["boff"], rec["bsiz"] = unpack_from("<iBB", blob, pos)
            pos += 6
        elif op in (IL_PRI, IL_PRD, IL_POI, IL_POD):
            rec["type"], _, pos = _read_type_spec(blob, pos)
            rec["stride"], = unpack_from("<i", blob, pos)
            pos += 4
        elif op == IL_CONST:
            ty, _, pos = _read_type_spec(blob, pos)
            rec["type"] = ty
            u_ty = ty & 0xFC
            if u_ty == 0x40:
                rec["base_symx"], = unpack_from("<h", blob, pos)
                pos += 2
            if u_ty == 0x30:
                rec["val"], rec["val2"] = unpack_from("<ii", blob, pos)
                pos += 8
            elif u_ty == 0x38:
                rec["val"], rec["val2"], rec["val3"] = unpack_from("<iii", blob, pos)
                pos += 12
            else:
                rec["val"], = unpack_from("<i", blob, pos)
                pos += 4
        else:
            rec["type"], rec["val"], pos = _read_type_spec(blob, pos)

        rec["filn"], rec["line"], rec["listno"] = unpack_from("<hHh", blob, pos)
        pos += 6
        if op == IL_ID:
            rec["lreg"], = unpack_from("<h", blob, pos)
            pos += 2
        if op in (IL_BLOCK, IL_E_BLOCK):
            rec["block_flags"] = blob[pos]
            pos += 1
        if op in FR0_OPS:
            rec["fr0set"], = unpack_from("<b", blob, pos)
            pos += 1
        nodes.append(rec)

    assert pos == len(blob)
    assert nodes and nodes[0]["op"] == IL_FILE and nodes[-1]["op"] == IL_E_FILE
    return nodes


def parse_reg(blob: bytes) -> list[dict[str, Any]]:
    """Deserialize .reg per-function blocks (header, logical register rows, trailer)."""
    pos = 0
    funcs: list[dict[str, Any]] = []
    while pos < len(blob):
        func_symx, no_alloc, no_opt = unpack_from("<hBB", blob, pos)
        pos += 4
        entries: list[dict[str, Any]] = []
        while True:
            lregno, = unpack_from("<h", blob, pos)
            if lregno == 0:
                end_marker, trail_symx = unpack_from("<hh", blob, pos)
                pos += 4
                assert end_marker == 0 and trail_symx == func_symx
                break
            phys, out_type, sym_cnt = unpack_from("<hBh", blob, pos + 2)
            pos += 7
            assert sym_cnt >= 0
            syms = list(unpack_from(f"<{sym_cnt}h", blob, pos)) if sym_cnt else []
            pos += 2 * sym_cnt
            range_cnt, = unpack_from("<H", blob, pos)
            pos += 2
            ranges: list[tuple[int, int]] = []
            for _ in range(range_cnt):
                st, en = unpack_from("<ii", blob, pos)
                pos += 8
                assert 1 <= st <= en, (st, en)
                ranges.append((st, en))
            entries.append({
                "lregno": lregno,
                "phys": phys,
                "type": out_type,
                "syms": syms,
                "ranges": ranges,
            })
        funcs.append({
            "func_symx": func_symx,
            "no_alloc": no_alloc,
            "no_opt": no_opt,
            "entries": entries,
        })
    assert pos == len(blob)
    return funcs


def parse_sym(blob: bytes, has_extra: bool) -> dict[int, dict[str, Any]]:
    """Deserialize every .sym record indexed by 1-based symx."""
    pos = 0
    table: dict[int, dict[str, Any]] = {}
    while pos < len(blob):
        symx, sclass = unpack_from("<hb", blob, pos)
        pos += 3
        internal_no = 0
        if sclass in (3, 4, 9, 11):
            internal_no, = unpack_from("<h", blob, pos)
            pos += 2
        name_len = blob[pos]
        pos += 1
        name = blob[pos : pos + name_len].decode("ascii", errors="replace")
        pos += name_len
        ty = blob[pos]
        pos += 1
        size = 0
        if (ty & 0xE0) >= 0x60:
            size, = unpack_from("<i", blob, pos)
            pos += 4
        has_init, fn_flags, attr = unpack_from("<BBB", blob, pos)
        pos += 3
        extra_flags = 0
        if has_extra:
            extra_flags = blob[pos]
            pos += 1
        sec_id, reg_hint = unpack_from("<hb", blob, pos)
        pos += 3
        if sclass in (1, 3) and (ty & 0xF8) == 0x48:
            ret_ty = blob[pos]
            pos += 1
            if (ret_ty & 0xE0) >= 0x60:
                pos += 4
            _proto_cnt, nparams = unpack_from("<Bb", blob, pos)
            pos += 2 + 3 * nparams
            nlabels, = unpack_from("<h", blob, pos)
            pos += 2 + 2 * nlabels
        if (fn_flags & 0x10) != 0:
            iopts = blob[pos]
            pos += 1
            if (iopts & 0x02) != 0:
                pos += 2 if (iopts & 0x04) != 0 else 4
            if (iopts & 0x01) != 0:
                pos += 4
        if sclass == 10:
            nchildren, = unpack_from("<h", blob, pos)
            pos += 2 + 2 * nchildren
            nmembers, = unpack_from("<h", blob, pos)
            pos += 2 + 3 * nmembers
        if sclass == 9:
            pos += 4
        table[symx] = {
            "symx": symx,
            "sclass": sclass,
            "internal_no": internal_no,
            "name": name,
            "type": ty,
            "size": size,
            "has_init": has_init,
            "fn_flags": fn_flags,
            "attr": attr,
            "extra_flags": extra_flags,
            "sec_id": sec_id,
            "reg_hint": reg_hint,
        }
    assert pos == len(blob)
    return table


def parse_swi(blob: bytes) -> list[dict[str, Any]]:
    """Deserialize .swi dispatch tables."""
    pos = 0
    tables: list[dict[str, Any]] = []
    while pos < len(blob):
        sw_no, has_def = unpack_from("<hb", blob, pos)
        pos += 3
        def_lbl = 0
        if has_def != 0:
            def_lbl, = unpack_from("<h", blob, pos)
            pos += 2
        case_cnt, = unpack_from("<h", blob, pos)
        pos += 2
        cases: list[tuple[int, int]] = []
        for _ in range(case_cnt):
            val, lbl = unpack_from("<ih", blob, pos)
            pos += 6
            cases.append((val, lbl))
        tables.append({
            "switch_no": sw_no,
            "has_default": has_def,
            "default_label": def_lbl,
            "cases": cases,
        })
    assert pos == len(blob)
    return tables


def check(build: Path, release: str) -> None:
    version = RELEASES[release].number
    frt = Stage(build, "shcfrt", release)
    mdl = Stage(build, "shcmdl", release)
    has_extra = version >= 5101

    def run_pipeline(
        source: bytes,
        *args: str,
        extra_tail: bytes = b"",
        unlink_ila: bool = False,
        status: int = OK,
    ) -> dict[str, Any]:
        """Run SHCPRM -> SHCFRT -> SHCMDL in a fresh mdl-* scratch directory."""
        with tempfile.TemporaryDirectory(prefix="mdl-") as directory:
            work = Path(directory)
            (work / "a.c").write_bytes(source)
            request, cmn_path = make_request(build, work, release, ["a.c", *args])
            frt.run(work, request)

            cmn_before = cmn_path.read_bytes()
            phase_off = cmn_field(release, cmn_before, "phase_mode")
            assert unpack_from("<I", cmn_before, phase_off) == (CMN_FRT,)

            sym_files = list((work / "tmp").glob("*.sym"))
            swi_files = list((work / "tmp").glob("*.swi"))
            ila_files = list((work / "tmp").glob("*.ila"))
            assert len(sym_files) == 1 and len(swi_files) == 1 and len(ila_files) == 1
            sym_before = sym_files[0].read_bytes()
            swi_before = swi_files[0].read_bytes()

            if extra_tail:
                cmn_path.write_bytes(cmn_before + extra_tail)
            if unlink_ila:
                ila_files[0].unlink()

            mdl.run(work, request, status=status)
            cmn_after = cmn_path.read_bytes()
            if status in (OK, WARN, ERROR):
                assert cmn_after[:2] == cmn_before[:2]
                assert unpack_from("<I", cmn_after, phase_off) == (CMN_MDL,)
                if extra_tail:
                    assert cmn_after.endswith(extra_tail)
            else:
                assert cmn_after == cmn_before + extra_tail

            assert not list((work / "tmp").glob("*.tmp"))
            assert not list(work.glob("*.tmp"))

            outputs = {
                f.suffix: f.read_bytes()
                for f in (work / "tmp").iterdir()
                if f.is_file() and f.suffix != ".cmn"
            }
            return {
                "out": outputs,
                "sym_before": sym_before,
                "swi_before": swi_before,
                "cmn_before": cmn_before,
                "cmn_after": cmn_after,
            }

    # 1. With -optimize=0 and nothing to expand, process_function_expressions_only
    # takes each function. It folds the constants and writes an empty .reg. The
    # request keeps its trailing bytes.
    tail = b"\x1a\x00MDL_TRAILING_TAIL\n\xff"
    run_a = run_pipeline(
        b"int add_fold(int x) { return (x + 0) + (18 + 24); }\n",
        "-cpu=sh2",
        "-optimize=0",
        extra_tail=tail,
    )
    assert run_a["out"].get(".reg", b"") == b""
    nodes_a = parse_ilb(run_a["out"][".ilb"])
    consts_a = [n["val"] for n in nodes_a if n["op"] == IL_CONST]
    assert consts_a == [42], consts_a
    ids_a = [n for n in nodes_a if n["op"] == IL_ID]
    assert ids_a and all(n["lreg"] == 0 and n["fr0set"] == 0 for n in ids_a)

    # 2. Under #pragma inline, -optimize=0 takes process_function_op0_inline,
    # and -optimize=1 takes optimize_function. Both paths expand the two calls,
    # with a copy of the switch table for each.
    inline_sw_src = (
        b"#pragma inline(sw_map)\n"
        b"static int sw_map(int k)\n"
        b"{\n"
        b"    switch (k) {\n"
        b"    case 30:\n"
        b"        return 100;\n"
        b"    case -5:\n"
        b"        return 200;\n"
        b"    default:\n"
        b"        return k + 1;\n"
        b"    }\n"
        b"}\n"
        b"int caller(int a, int b)\n"
        b"{\n"
        b"    return sw_map(a) + sw_map(b);\n"
        b"}\n"
    )
    for opt_level in ("0", "1"):
        run_inl = run_pipeline(inline_sw_src, "-cpu=sh2", f"-optimize={opt_level}")
        swi_off = cmn_field(release, run_inl["cmn_before"], "next_switch_table")
        sym_off = cmn_field(release, run_inl["cmn_before"], "symbol_count")
        init_sym_off = cmn_field(release, run_inl["cmn_before"], "initial_symbol_count")
        swi_before_tbls = parse_swi(run_inl["swi_before"])
        swi_after_tbls = parse_swi(run_inl["out"][".swi"])
        assert len(swi_before_tbls) == 1
        assert len(swi_after_tbls) == 3
        for tbl in swi_after_tbls:
            assert tbl["has_default"] == 1
            assert [c[0] for c in tbl["cases"]] == [-5, 30]
        assert len({t["switch_no"] for t in swi_after_tbls}) == 3
        assert len({t["default_label"] for t in swi_after_tbls}) == 3

        sw_cnt_before, = unpack_from("<h", run_inl["cmn_before"], swi_off)
        sw_cnt_after, = unpack_from("<h", run_inl["cmn_after"], swi_off)
        assert sw_cnt_after == sw_cnt_before + 2

        sym_cnt, = unpack_from("<I", run_inl["cmn_after"], sym_off)
        init_sym_cnt, = unpack_from("<I", run_inl["cmn_after"], init_sym_off)
        assert sym_cnt > init_sym_cnt
        syms_after = parse_sym(run_inl["out"][".sym"], has_extra)
        caller_sym = next(s for s in syms_after.values() if s["name"] == "caller")
        if version >= 5103:
            assert (caller_sym["extra_flags"] & SYM_INLINE_EXPANDED) != 0
        elif release == "01":
            assert (caller_sym["extra_flags"] & SYM_INLINE_EXPANDED) == 0

        ilb_inl = parse_ilb(run_inl["out"][".ilb"])
        func_positions = [i for i, n in enumerate(ilb_inl) if n["op"] == IL_FUNC]
        caller_idx = next(
            i for i in func_positions if ilb_inl[i]["symx"] == caller_sym["symx"]
        )
        caller_nodes = ilb_inl[caller_idx:]
        assert not [n for n in caller_nodes if n["op"] == IL_CALL]
        assert len([n for n in caller_nodes if n["op"] == IL_SWITCH]) == 2
        assert any(
            n.get("block_flags", 0) == 1
            for n in caller_nodes
            if n["op"] in (IL_BLOCK, IL_E_BLOCK)
        )

    # 3. Under -speed -loop, optimize_function allocates registers from R4 to R14
    # and lists them in .reg. In .ilb, a negative lreg marks a last use.
    loop_src = (
        b"int sum_array(const int *p, int n)\n"
        b"{\n"
        b"    int i;\n"
        b"    int acc = 0;\n"
        b"    for (i = 0; i < 8; i++) {\n"
        b"        acc += p[i] + n;\n"
        b"    }\n"
        b"    return acc;\n"
        b"}\n"
    )
    run_loop = run_pipeline(loop_src, "-cpu=sh2", "-optimize=1", "-speed", "-loop")
    syms_loop = parse_sym(run_loop["out"][".sym"], has_extra)
    fn_symx = next(s["symx"] for s in syms_loop.values() if s["name"] == "sum_array")
    reg_loop = parse_reg(run_loop["out"][".reg"])
    assert len(reg_loop) == 1
    assert reg_loop[0]["func_symx"] == fn_symx
    assert reg_loop[0]["no_alloc"] == 0 and reg_loop[0]["no_opt"] == 0
    assert reg_loop[0]["entries"]
    assert all(4 <= e["phys"] <= 14 for e in reg_loop[0]["entries"] if e["phys"] > 0)

    ilb_loop = parse_ilb(run_loop["out"][".ilb"])
    id_lregs = [n["lreg"] for n in ilb_loop if n["op"] == IL_ID and n["lreg"] != 0]
    assert any(lr > 0 for lr in id_lregs), id_lregs
    assert any(lr < 0 for lr in id_lregs), id_lregs

    # 4. Under -size, optimize_function merges the common tail of an if's two
    # arms with a GOTO and a label.
    size_src = (
        b"int step(int);\n"
        b"int branch_merge(int c, int x)\n"
        b"{\n"
        b"    if (c) {\n"
        b"        x = step(x + 1);\n"
        b"        return x * 3 + 7;\n"
        b"    } else {\n"
        b"        x = step(x - 1);\n"
        b"        return x * 3 + 7;\n"
        b"    }\n"
        b"}\n"
    )
    run_size = run_pipeline(size_src, "-cpu=sh2", "-optimize=1", "-size")
    ilb_size = parse_ilb(run_size["out"][".ilb"])
    assert any(n["op"] == IL_GOTO for n in ilb_size)
    assert any(n["op"] == IL_GLABEL for n in ilb_size)
    reg_size = parse_reg(run_size["out"][".reg"])
    assert len(reg_size) == 1 and reg_size[0]["entries"]

    # 5. Float-struct local pointer propagation, copy splitting, and field
    # scalar replacement in r01, r03, and r13 (-cpu=sh4 -optimize=1 -structreg=4).
    if has_extra:
        agg_src = (
            b"struct Vec2 { float x; float y; };\n"
            b"void escape_vec(struct Vec2 *out);\n"
            b"float split_vec(float u, float v)\n"
            b"{\n"
            b"    struct Vec2 a;\n"
            b"    struct Vec2 b;\n"
            b"    struct Vec2 c;\n"
            b"    struct Vec2 *p;\n"
            b"    p = &a;\n"
            b"    p->x = u;\n"
            b"    p->y = v;\n"
            b"    b = a;\n"
            b"    escape_vec(&c);\n"
            b"    return a.x * b.x + a.y * b.y;\n"
            b"}\n"
        )
        run_agg = run_pipeline(agg_src, "-cpu=sh4", "-optimize=1", "-structreg=4")
        ilb_agg = parse_ilb(run_agg["out"][".ilb"])
        assert not [n for n in ilb_agg if n["op"] == IL_QUALIFY]
        assert any(n["op"] == IL_ID and n["symx"] < 0 for n in ilb_agg)

        reg_agg = parse_reg(run_agg["out"][".reg"])
        assert len(reg_agg) == 1
        assert any(20 <= e["phys"] <= 31 for e in reg_agg[0]["entries"])

        syms_agg = parse_sym(run_agg["out"][".sym"], has_extra=True)
        by_name = {s["name"]: s for s in syms_agg.values() if s["sclass"] == 5}
        assert (by_name["a"]["extra_flags"] & (SPLIT_COPY | SPLIT_FIELDS)) == (
            SPLIT_COPY | SPLIT_FIELDS
        )
        assert (by_name["b"]["extra_flags"] & (SPLIT_COPY | SPLIT_FIELDS)) == (
            SPLIT_COPY | SPLIT_FIELDS
        )
        if version >= 5103:
            assert run_agg["out"][".sym"] != run_agg["sym_before"]
            assert (by_name["c"]["extra_flags"] & SYM_ADDRESS_TAKEN) != 0
            assert (by_name["c"]["extra_flags"] & SPLIT_FIELDS) == 0
        else:
            assert run_agg["out"][".sym"] == run_agg["sym_before"]
            assert (by_name["c"]["extra_flags"] & SYM_ADDRESS_TAKEN) == 0

    # 6. Error handling: missing .ila input reports 3300 (SHC_MSG_OPEN_FAILED)
    # in .msg and exits with status 9 (SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)).
    run_err = run_pipeline(
        b"int f(void) { return 1; }\n",
        "-cpu=sh2",
        unlink_ila=True,
        status=FATAL,
    )
    msg = run_err["out"][".msg"]
    assert msg == pack("<HIHHB", 3300, 0, 0, 1, 0), msg.hex()

    with tempfile.TemporaryDirectory(prefix="mdl-") as directory:
        work = Path(directory)
        (work / "tmp").mkdir()
        mdl.run(work, "missing.cmn", status=FATAL)
