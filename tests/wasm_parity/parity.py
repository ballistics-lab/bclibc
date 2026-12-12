#!/usr/bin/env python3
"""The bare WebAssembly module against the native library, through the same flat C ABI v3 (bclibc_ffi.h).

    python tests/wasm_parity/parity.py --native build/libbclibc_ffi.so --wasm build/wasm/bclibc_wasm.wasm \\
        --backend wasmtime --backend node

Covers the engine descriptor API: engine create / set_method / set_config / set_tolerances / set_shot, then integrate
(with the dense TrajSeq), integrate_at, find_apex, error_at_distance, init_zero_calculation, find_max_range, the zero
angle / zero point searches (low, lofted, with fallback, the Newton-free ones of the v3 surface), range_for_angle, the step
statistics, the TrajSeq / span lookups, trajectory_data_from_base and the interpolation helpers.

Every case is written ONCE, against a small backend interface (alloc / read / call), and runs on both backends: the native
library through ctypes (pointer size 8) and the module through wasmhost (https://pypi.org/project/wasmhost,
`pip install --pre wasmhost wasmtime`; pointer size 4). Every double of every result is compared bit for bit:

- everything computed with `+ - * / sqrt` must be identical (IEEE arithmetic is exact everywhere);
- the angle fields (`drop_angle_rad`, `windage_angle_rad`, `angle_rad`) come from `atan`/`atan2`, which differ between the
  native libm (glibc) and the module's (musl): up to --max-ulp (default 4) is allowed, 1 ulp is what is seen;
- a call that fails (a zero beyond the range) must return the same `BCLIBCFFI_ERR_*` status as the native library, on
  both toolchains (bclibc never throws, so neither wasi-sdk's nor zig's build ever traps on this).

Exit status: 0 if all of it holds, 1 otherwise. Layouts of the structs are computed here for both pointer sizes (8
native, 4 wasm32) from one field list, cross-checked against the C compiler's for the native side and against
BCLIBCFFI_get_layout() on both sides.

NOTE: this script is exercised against the native library only where wasm tooling is absent (`--native-only`); the
wasm half needs wasi-sdk or zig plus wasmhost and is run by .github/workflows/wasm-bare.yml.
"""
import argparse
import ctypes
import math
import struct
import sys

NATIVE: ctypes.CDLL
WASM: bytes

# ---- struct specs: list of (name, kind); kind: 'd' double, 'i' int32, 'p' pointer, ('a',n,kind) array, or a spec name
SPECS = {
    "BaseTrajData": [(n, "d") for n in "time px py pz vx vy vz mach".split()],
    "TrajectoryData": [(n, "d") for n in "time distance_ft velocity_fps mach height_ft slant_height_ft drop_angle_rad windage_ft windage_angle_rad slant_distance_ft angle_rad density_ratio drag energy_ft_lb ogw_lb".split()] + [("flag", "i"), ("reserved", "i")],
    "Config": [("cStepMultiplier", "d"), ("cZeroFindingAccuracy", "d"), ("cMinimumVelocity", "d"), ("cMaximumDrop", "d"), ("cMaxIterations", "i"), ("reserved", "i"), ("cGravityConstant", "d"), ("cMinimumAltitude", "d")],
    "Wind": [("velocity_fps", "d"), ("direction_from_rad", "d"), ("until_distance_ft", "d"), ("max_distance_ft", "d")],
    "Shot": [("bc", "d"), ("weight_grain", "d"), ("diameter_inch", "d"), ("length_inch", "d"), ("muzzle_velocity_fps", "d"),
             ("sight_height_ft", "d"), ("twist_inch", "d"), ("temp_c", "d"), ("pressure_hpa", "d"), ("altitude_ft", "d"), ("humidity", "d"),
             ("look_angle_rad", "d"), ("barrel_elevation_rad", "d"), ("barrel_azimuth_rad", "d"), ("cant_angle_rad", "d"),
             ("latitude_deg", "d"), ("azimuth_deg", "d"), ("calc_step", "d"), ("drag_table_size", "i"), ("wind_count", "i"),
             ("mach_data", "p"), ("cd_data", "p"), ("winds", "p")],
    "MaxRangeResult": [("max_range_ft", "d"), ("angle_at_max_rad", "d")],
    "ZeroInit": [("status", "i"), ("reserved", "i"), ("look_angle_rad", "d"), ("slant_range_ft", "d"), ("target_x_ft", "d"), ("target_y_ft", "d"), ("start_height_ft", "d")],
    "StepStats": [("integration_step_count", "i"), ("accepted", "i"), ("rejected", "i"), ("reserved", "i")],
}
SPECS["Error"] = [("code", "i"), ("reserved0", "i"), ("message", ("a", 512, "c")), ("f64_0", "d"), ("f64_1", "d"), ("f64_2", "d"),
                  ("i32_0", "i"), ("reserved1", "i"), ("raw_data", "BaseTrajData"), ("full_data", "TrajectoryData")]
SPECS["ZeroPointResult"] = [("angle_rad", "d"), ("point", "TrajectoryData"), ("has_point", "i"), ("reserved", "i")]

