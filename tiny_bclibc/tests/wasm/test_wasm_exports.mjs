// test_wasm_exports.mjs -- smoke test of the tiny_bclibc WebAssembly modules (wasm/tiny_bclibc_wasm.c).
//
//   tiny_bclibc/build_wasm.sh                                   # -> tiny_bclibc/build/wasm/tiny_bclibc_{dp,sp}.wasm
//   node tiny_bclibc/tests/wasm/test_wasm_exports.mjs [wasm_dir]  # wasm_dir defaults to tiny_bclibc/build/wasm
//
// Not part of ctest (it needs the wasm build, which needs a wasm32 C toolchain). Checks that
//   * the modules import nothing and export the whole flat ABI, the Ridder-only zero searches included,
//   * tbw_find_zero_angle_ridder / tbw_find_zero_point_ridder agree with the Newton-first pair and hit the target,
//   * a target beyond the maximum range is OUT_OF_RANGE for the Ridder pair only, and the point entry has no point on the
//     zero-angle fast path (status RUNTIME), as the C entries of the same names,
//   * the raw point of tbw_integrate_at carries the SPEED OF SOUND in fps (not a Mach number), with and without a wind.
import fs from "fs";
import path from "path";
import { fileURLToPath } from "url";

const here = path.dirname(fileURLToPath(import.meta.url));
const dir = process.argv[2] ?? path.join(here, "..", "..", "build", "wasm");

const G7 = [
    [0.00, 0.1198], [0.05, 0.1197], [0.10, 0.1196], [0.15, 0.1194], [0.20, 0.1193], [0.25, 0.1194],
    [0.30, 0.1194], [0.35, 0.1194], [0.40, 0.1193], [0.45, 0.1193], [0.50, 0.1194], [0.55, 0.1193],
    [0.60, 0.1194], [0.65, 0.1197], [0.70, 0.1202], [0.725, 0.1207], [0.75, 0.1215], [0.775, 0.1226],
    [0.80, 0.1242], [0.825, 0.1266], [0.85, 0.1306], [0.875, 0.1368], [0.90, 0.1464], [0.925, 0.1660],
    [0.95, 0.2054], [0.975, 0.2993], [1.0, 0.3803], [1.025, 0.4015], [1.05, 0.4043], [1.075, 0.4034],
    [1.10, 0.4014], [1.125, 0.3987], [1.15, 0.3955], [1.20, 0.3884], [1.25, 0.3810], [1.30, 0.3732],
    [1.35, 0.3657], [1.40, 0.3580], [1.50, 0.3440], [1.55, 0.3376], [1.60, 0.3315], [1.65, 0.3260],
    [1.70, 0.3209], [1.75, 0.3160], [1.80, 0.3117], [1.85, 0.3078], [1.90, 0.3042], [1.95, 0.3010],
    [2.00, 0.2980], [2.05, 0.2951], [2.10, 0.2922], [2.15, 0.2892], [2.20, 0.2864], [2.25, 0.2835],
    [2.30, 0.2807], [2.35, 0.2779], [2.40, 0.2752], [2.45, 0.2725], [2.50, 0.2697], [2.55, 0.2670],
    [2.60, 0.2643], [2.65, 0.2615], [2.70, 0.2588], [2.75, 0.2561], [2.80, 0.2533], [2.85, 0.2506],
    [2.90, 0.2479], [2.95, 0.2451], [3.00, 0.2424], [3.10, 0.2368], [3.20, 0.2313], [3.30, 0.2258],
    [3.40, 0.2205], [3.50, 0.2154], [3.60, 0.2106], [3.70, 0.2060], [3.80, 0.2017], [3.90, 0.1975],
    [4.00, 0.1935], [4.20, 0.1861], [4.40, 0.1793], [4.60, 0.1730], [4.80, 0.1672], [5.00, 0.1618],
];

const OK = 0, ERR_RUNTIME = 1, ERR_OUT_OF_RANGE = 2, KEY_POS_X = 2;
const FT = 1 / 0.3048;
let failures = 0;
function check(cond, msg) {
  if (!cond) { failures++; console.log("FAIL: " + msg); }
}

async function open(file) {
  const bytes = fs.readFileSync(path.join(dir, file));
  const mod = new WebAssembly.Module(bytes);
  check(WebAssembly.Module.imports(mod).length === 0, `${file} imports ${JSON.stringify(WebAssembly.Module.imports(mod))}`);
  const names = new Set(WebAssembly.Module.exports(mod).map((e) => e.name));
  for (const n of ["tbw_input", "tbw_output", "tbw_output_len", "tbw_integrate", "tbw_integrate_at", "tbw_find_zero_angle",
                   "tbw_find_zero_point", "tbw_find_zero_angle_ridder", "tbw_find_zero_point_ridder", "tbw_find_apex",
                   "tbw_find_max_range"])
    check(names.has(n), `${file} does not export ${n}`);
  return new WebAssembly.Instance(mod, {}).exports;
}

