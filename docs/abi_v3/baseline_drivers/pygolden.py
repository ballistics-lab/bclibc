"""ABI v3 phase 0: py goldens through the old Cython (and Python/SciPy) engine API.

usage: python -I pygolden.py <engine-id> <out-file> [--quick]
Values are written with repr() (shortest round-trip, exact); unit values as raw_value.  Errors: type name and message.
"""
from __future__ import annotations

import hashlib
import math
import struct
import sys
import warnings

warnings.simplefilter("ignore")

from py_ballisticcalc import (  # noqa: E402
    Ammo, Atmo, DragModel, DragDataPoint, TableG1, TableG7, Shot, TrajFlag, Vacuum, Weapon, Wind,
)
from py_ballisticcalc.interface import _EngineLoader  # noqa: E402
from py_ballisticcalc.unit import Angular, Distance, Pressure, Temperature, Velocity, Weight  # noqa: E402

eng_id, out_path = sys.argv[1], sys.argv[2]
QUICK = "--quick" in sys.argv
OUT = open(out_path, "w")
NVALS = 0


def w(line: str) -> None:
    OUT.write(line + "\n")


def fl(x) -> str:
    return repr(float(x))


TD_UNIT_FIELDS = ("distance", "velocity", "height", "slant_height", "drop_angle", "windage", "windage_angle",
                  "slant_distance", "angle", "energy", "ogw")


def td(tag: str, t) -> None:
    vals = [fl(t.time), fl(t.distance.raw_value), fl(t.velocity.raw_value), fl(t.mach), fl(t.height.raw_value),
            fl(t.slant_height.raw_value), fl(t.drop_angle.raw_value), fl(t.windage.raw_value), fl(t.windage_angle.raw_value),
            fl(t.slant_distance.raw_value), fl(t.angle.raw_value), fl(t.density_ratio), fl(t.drag), fl(t.energy.raw_value),
            fl(t.ogw.raw_value), str(int(t.flag))]
    w(f"{tag} td " + " ".join(vals))


def bd(tag: str, b) -> None:
    w(f"{tag} bd {fl(b.time)} {fl(b.position.x)} {fl(b.position.y)} {fl(b.position.z)} "
      f"{fl(b.velocity.x)} {fl(b.velocity.y)} {fl(b.velocity.z)} {fl(b.mach)}")


def err(tag: str, e: BaseException) -> None:
    w(f"{tag} EXC {type(e).__name__} [{str(e)[:300]!r}]")


def hashbd(rows) -> str:
    h = hashlib.sha256()
    for b in rows:
        h.update(struct.pack("<8d", b.time, b.position.x, b.position.y, b.position.z, b.velocity.x, b.velocity.y, b.velocity.z, b.mach))
    return h.hexdigest()[:32]


G7 = TableG7
G1 = TableG1
MIN2 = [DragDataPoint(0.0, 0.30), DragDataPoint(5.0, 0.30)]
G7S = [DragDataPoint(m, c) for m, c in [(0.0, 0.1198), (0.5, 0.1197), (0.8, 0.1202), (0.9, 0.1235), (1.0, 0.3803), (1.1, 0.3902),
                                         (1.2, 0.3814), (1.5, 0.3392), (2.0, 0.2905), (3.0, 0.2276), (4.0, 0.1822)]]
FT = Distance.Foot
MPS = Velocity.MPS


def mkw(mps, deg, until_m):
    return Wind(Velocity.MPS(mps), Angular.Degree(deg), Distance.Meter(until_m))


PROFILES = ["g7_308", "g1_338", "g1_224", "min2_308", "vacuum_308", "wind_tail_308", "wind_multi_hot_coriolis", "pistol_g1", "g7_308_cross"]