# BCLIBCFFI_get_layout(): the structs in this order, each as sizeof then the offsets of its members
LAYOUT_ORDER = ["BaseTrajData", "TrajectoryData", "Error", "Config", "Wind", "Shot", "MaxRangeResult", "ZeroPointResult", "ZeroInit", "StepStats"]

INTS = ("count", "reason", "flag", "code", "i32_0", "reserved", "reserved0", "reserved1", "has_point", "status",
        "accepted", "rejected", "integration_step_count", "dcount", "drag_table_size", "wind_count", "cMaxIterations")


def layout(name, P):
    """(size, align, [(field, offset, kind)]) for pointer size P."""
    off = 0; maxa = 1; out = []
    for f, k in SPECS[name]:
        if isinstance(k, tuple):
            n, kk = k[1], k[2]; size, al = n * {"c": 1, "d": 8, "i": 4}[kk], {"c": 1, "d": 8, "i": 4}[kk]
        elif k in SPECS:
            size, al, _ = layout(k, P)
        else:
            size = al = {"d": 8, "i": 4, "p": P}[k]
        off = (off + al - 1) // al * al
        out.append((f, off, k)); off += size; maxa = max(maxa, al)
    return (off + maxa - 1) // maxa * maxa, maxa, out


def ctype_struct(name):
    fields = []
    for f, k in SPECS[name]:
        if isinstance(k, tuple): t = ctypes.c_char * k[1]
        elif k in SPECS: t = ctype_struct(k)
        else: t = {"d": ctypes.c_double, "i": ctypes.c_int32, "p": ctypes.c_void_p}[k]
        fields.append((f, t))
    return type(name, (ctypes.Structure,), {"_fields_": fields})


CT = {n: ctype_struct(n) for n in SPECS}
for n in SPECS:  # the layout engine must agree with the C compiler's for the native pointer size
    assert layout(n, 8)[0] == ctypes.sizeof(CT[n]), (n, layout(n, 8)[0], ctypes.sizeof(CT[n]))


def doubles_of(buf, name, P, base=0):
    """every double (as its bits) and int32 in a struct image, as a list of (path, value)"""
    _, _, fields = layout(name, P)
    out = []
    for f, off, k in fields:
        if k == "d": out.append((f, struct.unpack_from("<Q", buf, base + off)[0]))
        elif k == "i": out.append((f, struct.unpack_from("<i", buf, base + off)[0]))
        elif k in SPECS: out += [(f + "." + g, v) for g, v in doubles_of(buf, k, P, base + off)]
    return out


def pack(name, values, P):
    size, _, fields = layout(name, P)
    b = bytearray(size)
    for f, off, k in fields:
        v = values.get(f)
        if v is None: continue
        if k == "d": struct.pack_into("<d", b, off, v)
        elif k == "i": struct.pack_into("<i", b, off, v)
        elif k == "p": (struct.pack_into("<Q", b, off, v) if P == 8 else struct.pack_into("<I", b, off, v))
        elif k in SPECS: b[off:off + layout(k, P)[0]] = pack(k, v, P)
    return bytes(b)


# ---- the two backends: alloc / read / call, so that a case is written once
class Native:
    P = 8

    def __init__(self):
        self.keep = []

    def alloc(self, data):
        buf = ctypes.create_string_buffer(bytes(data), max(len(data), 8)); self.keep.append(buf); return ctypes.addressof(buf)

    def read(self, ptr, n):
        return ctypes.string_at(ptr, n)

    def call(self, name, *args):
        conv = [ctypes.c_int32(v) if t == "i" else ctypes.c_double(v) if t == "d" else ctypes.c_void_p(v or None) for t, v in args]
        f = getattr(NATIVE, name); f.restype = ctypes.c_int32
        return f(*conv)

    def close(self):
        self.keep.clear()


class Wasm:
    P = 4

    def __init__(self, backend):
        import wasmhost
        m = wasmhost.Module(WASM, backend=backend); stubs = {}
        for d in wasmhost.Module.imports(m):
            if d.kind == "function": stubs.setdefault(d.module, {})[d.name] = (lambda n: (lambda *a: (0,) * n if n > 1 else 0))(len(d.type.results))
        self.i = wasmhost.Instance(m, stubs or None); self.i.exports._initialize()
        self.e = self.i.exports; self.mem = self.e.memory; self.ptrs = []

    def alloc(self, data):
        p = self.e.malloc(max(len(data), 8)); self.mem.write(p, bytes(data)); self.ptrs.append(p); return p

    def read(self, ptr, n):
        return bytes(self.mem.read(ptr, n))

    def call(self, name, *args):
        return getattr(self.e, name)(*[v if t != "p" else (v or 0) for t, v in args])

    def close(self):
        for p in self.ptrs: self.e.free(p)
        self.ptrs.clear()


def D(x): return ("d", x)
def I(x): return ("i", x)
def Ptr(x): return ("p", x)