// .308 168 gr G7, 2750 fps, standard atmosphere at 3000 ft, optional constant wind (fps, direction_from rad; 0 = tail wind)
function load(x, wind_fps = 0, wind_dir = 0, elevation = 0) {
  const nw = wind_fps ? 1 : 0, n = 26 + 2 * G7.length + 4 * nw;
  const a = new Float64Array(x.memory.buffer, x.tbw_input(n), n);
  const v = [0.223, 168, 0.308, 1.282, 2750, 0.1, 0, 15, 1013.25, 3000, 0.5, 0, elevation, 0, 0, NaN, NaN,
             1, 5e-6, 50, -15000, 40, -9.80665 / 0.3048, -1500, G7.length, nw];
  for (const p of G7) v.push(p[0]);
  for (const p of G7) v.push(p[1]);
  if (nw) v.push(wind_fps, wind_dir, 1e9, 1e9);
  a.set(v);
}
const out = (x) => new Float64Array(x.memory.buffer, x.tbw_output(), x.tbw_output_len()).slice();

async function run(file, single) {
  console.log("== " + file);
  const x = await open(file);
  const angTol = single ? 2e-4 : 5e-5;
  for (const dist of [300, 1000, 2500]) {
    load(x);
    check(x.tbw_find_zero_angle_ridder(dist) === OK, `ridder angle ${dist} ft`);
    const ar = out(x)[1];
    load(x);
    check(x.tbw_find_zero_angle(dist) === OK, `newton angle ${dist} ft`);
    const an = out(x)[1];
    check(Math.abs(ar - an) < angTol, `${dist} ft: ridder angle ${ar} vs find_zero_angle ${an}`);
    load(x);
    check(x.tbw_find_zero_point_ridder(dist) === OK, `ridder point ${dist} ft`);
    const o = out(x);
    check(Math.abs(o[1] - ar) < angTol, `${dist} ft: point angle ${o[1]} vs angle ${ar}`);
    // row layout: time, distance, velocity, mach, height, ...: the point is at the target distance, at the line of sight
    check(Math.abs(o[2 + 1] - dist) < (single ? 0.5 : 1e-3), `${dist} ft: point distance ${o[3]}`);
    check(Math.abs(o[2 + 4]) < (single ? 0.05 : 0.02), `${dist} ft: point height ${o[6]} ft is not the line of sight`);
    console.log(`  ${dist} ft: ridder ${ar.toFixed(7)} rad, newton ${an.toFixed(7)} rad, point height ${o[6].toExponential(2)} ft`);
  }
  load(x);
  check(x.tbw_find_zero_angle_ridder(1e6) === ERR_OUT_OF_RANGE, "ridder angle beyond the maximum range is OUT_OF_RANGE");
  load(x);
  check(x.tbw_find_zero_point_ridder(1e6) === ERR_OUT_OF_RANGE, "ridder point beyond the maximum range is OUT_OF_RANGE");
  load(x);
  check(x.tbw_find_zero_point_ridder(0.001) === ERR_RUNTIME, "ridder point on the fast path has no point (RUNTIME)");
  check(x.tbw_find_zero_point(0.001) === ERR_RUNTIME, "point on the fast path has no point (RUNTIME)");

  // raw point of integrate_at: mach = speed of sound (fps), the row's ground speed / mach = velocity
  for (const [name, fps, dir] of [["no wind", 0, 0], ["tail wind", 60, 0], ["head wind", 60, Math.PI]]) {
    for (const px of [984.25, 2625]) {
      load(x, fps, dir, 0.03);
      check(x.tbw_integrate_at(KEY_POS_X, px) === OK, `integrate_at ${name} ${px}`);
      const o = out(x);
      const speed = Math.hypot(o[5], o[6], o[7]), sound = o[8];
      const row_velocity = o[9 + 2], row_mach = o[9 + 3];
      check(sound > 1000 && sound < 1200, `${name} x=${px}: raw mach ${sound} is not a speed of sound in fps`);
      check(Math.abs(speed / sound - row_mach) < (single ? 1e-4 : 1e-9) * row_mach, `${name} x=${px}: raw speed ${speed} / ${sound} vs row mach ${row_mach}`);
      check(Math.abs(row_velocity - speed) < (single ? 1e-2 : 1e-6), `${name} x=${px}: row velocity ${row_velocity} vs raw ${speed}`);
      console.log(`  ${name} x=${px}: raw.mach (speed of sound) ${sound.toFixed(4)} fps, row mach ${row_mach.toFixed(5)}`);
    }
  }
}

await run("tiny_bclibc_dp.wasm", false);
await run("tiny_bclibc_sp.wasm", true);
if (failures) { console.log(`${failures} check(s) failed`); process.exit(1); }
console.log("wasm exports: all checks passed");