def make(p: int, look_deg: float, cant_deg: float) -> Shot:
    kw = dict(bc=0.243, table=G7, weight=175, diam=0.308, length=1.26, mv=2700, sight=0.15, twist=10)
    atmo = Atmo(altitude=FT(0), pressure=Pressure.hPa(1013.25), temperature=Temperature.Celsius(15), humidity=0.0)
    winds = None
    lat = az = None
    if p == 1: kw.update(bc=0.45, table=G1, weight=300, diam=0.338, length=1.7, sight=0.1667, twist=9.5)
    if p == 2: kw.update(bc=0.25, table=G1, weight=55, diam=0.224, length=0.75, mv=3200, twist=7)
    if p == 3: kw.update(bc=0.3, table=MIN2, mv=2500)
    if p == 4: atmo = Vacuum()
    if p == 5: winds = [mkw(5, 180, 3000)]
    if p == 6:
        atmo = Atmo(altitude=FT(3000), pressure=Pressure.hPa(900), temperature=Temperature.Celsius(30), humidity=0.5)
        winds = [mkw(3, 45, 200), mkw(6, 100, 600), mkw(2, 270, 3000)]
        lat, az = 45.0, 90.0
        kw.update(twist=12)
    if p == 7: kw.update(bc=0.15, table=G1, weight=230, diam=0.452, length=0.68, mv=850, sight=0.1, twist=16)
    if p == 8: kw.update(bc=0.3, table=G7S); winds = [mkw(8, 90, 3000)]
    dm = DragModel(kw["bc"], kw["table"], weight=Weight.Grain(kw["weight"]), diameter=Distance.Inch(kw["diam"]), length=Distance.Inch(kw["length"]))
    ammo = Ammo(dm, Velocity.FPS(kw["mv"]))
    weapon = Weapon(sight_height=Distance.Foot(kw["sight"]), twist=Distance.Inch(kw["twist"]))
    return Shot(weapon=weapon, ammo=ammo, atmo=atmo, winds=winds, look_angle=Angular.Degree(look_deg),
                relative_angle=Angular.Degree(1.0), cant_angle=Angular.Degree(cant_deg), latitude=lat, azimuth=az)


RAW_KEYS = ["time", "mach", "position.x", "position.y", "position.z", "velocity.x", "velocity.y", "velocity.z"]
KEY_VALS = {
    "time": (0.0, 0.5, 1.5), "mach": (1116.4499224539381, 1.2, 900.0), "position.x": (300.0, 1500.0, 6000.0),
    "position.y": (0.5, 3.0, -2.0), "position.z": (0.05, 0.4, -0.3), "velocity.x": (2000.0, 1500.0, 700.0),
    "velocity.y": (10.0, 0.0, -30.0), "velocity.z": (0.5, 1.0, -0.5),
}