MACH = [0.0, 0.5, 0.7, 0.8, 0.9, 0.95, 1.0, 1.05, 1.1, 1.2, 1.4, 1.6, 2.0, 2.5, 3.0, 4.0]
CD = [0.2629, 0.2558, 0.2310, 0.2340, 0.2790, 0.3260, 0.4805, 0.5080, 0.5190, 0.5150, 0.4820, 0.4430, 0.3600, 0.3100, 0.2740, 0.2260]
WIND = dict(velocity_fps=14.7, direction_from_rad=math.pi / 2, until_distance_ft=1e8, max_distance_ft=1e8)
CFG = dict(cStepMultiplier=1.0, cZeroFindingAccuracy=0.000005, cMinimumVelocity=50.0, cMaximumDrop=-15000.0, cMaxIterations=60,
           cGravityConstant=-9.80665 / 0.3048, cMinimumAltitude=-1500.0)
# the zero search under the tight limits of issue #45 (cMaximumDrop = cMinimumAltitude = 0, "stop at muzzle level")
TIGHT = dict(CFG, cMaximumDrop=0.0, cMinimumAltitude=0.0)
APEX_MAX_RANGE = 0.0003   # the constants the wrappers pass
ZERO_ERR = 1e-2
METHODS = {"RK4": 0, "EULER": 1, "VERLET": 2, "CASH_KARP": 3, "DOPRI": 4, "TSITOURAS": 5}
RT = AT = 1e-8
D900 = 900.0  # 300 yd, in feet


def shot_values(**kw):
    v = dict(bc=0.4, weight_grain=168.0, diameter_inch=0.308, length_inch=1.24, muzzle_velocity_fps=2700.0,
             sight_height_ft=0.15, twist_inch=11.25, temp_c=15.0, pressure_hpa=1013.25, altitude_ft=0.0, humidity=0.5,
             look_angle_rad=0.0, barrel_elevation_rad=0.0, barrel_azimuth_rad=0.0, cant_angle_rad=0.0,
             latitude_deg=45.0, azimuth_deg=90.0, calc_step=float("nan"), drag_table_size=len(MACH), wind_count=1)
    v.update(kw); return v


class Case:
    """One call sequence: an engine in `method` with the shot and config, then `run(b, ctx)`, which returns (status, fields)."""

    def __init__(self, label, method, run, shot=None, cfg=CFG, rel_tol=None, error_path=False):
        self.label, self.method, self.run, self.rel_tol, self.error_path = label, method, run, rel_tol, error_path
        self.shot, self.cfg = shot if shot is not None else shot_values(), cfg


class Ctx:
    """The engine and the scratch of one execution on one backend."""

    def __init__(self, b, case):
        self.b = b; P = b.P
        self.err = b.alloc(bytes(layout("Error", P)[0]))
        cell = b.alloc(bytes(P))
        self.check(b.call("BCLIBCFFI_engine_create", Ptr(cell), Ptr(self.err)), "engine_create")
        self.eng = struct.unpack("<Q" if P == 8 else "<I", b.read(cell, P))[0]
        self.check(b.call("BCLIBCFFI_engine_set_method", Ptr(self.eng), I(case.method), Ptr(self.err)), "set_method")
        self.check(b.call("BCLIBCFFI_engine_set_config", Ptr(self.eng), Ptr(b.alloc(pack("Config", case.cfg, P))), Ptr(self.err)), "set_config")
        if case.method >= 3:
            self.check(b.call("BCLIBCFFI_engine_set_tolerances", Ptr(self.eng), D(RT), D(AT), Ptr(self.err)), "set_tolerances")
        md = b.alloc(struct.pack(f"<{len(MACH)}d", *MACH)); cd = b.alloc(struct.pack(f"<{len(CD)}d", *CD)); w = b.alloc(pack("Wind", WIND, P))
        sv = dict(case.shot, mach_data=md, cd_data=cd, winds=w)
        self.check(b.call("BCLIBCFFI_engine_set_shot", Ptr(self.eng), Ptr(b.alloc(pack("Shot", sv, P))), Ptr(self.err)), "set_shot")

    def check(self, rc, what):
        if rc != 0: raise RuntimeError(f"{what} failed with status {rc}")

    def zeros(self, kind):
        return self.b.alloc(bytes(layout(kind, self.b.P)[0]))

    def fields(self, kind, ptr, prefix=""):
        out = doubles_of(self.b.read(ptr, layout(kind, self.b.P)[0]), kind, self.b.P)
        return [(prefix + p, v) for p, v in out]

    def dbl(self, ptr, name):
        return [(name, struct.unpack("<Q", self.b.read(ptr, 8))[0])]

    def stats(self):
        out = self.zeros("StepStats")
        rc = self.b.call("BCLIBCFFI_engine_get_step_stats", Ptr(self.eng), Ptr(out), Ptr(self.err))
        return self.fields("StepStats", out, "stats.") if rc == 0 else [("stats.rc", rc)]

    def close(self):
        self.b.call("BCLIBCFFI_engine_destroy", Ptr(self.eng))


