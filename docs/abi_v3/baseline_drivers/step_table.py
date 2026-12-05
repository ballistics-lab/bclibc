"""integration_step_count after each call kind, six cython engines, the benchmark shot + a short shot. usage: step_table.py <out>"""
import sys, warnings
warnings.simplefilter("ignore")
from py_ballisticcalc import Ammo, DragModel, TableG7, Shot, TrajFlag, Weapon, Atmo
from py_ballisticcalc.interface import _EngineLoader
from py_ballisticcalc.unit import Angular, Distance, Velocity, Weight
out = open(sys.argv[1], "w")
dm = DragModel(0.22, TableG7, weight=Weight.Gram(10), diameter=Distance.Centimeter(7.62), length=Distance.Centimeter(3.0))
ammo = Ammo(dm=dm, mv=Velocity.MPS(800))
def shot(): return Shot(weapon=Weapon(sight_height=Distance.Centimeter(4), twist=Distance.Centimeter(30)), ammo=ammo, atmo=Atmo.icao(), relative_angle=Angular.Degree(1.0))
for ep in ["cython+rk4", "cython+euler", "cython+verlet", "cython+rkck", "cython+dopri", "cython+tsitouras"]:
    e = _EngineLoader.load(ep)({})
    def rec(name, fn):
        try: fn(); n = e.integration_step_count
        except Exception as x: n = "EXC " + type(x).__name__
        out.write(f"{ep} {name} {n}\n")
    rec("integrate_2000m", lambda: e.integrate(shot(), Distance.Meter(2000), Distance.Meter(100), 0.0, TrajFlag.ALL))
    rec("integrate_100ft", lambda: e.integrate(shot(), Distance.Foot(100), Distance.Foot(10), 0.0, TrajFlag.RANGE))
    rec("integrate_dense_2000m", lambda: e.integrate(shot(), Distance.Meter(2000), Distance.Meter(100), 0.0, TrajFlag.RANGE, dense_output=True))
    rec("zero_angle_100m", lambda: e.zero_angle(shot(), Distance.Meter(100)))
    rec("zero_angle_2000m", lambda: e.zero_angle(shot(), Distance.Meter(2000)))
    rec("zero_point_300m", lambda: e.zero_point(shot(), Distance.Meter(300)))
    rec("find_zero_angle_lofted_300m", lambda: e.find_zero_angle(shot(), Distance.Meter(300), True))
    rec("find_max_range", lambda: e.find_max_range(shot()))
    rec("find_apex", lambda: e.find_apex(shot()))
    rec("raw_at_time_0.5", lambda: e.integrate_raw_at(shot(), "time", 0.5))
    rec("raw_at_time_0", lambda: e.integrate_raw_at(shot(), "time", 0.0))
    rec("raw_at_px_1000", lambda: e.integrate_raw_at(shot(), "position.x", 1000.0))
out.close()