def run_combo(engine, tag: str, shot: Shot, p: int, text_dense: bool, quick: bool) -> None:
    # trajectories (+ dense output, get_at)
    for nm, rng, step, tstep, flags in (
        ("rng", 1500.0, 300.0, 0.0, TrajFlag.RANGE | TrajFlag.ZERO | TrajFlag.APEX | TrajFlag.MACH),
        ("time", 3000.0, 300.0, 0.25, TrajFlag.RANGE),
        ("short", 90.0, 10.0, 0.0, TrajFlag.RANGE),
    ):
        t = f"{tag} {nm}"
        try:
            hit = engine.integrate(shot, Distance.Foot(rng), Distance.Foot(step), tstep, flags, dense_output=True)
        except Exception as e:  # noqa: BLE001
            err(t, e); continue
        rows = hit.records if hasattr(hit, "records") else list(hit)
        base = getattr(hit, "base_data", None)
        w(f"{t} n={len(rows)} nbase={0 if base is None else len(base)} basehash={'-' if base is None else hashbd(base)} err={type(hit.error).__name__ if getattr(hit, 'error', None) else '-'}")
        for r in rows:
            td(t, r)
        if base is not None and text_dense and nm == "rng":
            for b in base:
                bd(t, b)
        if nm == "rng" and len(rows) >= 3:
            for attr in ("time", "distance", "height", "slant_height", "windage", "velocity", "drop_angle"):
                for k in (1, len(rows) // 2, len(rows) - 2):
                    a, b2 = getattr(rows[k], attr), getattr(rows[k + 1], attr)
                    av = a.raw_value if hasattr(a, "_rawval") else a
                    bv = b2.raw_value if hasattr(b2, "_rawval") else b2
                    for vi, v in enumerate((av, 0.5 * (av + bv), av + (bv - av) / 3.0)):
                        try:
                            r = hit.get_at(attr, v)
                            td(f"{t} get_at {attr} k={k} v{vi}", r)
                        except Exception as e:  # noqa: BLE001
                            err(f"{t} get_at {attr} k={k} v{vi}", e)
            for d in (None,):
                try:
                    td(f"{t} get_at_distance", hit.get_at_distance(Distance.Foot(450.0)))
                    td(f"{t} get_at_time", hit.get_at_time(0.37))
                except Exception as e:  # noqa: BLE001
                    err(f"{t} get_at_dist_time", e)
    # zero
    dists = (100.0, 300.0) if quick else (5.0, 100.0, 300.0, 800.0)
    for d in dists:
        t = f"{tag} d{d:g}"
        try:
            w(f"{t} zero_angle {fl(engine.zero_angle(shot, Distance.Meter(d)).raw_value)}")
        except Exception as e:  # noqa: BLE001
            err(f"{t} zero_angle", e)
        try:
            a, pt = engine.zero_point(shot, Distance.Meter(d))
            w(f"{t} zero_point angle {fl(a.raw_value)}"); td(f"{t} zero_point", pt)
        except Exception as e:  # noqa: BLE001
            err(f"{t} zero_point", e)
        if p != 4 and d <= 300.0:
            for lofted in (False, True):
                try:
                    w(f"{t} find_zero_angle lof{int(lofted)} {fl(engine.find_zero_angle(shot, Distance.Meter(d), lofted).raw_value)}")
                except Exception as e:  # noqa: BLE001
                    err(f"{t} find_zero_angle lof{int(lofted)}", e)
    # max range, apex
    for br in ((0.0, 90.0), (10.0, 60.0)):
        t = f"{tag} br{br[0]:g}"
        try:
            r, a = engine.find_max_range(shot, br)
            w(f"{t} maxrange {fl(r.raw_value)} {fl(a.raw_value)}")
        except Exception as e:  # noqa: BLE001
            err(f"{t} maxrange", e)
    try:
        td(f"{tag} apex", engine.find_apex(shot))
    except Exception as e:  # noqa: BLE001
        err(f"{tag} apex", e)
    # integrate_raw_at, every key
    if hasattr(engine, "integrate_raw_at"):
        for key in RAW_KEYS:
            for v in KEY_VALS[key]:
                t = f"{tag} raw_at {key} {v:g}"
                try:
                    raw, full = engine.integrate_raw_at(shot, key, v)
                    bd(t, raw); td(t, full)
                except Exception as e:  # noqa: BLE001
                    err(t, e)


def main() -> None:
    engine_cls = _EngineLoader.load(eng_id)
    engine = engine_cls({})
    w(f"# engine {eng_id} class {engine_cls.__module__}.{engine_cls.__name__}")
    fast = eng_id.startswith("python") or eng_id.startswith("scipy")
    pure = eng_id.startswith("python")
    profs = [0, 6] if pure else ([0, 1, 4, 5, 6] if fast else list(range(len(PROFILES))))
    if QUICK:
        profs = [0]
    looks = (0.0, 5.0, -5.0) if fast else (0.0, 5.0, -5.0, 10.0, -10.0)
    cants = ((0.0, 45.0),) if fast else ((0.0, 10.0), (0.0, 45.0), (0.0, 60.0), (5.0, 10.0))
    for p in profs:
        combos = [(l, 0.0) for l in looks] + list(cants)
        for look, cant in combos:
            shot = make(p, look, cant)
            tag = f"{PROFILES[p]} L{look:g} C{cant:g}"
            run_combo(engine, tag, shot, p, look == 0.0 and cant == 0.0, QUICK or fast)
        OUT.flush()
        print("done", PROFILES[p], file=sys.stderr, flush=True)
    OUT.close()


main()