# ---- the call sequences (each returns (status, fields))
def op_integrate(req, dense=False):
    def run(c):
        b, P = c.b, c.b.P; seq = 0
        if dense:
            cell = b.alloc(bytes(P)); c.check(b.call("BCLIBCFFI_traj_seq_create", Ptr(cell), Ptr(c.err)), "traj_seq_create")
            seq = struct.unpack("<Q" if P == 8 else "<I", b.read(cell, P))[0]
        recs, cnt, reason = b.alloc(bytes(P)), b.alloc(bytes(4)), b.alloc(bytes(4))
        rc = b.call("BCLIBCFFI_engine_integrate", Ptr(c.eng), D(req[0]), D(req[1]), D(req[2]), I(req[3]), Ptr(seq), Ptr(recs), Ptr(cnt), Ptr(reason), Ptr(c.err))
        n = struct.unpack("<i", b.read(cnt, 4))[0]
        out = [("count", n), ("reason", struct.unpack("<i", b.read(reason, 4))[0])]
        if rc == 0:
            ptr = struct.unpack("<Q" if P == 8 else "<I", b.read(recs, P))[0]; sz = layout("TrajectoryData", P)[0]
            blob = b.read(ptr, sz * n)
            for i in range(n): out += [(f"[{i}].{p}", v) for p, v in doubles_of(blob, "TrajectoryData", P, i * sz)]
            if dense:
                dn = b.call("BCLIBCFFI_traj_seq_length", Ptr(seq)); out.append(("dcount", dn))
                for i in range(dn):
                    o = c.zeros("BaseTrajData"); c.check(b.call("BCLIBCFFI_traj_seq_get", Ptr(seq), I(i), Ptr(o), Ptr(c.err)), "traj_seq_get")
                    out += c.fields("BaseTrajData", o, f"d[{i}].")
        if dense: b.call("BCLIBCFFI_traj_seq_destroy", Ptr(seq))
        return rc, out + c.stats()
    return run


def op_integrate_at(key, target):
    def run(c):
        raw, full = c.zeros("BaseTrajData"), c.zeros("TrajectoryData")
        rc = c.b.call("BCLIBCFFI_engine_integrate_at", Ptr(c.eng), I(key), D(target), Ptr(raw), Ptr(full), Ptr(c.err))
        return rc, c.fields("BaseTrajData", raw, "raw.") + c.fields("TrajectoryData", full, "full.") + c.stats()
    return run


def op_apex(c):
    out = c.zeros("BaseTrajData"); rc = c.b.call("BCLIBCFFI_engine_find_apex", Ptr(c.eng), Ptr(out), Ptr(c.err))
    return rc, c.fields("BaseTrajData", out) + c.stats()


def op_max_range(c):
    out = c.zeros("MaxRangeResult")
    rc = c.b.call("BCLIBCFFI_engine_find_max_range", Ptr(c.eng), D(0.0), D(90.0), D(APEX_MAX_RANGE), Ptr(out), Ptr(c.err))
    return rc, c.fields("MaxRangeResult", out) + c.stats()


def op_zero_angle(dist, name="BCLIBCFFI_engine_zero_angle", lofted=None, stats=True):
    def run(c):
        out = c.b.alloc(bytes(8)); args = [Ptr(c.eng), D(dist)] + ([I(lofted)] if lofted is not None else []) + [D(APEX_MAX_RANGE), D(ZERO_ERR), Ptr(out), Ptr(c.err)]
        rc = c.b.call(name, *args)
        return rc, c.dbl(out, "angle") + (c.stats() if stats else [])
    return run


def op_zero_point(dist, name="BCLIBCFFI_engine_zero_point_with_fallback", lofted=None):
    def run(c):
        out = c.zeros("ZeroPointResult"); args = [Ptr(c.eng), D(dist)] + ([I(lofted)] if lofted is not None else []) + [D(APEX_MAX_RANGE), D(ZERO_ERR), Ptr(out), Ptr(c.err)]
        rc = c.b.call(name, *args)
        return rc, c.fields("ZeroPointResult", out) + c.stats()
    return run


def op_error_at_distance(angle, tx, ty, want_hit=True):
    def run(c):
        e, hit = c.b.alloc(bytes(8)), c.zeros("BaseTrajData")
        rc = c.b.call("BCLIBCFFI_engine_error_at_distance", Ptr(c.eng), D(angle), D(tx), D(ty), Ptr(e), Ptr(hit if want_hit else 0), Ptr(c.err))
        return rc, c.dbl(e, "error_ft") + (c.fields("BaseTrajData", hit, "hit.") if want_hit else []) + c.stats()
    return run


def op_range_for_angle(angle):
    def run(c):
        out = c.b.alloc(bytes(8)); rc = c.b.call("BCLIBCFFI_engine_range_for_angle", Ptr(c.eng), D(angle), Ptr(out), Ptr(c.err))
        return rc, c.dbl(out, "slant_range_ft") + c.stats()
    return run


def op_init_zero(dist):
    def run(c):
        out = c.zeros("ZeroInit")
        rc = c.b.call("BCLIBCFFI_engine_init_zero_calculation", Ptr(c.eng), D(dist), D(APEX_MAX_RANGE), D(ZERO_ERR), Ptr(out), Ptr(c.err))
        return rc, c.fields("ZeroInit", out) + c.stats()
    return run


# a synthetic, time-ordered dense stream (plain + - * arithmetic: the same bits on both sides) and one step for the
# dense-to-record conversion
def _step(t): return dict(time=t, px=2700.0 * t - 300.0 * t * t, py=20.0 * t - 16.1 * t * t, pz=0.5 * t, vx=2700.0 - 600.0 * t, vy=20.0 - 32.2 * t, vz=0.5, mach=2.4 - 0.3 * t)
STREAM = [_step(i * 0.1) for i in range(8)]
STEP = dict(time=0.5, px=1300.0, py=3.2, pz=0.1, vx=2300.0, vy=-3.0, vz=0.2, mach=2.05)


def stream_ptr(c, steps):
    return c.b.alloc(b"".join(pack("BaseTrajData", s, c.b.P) for s in steps))


def op_from_base(flag):
    def run(c):
        out = c.zeros("TrajectoryData")
        rc = c.b.call("BCLIBCFFI_engine_trajectory_data_from_base", Ptr(c.eng), Ptr(c.b.alloc(pack("BaseTrajData", STEP, c.b.P))), I(flag), Ptr(out), Ptr(c.err))
        return rc, c.fields("TrajectoryData", out)
    return run


def op_span_get_at(key, value, steps=STREAM):
    def run(c):
        out = c.zeros("BaseTrajData")
        rc = c.b.call("BCLIBCFFI_traj_get_at", Ptr(stream_ptr(c, steps)), I(len(steps)), I(key), D(value), D(0.0), Ptr(out), Ptr(c.err))
        return rc, c.fields("BaseTrajData", out)
    return run


def op_span_slant(value):
    def run(c):
        out = c.zeros("BaseTrajData")
        rc = c.b.call("BCLIBCFFI_traj_get_at_slant_height", Ptr(stream_ptr(c, STREAM)), I(len(STREAM)), D(0.0), D(value), Ptr(out), Ptr(c.err))
        return rc, c.fields("BaseTrajData", out)
    return run


def op_span_interp(idx, key, value):
    def run(c):
        out = c.zeros("BaseTrajData")
        rc = c.b.call("BCLIBCFFI_traj_interpolate_at", Ptr(stream_ptr(c, STREAM)), I(len(STREAM)), I(idx), I(key), D(value), Ptr(out), Ptr(c.err))
        return rc, c.fields("BaseTrajData", out)
    return run


def op_seq_lookup(key, value):
    """a TrajSeq built with append, then get_at and interpolate_at on it"""
    def run(c):
        b, P = c.b, c.b.P
        cell = b.alloc(bytes(P)); c.check(b.call("BCLIBCFFI_traj_seq_create", Ptr(cell), Ptr(c.err)), "traj_seq_create")
        seq = struct.unpack("<Q" if P == 8 else "<I", b.read(cell, P))[0]
        for s in STREAM: c.check(b.call("BCLIBCFFI_traj_seq_append", Ptr(seq), Ptr(b.alloc(pack("BaseTrajData", s, P))), Ptr(c.err)), "traj_seq_append")
        o1, o2 = c.zeros("BaseTrajData"), c.zeros("BaseTrajData")
        r1 = b.call("BCLIBCFFI_traj_seq_get_at", Ptr(seq), I(key), D(value), D(0.0), Ptr(o1), Ptr(c.err))
        r2 = b.call("BCLIBCFFI_traj_seq_interpolate_at", Ptr(seq), I(3), I(key), D(value), Ptr(o2), Ptr(c.err))
        b.call("BCLIBCFFI_traj_seq_destroy", Ptr(seq))
        return r1 * 100 + r2, c.fields("BaseTrajData", o1, "get_at.") + c.fields("BaseTrajData", o2, "interp.") + [("length", len(STREAM))]
    return run


def op_base_interp(key, value, a=1, b_=2, c_=3):
    def run(c):
        P = c.b.P; out = c.zeros("BaseTrajData")
        ps = [c.b.alloc(pack("BaseTrajData", STREAM[i], P)) for i in (a, b_, c_)]
        rc = c.b.call("BCLIBCFFI_base_traj_interpolate", I(key), D(value), Ptr(ps[0]), Ptr(ps[1]), Ptr(ps[2]), Ptr(out), Ptr(c.err))
        return rc, c.fields("BaseTrajData", out)
    return run


def op_scalars(c):
    """the six engine-free functions: doubles in, a double out, identical bits (the version is a string, not compared)"""
    out = []
    for name, args in (("BCLIBCFFI_get_correction", (900.0, 0.3)), ("BCLIBCFFI_calculate_energy", (168.0, 2700.0)),
                       ("BCLIBCFFI_calculate_ogw", (168.0, 2700.0)), ("BCLIBCFFI_hermite", (0.5, 0.0, 1.0, 1.0, 2.0, 0.5, 1.5)),
                       ("BCLIBCFFI_interpolate_3pt", (1.5, 1.0, 2.0, 3.0, 2.0, 5.0, 11.0))):
        out.append((name, c.b.call_double(name, *args)))
    return 0, out


REQ = (3000.0, 300.0, 0.0, 31)   # range limit ft, range step ft, time step, filter flags


def build_cases():
    cases = []
    for mname, m in METHODS.items():
        sv = shot_values(barrel_elevation_rad=math.radians(0.3))
        cases += [
            Case(f"{mname:9} integrate 0..1000yd", m, op_integrate(REQ)),
            Case(f"{mname:9} integrate + dense seq", m, op_integrate(REQ, dense=True)),
            Case(f"{mname:9} zero 300yd", m, op_zero_angle(D900)),
            Case(f"{mname:9} zero_point 300yd", m, op_zero_point(D900)),
            Case(f"{mname:9} zero_angle lofted low", m, op_zero_angle(D900, "BCLIBCFFI_engine_find_zero_angle", 0)),
            Case(f"{mname:9} zero_point lofted low", m, op_zero_point(D900, "BCLIBCFFI_engine_find_zero_point", 0)),
            Case(f"{mname:9} error_at_distance", m, op_error_at_distance(0.004, D900, 0.0), shot=sv),
            Case(f"{mname:9} error_at_distance, no hit out", m, op_error_at_distance(0.004, D900, 0.0, want_hit=False)),
            Case(f"{mname:9} range_for_angle", m, op_range_for_angle(0.004)),
            Case(f"{mname:9} zero_init", m, op_init_zero(D900)),
            Case(f"{mname:9} max_range", m, op_max_range, shot=sv),
            Case(f"{mname:9} apex", m, op_apex, shot=shot_values(barrel_elevation_rad=math.radians(30))),
            Case(f"{mname:9} integrate_at time=0.5", m, op_integrate_at(0, 0.5), shot=sv),
        ]
        # near vertical: very sensitive to the last bits of the libm (see compare()), and so is the step count
        cases.append(Case(f"{mname:9} zero_angle lofted high", m, op_zero_angle(D900, "BCLIBCFFI_engine_find_zero_angle", 1, stats=False), rel_tol=1e-6))
    sv = shot_values(barrel_elevation_rad=math.radians(0.3))
    cases += [
        Case("RK4 integrate_at pos_x=1500", 0, op_integrate_at(2, 1500.0), shot=sv),
        Case("RK4 altitude 5000ft, 5C, 850hPa", 0, op_integrate(REQ), shot=shot_values(altitude_ft=5000.0, temp_c=5.0, pressure_hpa=850.0, humidity=0.2, barrel_elevation_rad=0.004)),
        Case("RK4 vacuum (pressure 0)", 0, op_integrate(REQ), shot=shot_values(pressure_hpa=0.0, barrel_elevation_rad=0.01)),
        Case("RK4 no Coriolis (NaN lat)", 0, op_integrate(REQ), shot=shot_values(latitude_deg=float("nan"), azimuth_deg=float("nan"), barrel_elevation_rad=0.004)),
        Case("RK4 cant 5deg, look 3deg", 0, op_integrate(REQ), shot=shot_values(cant_angle_rad=math.radians(5), look_angle_rad=math.radians(3), barrel_elevation_rad=0.004)),
        Case("RK4 zero beyond the range 20000yd (ZERO_FINDING, error path)", 0, op_zero_angle(60000.0), error_path=True),
        Case("RK4 error_at_distance, target never reached", 0, op_error_at_distance(0.004, 1e8, 0.0)),
        Case("TSITOURAS error_at_distance, target never reached", 5, op_error_at_distance(0.004, 1e8, 0.0)),
        Case("RK4 default limits zero_angle lofted high 300ft", 0, op_zero_angle(D900, "BCLIBCFFI_engine_find_zero_angle", 1, stats=False), rel_tol=1e-6),
        Case("RK4 default limits zero 3500yd (altitude limit)", 0, op_zero_angle(10500.0)),
        Case("RK4 zero_init very close shot (DONE path)", 0, op_init_zero(1e-6)),
        Case("RK4 zero_angle_with_fallback 300yd", 0, op_zero_angle(D900, "BCLIBCFFI_engine_zero_angle_with_fallback")),
        Case("RK4 zero_angle_with_fallback 20000yd (error path)", 0, op_zero_angle(60000.0, "BCLIBCFFI_engine_zero_angle_with_fallback"), error_path=True),
        Case("RK4 trajectory_data_from_base", 0, op_from_base(31)),
        Case("RK4 engine-free scalars", 0, op_scalars),
    ]
    for mname, m in METHODS.items():
        for sight in (0.0, 2.0 / 12.0):
            tag = f"{mname:9} tight limits, sight {sight * 12:.0f} in"; s = shot_values(sight_height_ft=sight)
            cases += [Case(f"{tag} zero 100yd", m, op_zero_angle(300.0), shot=s, cfg=TIGHT),
                      Case(f"{tag} zero 500yd", m, op_zero_angle(1500.0), shot=s, cfg=TIGHT),
                      Case(f"{tag} zero_point 200yd", m, op_zero_point(600.0), shot=s, cfg=TIGHT)]
    cases += [
        Case("RK4 tight limits zero_angle lofted high 300ft", 0, op_zero_angle(D900, "BCLIBCFFI_engine_find_zero_angle", 1, stats=False), cfg=TIGHT, rel_tol=1e-6),
        Case("TSITOURAS tight limits zero 200yd", 5, op_zero_angle(600.0), cfg=TIGHT),
        # the Ridder fallback of the with_fallback entries: the tight limits make the Newton search give up on some shots
        Case("RK4 tight limits zero_angle_with_fallback 200yd", 0, op_zero_angle(600.0, "BCLIBCFFI_engine_zero_angle_with_fallback"), cfg=TIGHT),
        Case("EULER tight limits zero_angle_with_fallback 500yd", 1, op_zero_angle(1500.0, "BCLIBCFFI_engine_zero_angle_with_fallback"), cfg=TIGHT),
        Case("RK4 tight limits zero_point_with_fallback 500yd", 0, op_zero_point(1500.0), cfg=TIGHT),
        # the span / sequence lookups and the interpolation helpers: no integration, plain arithmetic, the same bits
        Case("span get_at time=0.35", 0, op_span_get_at(0, 0.35)),
        Case("span get_at pos_x=1000", 0, op_span_get_at(2, 1000.0)),
        Case("span get_at exact step", 0, op_span_get_at(0, STREAM[3]["time"])),
        Case("span get_at outside the stream (error path)", 0, op_span_get_at(0, 50.0), error_path=True),
        Case("span get_at one step (domain error path)", 0, op_span_get_at(0, 0.0, STREAM[:1]), error_path=True),
        Case("span get_at_slant_height 3 ft", 0, op_span_slant(3.0)),
        Case("span interpolate_at idx=3 time=0.25", 0, op_span_interp(3, 0, 0.25)),
        Case("seq get_at + interpolate_at time=0.35", 0, op_seq_lookup(0, 0.35)),
        Case("base_traj_interpolate time=0.25", 0, op_base_interp(0, 0.25)),
        Case("base_traj_interpolate pos_x=900", 0, op_base_interp(2, 900.0)),
        Case("base_traj_interpolate equal keys (domain error path)", 0, op_base_interp(0, 0.25, 1, 1, 3), error_path=True),
        Case("base_traj_interpolate unknown key (invalid argument path)", 0, op_base_interp(99, 0.25), error_path=True),
    ]
    return cases


def ulp(a, b):
    if a == b: return 0
    fa, fb = struct.unpack("<d", struct.pack("<Q", a & (2**64 - 1)))[0], struct.unpack("<d", struct.pack("<Q", b & (2**64 - 1)))[0]
    if math.isnan(fa) and math.isnan(fb): return 0
    ia = a if a < 2**63 else -(a - 2**63); ib = b if b < 2**63 else -(b - 2**63)
    return abs(ia - ib)


def bits_to_double(b):
    return struct.unpack("<d", struct.pack("<Q", b & (2**64 - 1)))[0]


def compare(label, nat, wa, max_ulp, rel_tol=None):
    """(ok, one line): the status must agree, integers must be equal, doubles identical except the angles by max_ulp.

    rel_tol (a case's own) relaxes the doubles to a relative tolerance, for the one kind of result that amplifies the
    1 ulp difference between the two libms (glibc, musl): a near-vertical lofted zero, where the miss changes 2.5 ft per
    1e-6 rad over a 50 s flight. It stays inside the solver's own angle tolerance (1e-7 rad)."""
    (rn, on), (rw, ow) = nat, wa
    if rn != rw:
        return False, f"{label:50} STATUS native={rn} wasm={rw}"
    if [p for p, _ in on] != [p for p, _ in ow]:
        return False, f"{label:50} FIELDS differ ({len(on)} vs {len(ow)})"
    bad, worst_angle, worst_rel = [], 0, 0.0
    for (p, a), (_, b) in zip(on, ow):
        if a == b:
            continue
        if p.endswith(INTS):
            bad.append((p, "integer")); continue
        if rel_tol is not None:
            fa, fb = bits_to_double(a), bits_to_double(b)
            rel = abs(fa - fb) / max(abs(fa), abs(fb), 1e-300); worst_rel = max(worst_rel, rel)
            if not rel <= rel_tol:
                bad.append((p, f"relative difference {rel:.2e} > {rel_tol:.0e}"))
            continue
        if p.endswith("angle_rad"):
            u = ulp(a, b); worst_angle = max(worst_angle, u)
            if u > max_ulp:
                bad.append((p, f"{u} ulp"))
        else:
            bad.append((p, f"{ulp(a, b)} ulp, must be identical"))
    if bad:
        return False, f"{label:50} {len(bad)} field(s) off, first: {bad[0][0]} ({bad[0][1]})"
    if worst_rel:
        return True, f"{label:50} ok ({len(on)} fields, within {worst_rel:.1e} relative)"
    return True, f"{label:50} ok ({len(on)} fields" + (f", angles within {worst_angle} ulp)" if worst_angle else ", identical)")


def execute(backend, case):
    ctx = None
    try:
        if case.run is op_scalars:
            class C: pass
            ctx = C(); ctx.b = backend; return op_scalars(ctx)
        ctx = Ctx(backend, case)
        return case.run(ctx)
    finally:
        if hasattr(ctx, "close") and ctx is not None and hasattr(ctx, "eng"): ctx.close()
        backend.close()


def native_call_double(self, name, *args):
    f = getattr(NATIVE, name); f.restype = ctypes.c_double; f.argtypes = [ctypes.c_double] * len(args); return f(*args)


def wasm_call_double(self, name, *args):
    return struct.unpack("<Q", struct.pack("<d", getattr(self.e, name)(*args)))[0]


def _native_dbl(self, name, *args):
    return struct.unpack("<Q", struct.pack("<d", native_call_double(self, name, *args)))[0]


Native.call_double = _native_dbl
Wasm.call_double = wasm_call_double


# BCLIBCFFI_get_layout() against the layouts computed here from the field lists (SPECS), on both sides, with the pointer
# size of each (8 native, 4 wasm32).
def expected_layout(P):
    out = []
    for name in LAYOUT_ORDER:
        size, _, fields = layout(name, P)
        # nested struct members count as one member each; the char array counts once
        out += [size] + [off for _, off, _ in fields]
    return out


def check_layout(native_values, wasm_values):
    ok = True
    for side, got, P in (("native", native_values, 8), ("wasm", wasm_values, 4)):
        want = expected_layout(P)
        got = got[:len(want)]
        if got != want:
            first = next((i for i, (g, w) in enumerate(zip(got, want)) if g != w), min(len(got), len(want)))
            print(f"FAIL get_layout on {side}: {len(got)} values, expected {len(want)}; first difference at {first}")
            ok = False
        else:
            print(f"get_layout on {side:6} ok ({len(got)} values, {len(LAYOUT_ORDER)} structs)")
    return ok


def native_layout():
    f = NATIVE.BCLIBCFFI_get_layout; f.restype = ctypes.c_int32; f.argtypes = [ctypes.c_void_p, ctypes.c_int32]
    buf = (ctypes.c_int32 * 512)(); n = f(ctypes.cast(buf, ctypes.c_void_p), 512)
    return list(buf[:n]) if n > 0 else []


def wasm_layout(wasm):
    buf = wasm.alloc(bytes(512 * 4)); n = wasm.e.BCLIBCFFI_get_layout(buf, 512)
    vals = list(struct.unpack(f"<{n}i", wasm.read(buf, n * 4))) if n > 0 else []
    wasm.close(); return vals


def main():
    global NATIVE, WASM
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--native", required=True, help="libbclibc_ffi.so / .dylib / .dll")
    ap.add_argument("--wasm", help="bclibc_wasm.wasm (omit with --native-only)")
    ap.add_argument("--native-only", action="store_true", help="run every case on the native library only: checks the script, not the module")
    ap.add_argument("--backend", action="append", help="wasmhost backend (repeatable; default wasmtime)")
    ap.add_argument("--max-ulp", type=int, default=4, help="allowed difference of the angle fields")
    args = ap.parse_args()
    NATIVE = ctypes.CDLL(args.native)
    cases = build_cases()
    failures = 0
    if args.native_only:
        print(f"=== native only: {args.native}")
        got, want = native_layout()[:len(expected_layout(8))], expected_layout(8)
        print("get_layout on native ok" if got == want else "FAIL get_layout on native"); failures += got != want
        for case in cases:
            try:
                rc, fields = execute(Native(), case)
            except Exception as ex:
                print(f"FAIL {case.label:50} NATIVE EXCEPTION {type(ex).__name__}: {ex}"); failures += 1; continue
            if case.error_path and rc == 0:
                print(f"FAIL {case.label:50} was meant to fail"); failures += 1; continue
            if not case.error_path and rc != 0:
                print(f"FAIL {case.label:50} unexpected status {rc}"); failures += 1; continue
            print(f"{case.label:50} status {rc}, {len(fields)} fields")
        print(f"\n{'FAILED: ' + str(failures) + ' case(s)' if failures else 'all cases ran'}")
        return 1 if failures else 0
    if not args.wasm:
        ap.error("--wasm is required without --native-only")
    WASM = open(args.wasm, "rb").read()
    for backend in args.backend or ["wasmtime"]:
        print(f"\n=== {args.wasm} on {backend} vs {args.native}")
        wasm = Wasm(backend)
        failures += not check_layout(native_layout(), wasm_layout(wasm))
        for case in cases:
            try:
                nat = execute(Native(), case)
            except Exception as ex:  # the native library must not fail on these
                print(f"FAIL {case.label:50} NATIVE EXCEPTION {type(ex).__name__}: {ex}"); failures += 1; continue
            try:
                wa = execute(wasm, case)
            except Exception as ex:
                # bclibc never throws, so a trap here is always a bug, expected-error case or not.
                print(f"FAIL {case.label:50} WASM EXCEPTION {type(ex).__name__}: {str(ex).splitlines()[0][:80]}"); failures += 1
                wasm = Wasm(backend)
                continue
            ok, line = compare(case.label, nat, wa, args.max_ulp, case.rel_tol)
            if case.error_path and nat[0] == 0:
                ok, line = False, f"{case.label:50} the call was meant to fail natively"
            elif not case.error_path and (nat[0] != 0 or wa[0] != 0):
                ok, line = False, f"{case.label:50} unexpected status (native {nat[0]}, wasm {wa[0]}); mark it error_path if intended"
            print(("" if ok else "FAIL ") + line)
            failures += not ok
    print(f"\n{'FAILED: ' + str(failures) + ' case(s)' if failures else 'all cases agree'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
