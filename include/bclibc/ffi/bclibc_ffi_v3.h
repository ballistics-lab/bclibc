/**
 * bclibc_ffi_v3.h -- the bclibc C ABI, version 3 (engine descriptor).
 *
 * Plain C99: `stdint.h` only. No C++ type crosses this interface. Every scalar in a struct or in a signature is a
 * `double`, an `int32_t`, a `char[]`, a pointer or an opaque handle.
 *
 * STATUS (phases 2 to 4 of the ABI v3 work): this header sits next to the v2 header `bclibc_ffi.h`, because the two
 * declare types of the same names (Shot, Error, Config, ...) that differ in layout and must not be seen by one
 * translation unit together. Once the v2 API is removed, this text is folded into `bclibc_ffi.h` and this file goes.
 * Only the layout (`BCLIBCFFI_get_layout`) is implemented in the library so far; every other function declared here is
 * a contract that the later phases implement.
 *
 * What is frozen, and when
 * ------------------------
 * The CONTENT of this header (types, layouts, enum values, signatures, documented behaviour) is frozen at the end of
 * phase 2. The SYMBOL BINDING is frozen at the end of phase 5, not before: four exported names, `get_layout`,
 * `base_traj_interpolate`, `interpolate_2pt` and `interpolate_trajectory_data`, are mapped onto `BCLIBCFFI_v3_*` names
 * while the v2 API exists (see the COEXISTENCE note below) and take their final names only when this text is folded into
 * `bclibc_ffi.h` (phase 5). No consumer may bind to this library (dlsym, ctypes, ffigen, a wasm export table) before
 * then; consumers start after phase 5.
 *
 * Versioning and growth
 * ---------------------
 * `BCLIBCFFI_ABI_VERSION_MAJOR/MINOR/PATCH` (3.0.0) are the version of this interface. `BCLIBCFFI_get_version()` returns
 * a string that STARTS WITH "MAJOR.MINOR.PATCH" of the ABI (the build may append a suffix, for example a git describe
 * tail); a wrapper compares the prefix, not the whole string. Policy:
 *  - structs never grow and have no reserved tails: a member is never added to, removed from, moved in or resized in an
 *    existing struct. New data arrives as a new function or a new struct. A layout change is an ABI MAJOR bump.
 *  - new enum values and new status codes may be added in a minor version: a consumer must treat an unknown value of
 *    any enum (status, termination reason, flag bit, key) defensively, never as undefined behaviour.
 *  - the `reserved*` members are padding for the layout rule below, not room for growth.
 *
 * Rules of the whole interface
 * ----------------------------
 *  - Enums are `typedef enum` value lists only. Every member and every parameter that carries one is an `int32_t`,
 *    because the size of an enum is implementation-defined for ctypes, ffigen and wasm.
 *  - Counts and indices are `int32_t`, never 64-bit or `size_t` types (a 64-bit parameter becomes BigInt in JS).
 *  - Layout: every struct is padded by hand with `int32_t reserved*` members, so no padding is inserted between or
 *    before members. Every `double` member, nested structs included, sits at an offset that is a multiple of 8 (the
 *    members are not always ordered doubles first: `BCLIBCFFI_Config`, `BCLIBCFFI_Error`, `BCLIBCFFI_ZeroInit` and
 *    `BCLIBCFFI_ZeroPointResult` have `int32_t` members before or between doubles), and the pointers of a struct come
 *    last. Offsets are therefore the same on x86_64, aarch64, i386 (where a double inside a struct is aligned to 4), and
 *    wasm32. Only the
 *    offsets of pointer members and the size of a struct that holds pointers depend on the pointer size and on the
 *    alignment of double (`BCLIBCFFI_Shot`: 176 bytes with 8-byte pointers; 168 on wasm32, ARM32 and MSVC x86, where
 *    the compiler adds 4 bytes of TAIL padding after the 4-byte `winds` pointer because double is 8-aligned; 164 on
 *    SysV i386 only, where double is 4-aligned in a struct). `BCLIBCFFI_get_layout` reports what this build has.
 *  - Status codes: every fallible function returns an `int32_t` status, the same value as `err->code`. `err` may be
 *    NULL; only the return value then reports the failure. Every other pointer parameter is non-NULL unless it is
 *    marked nullable; a NULL one gives BCLIBCFFI_ERR_INVALID_ARGUMENT with the message "<function>: NULL argument".
 *  - Out-parameters are written only on BCLIBCFFI_OK, except where a function says otherwise.
 *  - No function throws (the library is built without exceptions). An out-of-memory condition is reported only by the
 *    two `*_create` functions (BCLIBCFFI_ERR_RUNTIME); an allocation failure inside `integrate`, `traj_seq_append` or
 *    `set_shot` (a growing vector) may terminate the process.
 *  - The library has no global mutable state.
 *
 * Finite-math builds only
 * -----------------------
 * The conventions that use NaN as "not set" (`latitude_deg`, `azimuth_deg`, and a NaN `calc_step`, which means the
 * method default) and the core's finite checks (gravity, the integration state) need a compiler mode that keeps NaN
 * and Inf. `-ffast-math`, `-Ofast` and `-ffinite-math-only` are unsupported, for the library and for every consumer
 * that builds code against it: the core emits a compile-time warning for them, it does not stop the build. A consumer's
 * build files must not pass those flags.
 *
 * Error messages are verbatim
 * ---------------------------
 * `BCLIBCFFI_Error.message` is the core's `what()` text, byte for byte (ASCII, truncated to 511 bytes). The ABI does
 * not strip or rewrite anything. The core puts a kind prefix on some messages ("Value error (...)", "Runtime error
 * (...)"; for example the gravity message and the `find_apex` barrel <= 0 text). A wrapper that shows such a text next
 * to a pure-Python engine's strips it itself. The rule every wrapper implements: if the message starts with
 * "Value error (" or "Runtime error (", drop that prefix and the LAST ')' of the message (only when that ')' lies after
 * the prefix) and keep the text after it, e.g. "Value error (X)." gives "X." and "Runtime error (X)" gives "X". Any
 * other text, including the complete messages of the zero-finding errors, passes through unchanged. Messages that
 * originate in this ABI read "BCLIBCFFI_<function>: <reason>".
 *
 * Thread safety
 * -------------
 * Distinct engines and distinct trajectory sequences may be used concurrently from any threads. One engine must not
 * be used by two threads at once: that covers any two calls on the same `eng`, including `set_shot` together with an
 * operation, and reads of the records pointer. A sequence allows concurrent `const` calls; `append`, and an
 * `integrate` into the sequence, need exclusive access. The tolerance setters are atomic in the core, but under the
 * rule above they are still "one thread per engine". `*_destroy` may run on any thread (a garbage collector's
 * finalizer, for example), but never concurrently with another call on the same handle.
 */

#ifndef BCLIBC_FFI_V3_H
#define BCLIBC_FFI_V3_H

#ifdef BCLIBC_FFI_H
#error "bclibc_ffi_v3.h and bclibc_ffi.h (v2) declare the same type names with different layouts: include one of them per translation unit"
#endif

#include <stdint.h>

/** The version of this interface (see "Versioning and growth" above). */
#define BCLIBCFFI_ABI_VERSION_MAJOR 3
#define BCLIBCFFI_ABI_VERSION_MINOR 0
#define BCLIBCFFI_ABI_VERSION_PATCH 0

// ============================================================================
// Symbol visibility (as in v2)
//
// A binding generator that parses this header itself, without a C preprocessor in front of it, defines
// BCLIBC_FFI_PARSE_ONLY first: BCLIBC_API then expands to nothing. The library itself is never built with it.
// ============================================================================
#if defined(BCLIBC_FFI_PARSE_ONLY) && defined(BCLIBC_FFI_EXPORT)
#error "BCLIBC_FFI_PARSE_ONLY empties BCLIBC_API, so a library built with it exports nothing on Windows: do not define it with BCLIBC_FFI_EXPORT"
#endif
#if defined(BCLIBC_FFI_PARSE_ONLY)
#define BCLIBC_API
#elif defined(_WIN32)
#ifdef BCLIBC_FFI_EXPORT
#define BCLIBC_API __declspec(dllexport)
#else
#define BCLIBC_API __declspec(dllimport)
#endif
#else
#define BCLIBC_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C"
{
#endif

    /* ---- BCLIBCFFI_V3_BEGIN ------------------------------------------------------------------------------------- */

    /*
     * COEXISTENCE WITH v2 (temporary, removed with the v2 API). The v2 library exports four functions under the same
     * names as v3 with incompatible meanings or struct layouts (a different `BCLIBCFFI_Error`, a different layout
     * table). While both ABIs live in one library, the v3 definitions of those four carry a `BCLIBCFFI_v3_` prefix in
     * the binary and these macros map the final names onto them, so v3 sources and tests spell only the final names. The
     * macros and the prefix disappear together with the v2 API.
     *
     * Limits of the macros: they rename identifiers in C and C++ sources and do not touch strings. A symbol lookup by
     * the final name (dlsym, ctypes, a wasm export table, an FFI loader) binds to the v2 function, which has a
     * different `BCLIBCFFI_Error` layout, so it must not be used for these four names while v2 exists. The layout test
     * links the prefixed names. A binding generator that runs the preprocessor emits `BCLIBCFFI_v3_*` names; they change
     * again when the prefix goes (phase 5), so such a binding is regenerated then.
     */
    /* BCLIBCFFI_V3_COEXIST_BEGIN */
#define BCLIBCFFI_get_layout BCLIBCFFI_v3_get_layout
#define BCLIBCFFI_base_traj_interpolate BCLIBCFFI_v3_base_traj_interpolate
#define BCLIBCFFI_interpolate_2pt BCLIBCFFI_v3_interpolate_2pt
#define BCLIBCFFI_interpolate_trajectory_data BCLIBCFFI_v3_interpolate_trajectory_data
    /* BCLIBCFFI_V3_COEXIST_END */

    // ============================================================================
    // Opaque handles
    // ============================================================================

    /** An engine: owns the core engine, the integrator of an adaptive method, and the records buffers. */
    typedef struct BCLIBCFFI_Engine BCLIBCFFI_Engine;
    /** A dense trajectory: owns a vector of BaseTrajData steps. */
    typedef struct BCLIBCFFI_TrajSeq BCLIBCFFI_TrajSeq;

    // ============================================================================
    // Enums (values are frozen; they travel as int32_t)
    // ============================================================================

    typedef enum BCLIBCFFI_Status
    {
        BCLIBCFFI_OK = 0,
        BCLIBCFFI_ERR_SOLVER_RUNTIME = 1, /**< Solver runtime failure; also a non-finite integration state (NaN or Inf in position or velocity). */
        BCLIBCFFI_ERR_OUT_OF_RANGE = 2,   /**< f64_0 requested_distance_ft, f64_1 max_range_ft, f64_2 look_angle_rad. */
        BCLIBCFFI_ERR_ZERO_FINDING = 3,   /**< f64_0 zero_finding_error (ft), f64_1 last_barrel_elevation_rad, i32_0 iterations_count. Also the false-root check ("No continuous lofted|low zero: ..."): f64_0 = |f(root)|, f64_1 = angle, i32_0 = iterations. */
        BCLIBCFFI_ERR_INTERCEPTION = 4,   /**< `raw_data` and `full_data` of the Error hold the last valid point. */
        /* 5 is reserved: the v2 catch-all kind. It is never returned. */
        BCLIBCFFI_ERR_DOMAIN = 6,           /**< f64_0 lhs, f64_1 rhs (a degenerate interpolation segment, equal key values). */
        BCLIBCFFI_ERR_INVALID_ARGUMENT = 7, /**< An unacceptable argument: NULL, an unknown key or method, a drag table of fewer than 2 points, a gravity constant that is not finite and negative. */
        BCLIBCFFI_ERR_OUT_OF_BOUNDS = 8,    /**< f64_0 requested, f64_1 minimum, f64_2 maximum (an index or a value outside the data). */
        BCLIBCFFI_ERR_LOGIC = 9,            /**< No method, no config or no shot set; an empty integrate function. */
        BCLIBCFFI_ERR_RUNTIME = 10,         /**< Any other failure at run time; out of memory in a `*_create`. */
    } BCLIBCFFI_Status;

    typedef enum BCLIBCFFI_IntegrationMethod
    {
        BCLIBCFFI_INTEGRATION_NONE = -1, /**< No integrate function: every operation returns BCLIBCFFI_ERR_LOGIC. */
        BCLIBCFFI_INTEGRATION_RK4 = 0,
        BCLIBCFFI_INTEGRATION_EULER = 1,
        BCLIBCFFI_INTEGRATION_VELOCITY_VERLET = 2,
        /** EXPERIMENTAL -- see bclibc/cash_karp.hpp's doc comment before relying on this for anything
         * accuracy-sensitive: known event-interpolation regressions under this method's sparse/irregular step spacing. */
        BCLIBCFFI_INTEGRATION_CASH_KARP = 3,
        BCLIBCFFI_INTEGRATION_DORMAND_PRINCE = 4,
        /** Adaptive Tsitouras 5(4) ("Tsit5"): same FSAL shape and step-size controller as DORMAND_PRINCE. */
        BCLIBCFFI_INTEGRATION_TSITOURAS = 5,
    } BCLIBCFFI_IntegrationMethod;

    typedef enum BCLIBCFFI_TrajFlag
    {
        BCLIBCFFI_TRAJ_FLAG_NONE = 0,
        BCLIBCFFI_TRAJ_FLAG_ZERO_UP = 1,
        BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN = 2,
        BCLIBCFFI_TRAJ_FLAG_ZERO = 3,
        BCLIBCFFI_TRAJ_FLAG_MACH = 4,
        BCLIBCFFI_TRAJ_FLAG_RANGE = 8,
        BCLIBCFFI_TRAJ_FLAG_APEX = 16,
        BCLIBCFFI_TRAJ_FLAG_ALL = 31,
        BCLIBCFFI_TRAJ_FLAG_MRT = 32,
    } BCLIBCFFI_TrajFlag;

    typedef enum BCLIBCFFI_TerminationReason
    {
        BCLIBCFFI_TERM_NO_TERMINATE = 0,
        BCLIBCFFI_TERM_TARGET_RANGE_REACHED = 1,
        BCLIBCFFI_TERM_MINIMUM_VELOCITY_REACHED = 2,
        BCLIBCFFI_TERM_MAXIMUM_DROP_REACHED = 3,
        BCLIBCFFI_TERM_MINIMUM_ALTITUDE_REACHED = 4,
        BCLIBCFFI_TERM_HANDLER_REQUESTED_STOP = 5,
    } BCLIBCFFI_TerminationReason;

    /** Interpolation key for BaseTrajData fields. */
    typedef enum BCLIBCFFI_BaseTrajInterpKey
    {
        BCLIBCFFI_INTERP_KEY_TIME = 0,
        BCLIBCFFI_INTERP_KEY_MACH = 1,
        BCLIBCFFI_INTERP_KEY_POS_X = 2,
        BCLIBCFFI_INTERP_KEY_POS_Y = 3,
        BCLIBCFFI_INTERP_KEY_POS_Z = 4,
        BCLIBCFFI_INTERP_KEY_VEL_X = 5,
        BCLIBCFFI_INTERP_KEY_VEL_Y = 6,
        BCLIBCFFI_INTERP_KEY_VEL_Z = 7,
    } BCLIBCFFI_BaseTrajInterpKey;

    /** Interpolation key for TrajectoryData fields. */
    typedef enum BCLIBCFFI_TrajectoryInterpKey
    {
        BCLIBCFFI_TRAJ_KEY_TIME = 0,
        BCLIBCFFI_TRAJ_KEY_DISTANCE = 1,
        BCLIBCFFI_TRAJ_KEY_VELOCITY = 2,
        BCLIBCFFI_TRAJ_KEY_MACH = 3,
        BCLIBCFFI_TRAJ_KEY_HEIGHT = 4,
        BCLIBCFFI_TRAJ_KEY_SLANT_HEIGHT = 5,
        BCLIBCFFI_TRAJ_KEY_DROP_ANGLE = 6,
        BCLIBCFFI_TRAJ_KEY_WINDAGE = 7,
        BCLIBCFFI_TRAJ_KEY_WINDAGE_ANGLE = 8,
        BCLIBCFFI_TRAJ_KEY_SLANT_DISTANCE = 9,
        BCLIBCFFI_TRAJ_KEY_ANGLE = 10,
        BCLIBCFFI_TRAJ_KEY_DENSITY_RATIO = 11,
        BCLIBCFFI_TRAJ_KEY_DRAG = 12,
        BCLIBCFFI_TRAJ_KEY_ENERGY = 13,
        BCLIBCFFI_TRAJ_KEY_OGW = 14,
        BCLIBCFFI_TRAJ_KEY_FLAG = 15,
    } BCLIBCFFI_TrajectoryInterpKey;

    typedef enum BCLIBCFFI_InterpMethod
    {
        BCLIBCFFI_INTERP_PCHIP = 0,
        BCLIBCFFI_INTERP_LINEAR = 1,
    } BCLIBCFFI_InterpMethod;

    typedef enum BCLIBCFFI_ZeroInitStatus
    {
        BCLIBCFFI_ZERO_INIT_CONTINUE = 0,
        BCLIBCFFI_ZERO_INIT_DONE = 1,
    } BCLIBCFFI_ZeroInitStatus;

    // ============================================================================
    // Structs. Every member is listed; the `reserved*` members are padding and are written as 0.
    // ============================================================================

    /**
     * One accepted integration step (64 bytes). Position in ft (x downrange, y height, z windage), velocity in ft/s.
     * `mach` is the LOCAL SPEED OF SOUND in ft/s at the step's altitude (the "Mach 1" speed), NOT a Mach number
     * (contrast `BCLIBCFFI_TrajectoryData.mach`). `BCLIBCFFI_INTERP_KEY_MACH` therefore searches and interpolates the
     * speed of sound. A step that a caller builds by hand and passes to `trajectory_data_from_base` may carry
     * `mach == 0`: the speed of sound is then computed from the altitude `py`.
     */
    typedef struct BCLIBCFFI_BaseTrajData
    {
        double time; /**< s */
        double px;
        double py;
        double pz;
        double vx;
        double vy;
        double vz;
        double mach;
    } BCLIBCFFI_BaseTrajData;

    /**
     * One record of a trajectory (128 bytes on every target; `reserved` removes the i386 124/128 difference).
     * Units are those of the member names: feet, ft/s, radians, ft-lb, pounds. `mach` is a Mach number (speed over the
     * local speed of sound), unlike `BCLIBCFFI_BaseTrajData.mach`.
     */
    typedef struct BCLIBCFFI_TrajectoryData
    {
        double time;
        double distance_ft;
        double velocity_fps;
        double mach;
        double height_ft;
        double slant_height_ft;
        double drop_angle_rad;
        double windage_ft;
        double windage_angle_rad;
        double slant_distance_ft;
        double angle_rad;
        double density_ratio;
        double drag;
        double energy_ft_lb;
        double ogw_lb;
        int32_t flag;     /**< BCLIBCFFI_TrajFlag */
        int32_t reserved; /**< 0 */
    } BCLIBCFFI_TrajectoryData;

    /**
     * Error output (744 bytes), filled by every fallible function on failure; on entry a function sets
     * code = 0, message[0] = 0, f64_* = 0 and i32_0 = 0. What f64_0..f64_2 and i32_0 hold depends on `code`
     * (see BCLIBCFFI_Status); the fields a code does not use are 0. `f64_0` is at offset 520 on every target only
     * because `reserved0` comes first.
     *
     * `raw_data` and `full_data` are written only on BCLIBCFFI_ERR_INTERCEPTION (the last valid point); they are not
     * cleared on any other code and are valid only when `code == BCLIBCFFI_ERR_INTERCEPTION`.
     */
    typedef struct BCLIBCFFI_Error
    {
        int32_t code; /**< BCLIBCFFI_Status */
        int32_t reserved0;
        char message[512]; /**< NUL-terminated; the core's what() text verbatim (see the header notes). */
        double f64_0;
        double f64_1;
        double f64_2;
        int32_t i32_0;
        int32_t reserved1;
        BCLIBCFFI_BaseTrajData raw_data;
        BCLIBCFFI_TrajectoryData full_data;
    } BCLIBCFFI_Error;

    /**
     * Engine configuration (56 bytes). `cGravityConstant` is in ft/s^2 with the y axis pointing up, so it is NEGATIVE:
     * the default is -32.17404855643044 (= -9.80665 / 0.3048). Zero, a positive value, NaN or infinity is rejected by
     * every operation with BCLIBCFFI_ERR_INVALID_ARGUMENT and the message
     * "Value error (gravity_constant must be negative and finite, in ft/s^2 with the y axis up, e.g. -32.17404855643044;
     * got zero, a positive value, NaN or infinity)." (verbatim, with the "Value error (" prefix); an integration with a
     * zero or positive value would never reach a terminator. `BCLIBCFFI_engine_set_config` itself does not validate.
     */
    typedef struct BCLIBCFFI_Config
    {
        double cStepMultiplier;
        double cZeroFindingAccuracy; /**< ft */
        double cMinimumVelocity;     /**< ft/s */
        double cMaximumDrop;         /**< ft */
        int32_t cMaxIterations;
        int32_t reserved;
        double cGravityConstant; /**< ft/s^2, negative (y up); default -32.17404855643044 */
        double cMinimumAltitude; /**< ft */
    } BCLIBCFFI_Config;

    /**
     * A wind segment (32 bytes). Segments are listed in order of `until_distance_ft`; the wind of a segment applies up to
     * its `until_distance_ft` (the downrange x of the trajectory, in feet), and beyond the last segment there is no wind.
     * `direction_from_rad` is the direction the wind comes FROM, in radians, as the core converts it: the wind vector is
     * `(velocity_fps * cos(direction), 0, velocity_fps * sin(direction))` in the (x downrange, y up, z windage) frame, so
     * 0 is a tailwind (blowing downrange) and pi/2 is a wind that blows toward +z.
     */
    typedef struct BCLIBCFFI_Wind
    {
        double velocity_fps;
        double direction_from_rad;
        double until_distance_ft;
        double max_distance_ft; /**< Stored by the core's wind segment and not read by any computation: it has no effect. Pass any value. */
    } BCLIBCFFI_Wind;

    /**
     * The shot, in natural units. 176 bytes with 8-byte pointers; 168 on wasm32, ARM32 and MSVC x86 (4 bytes of tail
     * padding); 164 on SysV i386 only. It has no `config` and no
     * `method` member (those are engine state) and no stability coefficient: the engine computes the Miller stability
     * coefficient itself when `BCLIBCFFI_engine_set_shot` builds the core shot (exactly what the former per-call
     * conversion did, which passed 0 and let the core compute it). Member names are those of v2 and of the core's shot.
     *
     * The pointers (`mach_data`, `cd_data`, `winds`) are borrowed for the duration of `BCLIBCFFI_engine_set_shot` only.
     *
     * Drag table (the caller's responsibility, not checked beyond the count: parity with the previous extensions):
     * `mach_data` strictly increasing and finite, `cd_data` finite, and `bc > 0`. A table that breaks this gives an
     * unspecified result (a failed or non-finite integration at best).
     *
     * Aim: `barrel_elevation_rad` and `barrel_azimuth_rad` are read by `integrate` and `find_apex`. The search
     * operations OVERWRITE them in the engine (see the aim note at BCLIBCFFI_engine_integrate); with
     * `cant_angle_rad != 0` they also ignore `barrel_azimuth_rad`.
     */
    typedef struct BCLIBCFFI_Shot
    {
        double bc;
        double weight_grain;
        double diameter_inch;
        double length_inch;
        double muzzle_velocity_fps;
        double sight_height_ft;
        double twist_inch; /**< barrel twist in inches per turn; the SIGN is the twist direction: > 0 right-hand (spin drift toward +z), < 0 left-hand (toward -z), 0 = no spin drift */
        double temp_c;
        double pressure_hpa; /**< <= 0 is a vacuum: zero density, drag-free flight. NaN is not a vacuum: it gives BCLIBCFFI_ERR_SOLVER_RUNTIME. */
        double altitude_ft;
        double humidity; /**< relative humidity: a value <= 1.0 is a fraction, a value > 1.0 is read as a percent (and divided by 100) */
        double look_angle_rad;
        double barrel_elevation_rad;
        double barrel_azimuth_rad;
        double cant_angle_rad; /**< != 0 selects the exact canted frame in every search operation */
        double latitude_deg;   /**< NaN = no Coriolis (needs a finite-math build) */
        double azimuth_deg;    /**< NaN = flat-fire drift only (ditto) */
        /**
         * Integration step, by method (the core reads it as it is):
         *  - RK4, Velocity Verlet and the adaptive methods: a time step in SECONDS;
         *  - Euler: a DISTANCE step in FEET (the time step of each iteration is calc_step / speed, where speed is the
         *    AIR-RELATIVE speed |v - wind|, clamped to >= 1 ft/s; not the ground speed).
         * `> 0` is used as it is. `<= 0` or NaN selects the method default times `cStepMultiplier` of the engine config:
         * 0.0025 (RK4, Cash-Karp, Dormand-Prince, Tsitouras), 0.001 (Velocity Verlet), 0.5 (Euler); that needs
         * `BCLIBCFFI_engine_set_config` first.
         */
        double calc_step;
        int32_t drag_table_size;
        int32_t wind_count;
        const double *mach_data; /**< borrowed for the duration of set_shot only */
        const double *cd_data;   /**< ditto; same count as mach_data (drag_table_size, at least 2) */
        const BCLIBCFFI_Wind *winds; /**< ditto; may be NULL when wind_count == 0 */
    } BCLIBCFFI_Shot;

    typedef struct BCLIBCFFI_MaxRangeResult
    {
        double max_range_ft;
        double angle_at_max_rad;
    } BCLIBCFFI_MaxRangeResult;

    /**
     * Result of a zero solve (144 bytes). `point` is the terminal RANGE point evaluated by the successful zero-finding
     * iteration (no separate final integration) and is valid only if `has_point` is 1. `has_point` is an int32_t because
     * the size of a C `_Bool` is not fixed for every binding generator; a fast-path result has `has_point == 0` with
     * BCLIBCFFI_OK, and the wrapper decides what to do.
     */
    typedef struct BCLIBCFFI_ZeroPointResult
    {
        double angle_rad;
        BCLIBCFFI_TrajectoryData point;
        int32_t has_point;
        int32_t reserved;
    } BCLIBCFFI_ZeroPointResult;

    /** Mirrors the core's zero-initialisation data (48 bytes). */
    typedef struct BCLIBCFFI_ZeroInit
    {
        int32_t status; /**< BCLIBCFFI_ZeroInitStatus */
        int32_t reserved;
        double look_angle_rad;
        double slant_range_ft;
        double target_x_ft;
        double target_y_ft;
        double start_height_ft;
    } BCLIBCFFI_ZeroInit;

    /** Step counters (16 bytes). */
    typedef struct BCLIBCFFI_StepStats
    {
        int32_t integration_step_count; /**< the last integration of ANY operation, read live */
        int32_t accepted;               /**< adaptive integrator's last run; 0 for the fixed methods */
        int32_t rejected;               /**< ditto */
        int32_t reserved;
    } BCLIBCFFI_StepStats;

    // ============================================================================
    // General
    // ============================================================================

    /** The layout table of `BCLIBCFFI_get_layout` has this many values. */
#define BCLIBCFFI_LAYOUT_FIELD_COUNT 97

    /**
     * The library version: a static string, never freed. It starts with "MAJOR.MINOR.PATCH" of the ABI
     * (BCLIBCFFI_ABI_VERSION_*), optionally followed by a build suffix (for example a git describe tail).
     */
    BCLIBC_API const char *BCLIBCFFI_get_version(void);

    /**
     * Layout introspection: an index and self-consistency aid only (the offsets above are the contract).
     *
     * Writes, for every struct in this order, `sizeof` and then the `offsetof` of every member in declaration order,
     * reserved members and nested struct members included, a char array counted once (a positional list of int32_t):
     * BaseTrajData (1 + 8), TrajectoryData (1 + 17), Error (1 + 10), Config (1 + 8), Wind (1 + 4), Shot (1 + 23),
     * MaxRangeResult (1 + 2), ZeroPointResult (1 + 4), ZeroInit (1 + 7), StepStats (1 + 4).
     *
     * @param out      Buffer of at least `out_len` int32 elements; nullable only with out_len == 0.
     * @param out_len  Capacity of `out`; a negative value counts as 0.
     * @return BCLIBCFFI_LAYOUT_FIELD_COUNT always; writes min(out_len, BCLIBCFFI_LAYOUT_FIELD_COUNT) values. With
     *         `out == NULL` and `out_len > 0` it still returns the count and writes nothing (no status, no error: this
     *         function has no `err`).
     */
    BCLIBC_API int32_t BCLIBCFFI_get_layout(int32_t *out, int32_t out_len);

    // ============================================================================
    // Engine lifecycle
    // ============================================================================

    /** New engine: method NONE, no config, no shot, stats 0. `*out` is NULL on failure (BCLIBCFFI_ERR_RUNTIME: out of memory). */
    BCLIBC_API int32_t BCLIBCFFI_engine_create(BCLIBCFFI_Engine **out, BCLIBCFFI_Error *err);

    /** NULL-safe; `void(T*)` so a finalizer can use it directly. Any thread; never concurrently with another call on `eng`. */
    BCLIBC_API void BCLIBCFFI_engine_destroy(BCLIBCFFI_Engine *eng);

    /**
     * Installs the integrate function (fixed methods) or a fresh integrator held in the engine (adaptive methods,
     * tolerances 1e-6 / 1e-6); NONE empties it. An unknown value gives BCLIBCFFI_ERR_INVALID_ARGUMENT and leaves the engine unchanged.
     * Every call with an adaptive method builds a fresh integrator, so it RESETS the tolerances to 1e-6 / 1e-6 (also when
     * the method is the one already set): call `BCLIBCFFI_engine_set_tolerances` after `set_method`, not before. A
     * `calc_step` that `set_shot` already resolved from the previous method is NOT recomputed (see `set_shot`).
     */
    BCLIBC_API int32_t BCLIBCFFI_engine_set_method(BCLIBCFFI_Engine *eng, int32_t method, BCLIBCFFI_Error *err);

    /** The method value, or NONE for a NULL `eng` (a NULL engine and an engine whose method is NONE are indistinguishable here). */
    BCLIBC_API int32_t BCLIBCFFI_engine_get_method(const BCLIBCFFI_Engine *eng);

    // ============================================================================
    // Engine state
    // ============================================================================

    /** Stores the config and the gravity vector (0, cGravityConstant, 0). No validation here; the operations validate gravity. */
    BCLIBC_API int32_t BCLIBCFFI_engine_set_config(BCLIBCFFI_Engine *eng, const BCLIBCFFI_Config *cfg, BCLIBCFFI_Error *err);

    /** BCLIBCFFI_ERR_LOGIC if the config was never set. */
    BCLIBC_API int32_t BCLIBCFFI_engine_get_config(const BCLIBCFFI_Engine *eng, BCLIBCFFI_Config *out, BCLIBCFFI_Error *err);

    /**
     * Builds the engine's shot from `shot` (the core's shot conversion: PCHIP drag curve, Mach list, wind sock,
     * Miller stability coefficient). The caller's arrays are read during the call only. A `calc_step <= 0` or NaN needs
     * `set_config` first (BCLIBCFFI_ERR_LOGIC otherwise). On failure the previous shot is kept (so does a failed
     * `set_shot` leave the aim of the previous shot, including any aim a search overwrote). A drag table of fewer
     * than 2 points gives BCLIBCFFI_ERR_INVALID_ARGUMENT.
     *
     * A `calc_step` that is `<= 0` or NaN is resolved HERE, once, with the method and the config that are current at
     * this moment (method default times `cStepMultiplier`; with the method NONE the RK4 default 0.0025 applies). A later `set_method` or `set_config` does NOT recompute it: call `set_shot` again after
     * changing either.
     *
     * Input contract of the shot (checked here, before the core is called; each violation gives
     * BCLIBCFFI_ERR_INVALID_ARGUMENT and leaves the previous shot): `drag_table_size >= 2`; `mach_data` and `cd_data`
     * non-NULL; `wind_count >= 0`; `winds` non-NULL when `wind_count > 0`.
     */
    BCLIBC_API int32_t BCLIBCFFI_engine_set_shot(BCLIBCFFI_Engine *eng, const BCLIBCFFI_Shot *shot, BCLIBCFFI_Error *err);

    /**
     * Adaptive methods only (else BCLIBCFFI_ERR_INVALID_ARGUMENT); `rtol` first, then `atol`, each validated by the core
     * (`rtol` finite and > 0, `atol` finite and >= 0; an invalid `rtol` leaves both unchanged, an invalid `atol` leaves `rtol` already set).
     * `set_method` resets them to 1e-6 / 1e-6.
     */
    BCLIBC_API int32_t BCLIBCFFI_engine_set_tolerances(BCLIBCFFI_Engine *eng, double rtol, double atol, BCLIBCFFI_Error *err);

    /** Adaptive methods only: on a fixed method or NONE the core holds no tolerances and this returns BCLIBCFFI_ERR_INVALID_ARGUMENT, as `set_tolerances` does. */
    BCLIBC_API int32_t BCLIBCFFI_engine_get_tolerances(const BCLIBCFFI_Engine *eng, double *rtol, double *atol, BCLIBCFFI_Error *err);

    /** Live values: `integration_step_count` of the last integration (any operation), accepted/rejected of the integrator's last run. */
    BCLIBC_API int32_t BCLIBCFFI_engine_get_step_stats(const BCLIBCFFI_Engine *eng, BCLIBCFFI_StepStats *out, BCLIBCFFI_Error *err);

    /**
     * The core's TrajectoryData::from_base(shot, raw, flag). Needs a shot. `raw->mach` is the local speed of sound in
     * ft/s (see BCLIBCFFI_BaseTrajData); a value of exactly 0 is "not given" and the speed of sound is computed from the
     * altitude `raw->py`, so the record's Mach number is `|v| / that speed`.
     */
    BCLIBC_API int32_t BCLIBCFFI_engine_trajectory_data_from_base(const BCLIBCFFI_Engine *eng, const BCLIBCFFI_BaseTrajData *raw,
                                                                  int32_t flag, BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err);

    // ============================================================================
    // Engine operations
    //
    // Each is the core engine method of the same name, except `BCLIBCFFI_engine_range_for_angle`, which is the core's
    // `range_for_angle_checked` (the plain `range_for_angle` answers 0 on a non-finite integration; here that is an
    // error). Each needs `set_config` and `set_shot` to have succeeded;
    // otherwise it returns BCLIBCFFI_ERR_LOGIC with "BCLIBCFFI_<function>: call set_config/set_shot first". Each may run
    // long and touches no language runtime, so a wrapper can call it without its global lock.
    //
    // Gravity: every operation validates `cGravityConstant` on entry (finite and negative, see BCLIBCFFI_Config).
    //
    // Aim (search operations overwrite the engine's aim). `error_at_distance`, `range_for_angle`, `find_max_range`,
    // `zero_angle*`, `find_zero_*` and the `*_with_fallback` forms OVERWRITE the engine's shot aim: `barrel_elevation`
    // and, when `cant_angle_rad != 0`, `barrel_azimuth` too. An `integrate`, `find_apex` or
    // `trajectory_data_from_base` that follows a search WITHOUT a fresh `set_shot` uses the overwritten aim. That is
    // the core engine's behaviour; the ABI does not hide it and does not save or restore the shot. A caller that
    // reuses an engine must call `set_shot` again before an `integrate` that follows a search. With `cant_angle_rad != 0`
    // the search operations ignore `Shot.barrel_azimuth_rad`, and the angle they return is the total elevation of the
    // vertical plane (equal to the shot's elevation only up to rounding).
    //
    // After an error. The engine stays usable after any error. A failed search may have left its last probe angle in the
    // aim (above); a failed `set_shot` keeps the previous shot untouched.
    //
    // Zero-search parameters. `distance_ft` is the SLANT distance along the line of sight (target x = distance cos(look),
    // y = distance sin(look)), not the horizontal one. `apex_is_max_range_rad`: a look angle within this many radians
    // of vertical (90 degrees) is treated as a vertical shot, whose "zero" is its apex (the answer is the look angle,
    // or OUT_OF_RANGE if the apex is below the target); the Python reference's value is 0.0003. `allowed_zero_error_ft`:
    // a `distance_ft` shorter than this is not aimed (the look angle is returned), and it is the acceptable range
    // error along the line of sight when a zero search ends; the Python reference's value is 1e-2 (the constants
    // `APEX_IS_MAX_RANGE_RADIANS` and `ALLOWED_ZERO_ERROR_FEET` of its base integration engine, which the extensions read).
    // ============================================================================

    /**
     * Integrates and returns the records filtered by `filter_flags` (a BCLIBCFFI_TrajFlag bitmask). The core's error is
     * returned; `*out_records`, `*out_count` and `*out_reason` are first set to NULL / 0 / 0. `*out_records` points
     * into the engine, valid until the next `integrate` on `eng` or its destroy, and is never freed by the caller; NULL
     * with a count of 0 when there are no rows. `*out_reason` is a BCLIBCFFI_TerminationReason. `dense` (nullable): the
     * accepted-step stream is APPENDED to the sequence in place, without a copy; on failure it may hold a partial stream.
     *
     * `range_limit_ft` is the horizontal x (downrange) at which the integration stops, in feet (not the slant range; the
     * range limit is not tested before the third step). `range_step_ft` (feet of x) and `time_step` (seconds) are the
     * intervals at which RECORDS are sampled into the output, not the integration step (that is `Shot.calc_step`): a
     * value `<= 0` or NaN disables that sampling (a NaN `time_step` still flags the first row RANGE).
     */
    BCLIBC_API int32_t BCLIBCFFI_engine_integrate(BCLIBCFFI_Engine *eng, double range_limit_ft, double range_step_ft,
                                                  double time_step, int32_t filter_flags, BCLIBCFFI_TrajSeq *dense,
                                                  const BCLIBCFFI_TrajectoryData **out_records, int32_t *out_count,
                                                  int32_t *out_reason, BCLIBCFFI_Error *err);

    /** `key` is a BCLIBCFFI_BaseTrajInterpKey. On BCLIBCFFI_ERR_INTERCEPTION, err->raw_data and err->full_data hold the last valid point. */
    BCLIBC_API int32_t BCLIBCFFI_engine_integrate_at(BCLIBCFFI_Engine *eng, int32_t key, double target_value,
                                                     BCLIBCFFI_BaseTrajData *raw_out, BCLIBCFFI_TrajectoryData *full_out,
                                                     BCLIBCFFI_Error *err);

    BCLIBC_API int32_t BCLIBCFFI_engine_find_apex(BCLIBCFFI_Engine *eng, BCLIBCFFI_BaseTrajData *apex_out, BCLIBCFFI_Error *err);

    /** `hit_out` is nullable. */
    BCLIBC_API int32_t BCLIBCFFI_engine_error_at_distance(BCLIBCFFI_Engine *eng, double angle_rad, double target_x_ft,
                                                          double target_y_ft, double *out_error_ft,
                                                          BCLIBCFFI_BaseTrajData *hit_out, BCLIBCFFI_Error *err);

    BCLIBC_API int32_t BCLIBCFFI_engine_init_zero_calculation(BCLIBCFFI_Engine *eng, double distance_ft,
                                                              double apex_is_max_range_rad, double allowed_zero_error_ft,
                                                              BCLIBCFFI_ZeroInit *out, BCLIBCFFI_Error *err);

    /**
     * Golden-section search of the maximum slant range over the elevations [low_angle_deg, high_angle_deg] (degrees).
     * A bound that is NaN or infinite is rejected for every look angle and cant with BCLIBCFFI_ERR_SOLVER_RUNTIME and the
     * message "Non-finite integration state (NaN or Inf in position or velocity): check the shot, atmosphere and
     * configuration inputs" (the text of a non-finite integration). Finite brackets that are empty or reversed are not
     * errors ((0, 0) and (-5, -1) answer 0 ft). With `cant_angle_rad != 0` the bracket is clipped to the elevations the
     * canted frame can reach. A look angle within `apex_is_max_range_rad` of vertical answers the apex.
     */
    BCLIBC_API int32_t BCLIBCFFI_engine_find_max_range(BCLIBCFFI_Engine *eng, double low_angle_deg, double high_angle_deg,
                                                       double apex_is_max_range_rad, BCLIBCFFI_MaxRangeResult *out,
                                                       BCLIBCFFI_Error *err);

    /** Newton's method with Ridder's fallback. */
    BCLIBC_API int32_t BCLIBCFFI_engine_zero_angle_with_fallback(BCLIBCFFI_Engine *eng, double distance_ft,
                                                                 double apex_is_max_range_rad, double allowed_zero_error_ft,
                                                                 double *out_angle_rad, BCLIBCFFI_Error *err);

    /** Newton's method only. */
    BCLIBC_API int32_t BCLIBCFFI_engine_zero_angle(BCLIBCFFI_Engine *eng, double distance_ft, double apex_is_max_range_rad,
                                                   double allowed_zero_error_ft, double *out_angle_rad, BCLIBCFFI_Error *err);

    /**
     * Ridder's method; `lofted` is 0 or 1 (any non-zero value is read as 1): 0 searches the low (flat) arc, between the
     * line of sight and the elevation of maximum range; 1 searches the lofted arc, between the elevation of maximum range
     * and 89.9 degrees. The angle returned is the last evaluated one.
     */
    BCLIBC_API int32_t BCLIBCFFI_engine_find_zero_angle(BCLIBCFFI_Engine *eng, double distance_ft, int32_t lofted,
                                                        double apex_is_max_range_rad, double allowed_zero_error_ft,
                                                        double *out_angle_rad, BCLIBCFFI_Error *err);

    /** BCLIBCFFI_OK with `has_point == 0` on a fast path (the core's result); the wrapper decides what to do. */
    BCLIBC_API int32_t BCLIBCFFI_engine_zero_point_with_fallback(BCLIBCFFI_Engine *eng, double distance_ft,
                                                                 double apex_is_max_range_rad, double allowed_zero_error_ft,
                                                                 BCLIBCFFI_ZeroPointResult *out, BCLIBCFFI_Error *err);

    /** Ridder's method with the terminal point; `lofted` is 0 or 1; `has_point == 0` on a fast path as above. */
    BCLIBC_API int32_t BCLIBCFFI_engine_find_zero_point(BCLIBCFFI_Engine *eng, double distance_ft, int32_t lofted,
                                                        double apex_is_max_range_rad, double allowed_zero_error_ft,
                                                        BCLIBCFFI_ZeroPointResult *out, BCLIBCFFI_Error *err);

    BCLIBC_API int32_t BCLIBCFFI_engine_range_for_angle(BCLIBCFFI_Engine *eng, double angle_rad, double *out_slant_range_ft,
                                                        BCLIBCFFI_Error *err);

    // ============================================================================
    // Dense trajectory
    // ============================================================================

    BCLIBC_API int32_t BCLIBCFFI_traj_seq_create(BCLIBCFFI_TrajSeq **out, BCLIBCFFI_Error *err);

    /** NULL-safe, `void(T*)`. */
    BCLIBC_API void BCLIBCFFI_traj_seq_destroy(BCLIBCFFI_TrajSeq *seq);

    BCLIBC_API int32_t BCLIBCFFI_traj_seq_append(BCLIBCFFI_TrajSeq *seq, const BCLIBCFFI_BaseTrajData *p, BCLIBCFFI_Error *err);

    /** 0 for NULL. */
    BCLIBC_API int32_t BCLIBCFFI_traj_seq_length(const BCLIBCFFI_TrajSeq *seq);

    /**
     * A borrowed view of the contiguous buffer (zero copy), invalidated by `append`, by an `integrate` into this
     * sequence, and by destroy. `*out_count` receives the number of steps.
     */
    BCLIBC_API const BCLIBCFFI_BaseTrajData *BCLIBCFFI_traj_seq_data(const BCLIBCFFI_TrajSeq *seq, int32_t *out_count);

    /** A negative index counts from the end; BCLIBCFFI_ERR_OUT_OF_BOUNDS (f64_0 idx as passed, f64_1 0, f64_2 count - 1) outside the data. */
    BCLIBC_API int32_t BCLIBCFFI_traj_seq_get(const BCLIBCFFI_TrajSeq *seq, int32_t idx, BCLIBCFFI_BaseTrajData *out,
                                              BCLIBCFFI_Error *err);

    /**
     * The step at which the field `key` (a BCLIBCFFI_BaseTrajInterpKey) equals `value`: the exact step, or the Hermite
     * interpolant of the bracketing step. The steps must be a time-ordered integration stream with `key` monotonic along
     * it (the search is a binary search that compares against the first and last steps): a sequence
     * in another order, or a key that is not monotonic, gives an unspecified answer. Note that
     * `BCLIBCFFI_INTERP_KEY_MACH` is the speed of sound (see BCLIBCFFI_BaseTrajData).
     * `start_from_time` (seconds) restricts the search to the steps with time >= `start_from_time` when it is > 0 and `key`
     * is not TIME; for the key TIME, and for a value <= 0, it is ignored.
     * Errors: fewer than 3 steps gives BCLIBCFFI_ERR_DOMAIN; a `value` outside the first-to-last range of `key` (1e-9
     * tolerance) gives BCLIBCFFI_ERR_OUT_OF_BOUNDS (f64_0 value, f64_1 minimum, f64_2 maximum); a failed search gives
     * BCLIBCFFI_ERR_LOGIC.
     */
    BCLIBC_API int32_t BCLIBCFFI_traj_seq_get_at(const BCLIBCFFI_TrajSeq *seq, int32_t key, double value,
                                                 double start_from_time, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);

    /**
     * The step at which the slant height (`y cos(look) - x sin(look)`, in feet) equals `value`, by the same bracketing
     * and Hermite rule as `get_at`; the steps must be an integration stream with a locally monotonic slant height. It does
     * not reject a `value` outside the data (it extrapolates through the end bracket). Fewer than 3 steps gives
     * BCLIBCFFI_ERR_DOMAIN, equal slant heights in the bracket give BCLIBCFFI_ERR_DOMAIN.
     */
    BCLIBC_API int32_t BCLIBCFFI_traj_seq_get_at_slant_height(const BCLIBCFFI_TrajSeq *seq, double look_angle_rad,
                                                              double value, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);

    /**
     * `key` is a BCLIBCFFI_BaseTrajInterpKey. Interpolates around the step `idx` (a negative index counts from the
     * end), which must lie in 1..count-2 after that (the step needs a neighbour on each side): else
     * BCLIBCFFI_ERR_OUT_OF_BOUNDS (f64_0 idx as normalised, f64_1 1, f64_2 count - 2). Equal key values among the three
     * steps give BCLIBCFFI_ERR_DOMAIN.
     */
    BCLIBC_API int32_t BCLIBCFFI_traj_seq_interpolate_at(const BCLIBCFFI_TrajSeq *seq, int32_t idx, int32_t key, double value,
                                                         BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);

    // ============================================================================
    // Span forms: for a consumer that holds its own copy of the steps (the same core code as the sequence forms, no copy;
    // the requirements and errors of the sequence forms apply to `steps`/`count`)
    // ============================================================================

    /** `key` is a BCLIBCFFI_BaseTrajInterpKey. */
    BCLIBC_API int32_t BCLIBCFFI_traj_get_at(const BCLIBCFFI_BaseTrajData *steps, int32_t count, int32_t key, double value,
                                             double start_from_time, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);

    BCLIBC_API int32_t BCLIBCFFI_traj_get_at_slant_height(const BCLIBCFFI_BaseTrajData *steps, int32_t count,
                                                          double look_angle_rad, double value, BCLIBCFFI_BaseTrajData *out,
                                                          BCLIBCFFI_Error *err);

    /** `key` is a BCLIBCFFI_BaseTrajInterpKey. */
    BCLIBC_API int32_t BCLIBCFFI_traj_interpolate_at(const BCLIBCFFI_BaseTrajData *steps, int32_t count, int32_t idx,
                                                     int32_t key, double value, BCLIBCFFI_BaseTrajData *out,
                                                     BCLIBCFFI_Error *err);

    // ============================================================================
    // Stateless helpers (the semantics of v2; only the status codes and the int32_t indices differ)
    // ============================================================================

    BCLIBC_API double BCLIBCFFI_get_correction(double distance_ft, double offset_ft);
    BCLIBC_API double BCLIBCFFI_calculate_energy(double weight_grain, double velocity_fps);
    BCLIBC_API double BCLIBCFFI_calculate_ogw(double weight_grain, double velocity_fps);
    BCLIBC_API double BCLIBCFFI_hermite(double x, double xk, double xk1, double yk, double yk1, double mk, double mk1);
    BCLIBC_API double BCLIBCFFI_interpolate_3pt(double x, double x0, double x1, double x2, double y0, double y1, double y2);

    /** BCLIBCFFI_ERR_DOMAIN for a zero-width segment. */
    BCLIBC_API int32_t BCLIBCFFI_interpolate_2pt(double x, double x0, double y0, double x1, double y1, double *out,
                                                 BCLIBCFFI_Error *err);

    /**
     * Interpolation of a BaseTrajData field by `key` (no method argument): the step convention of the core's
     * BaseTrajData::interpolate. The two steps (p0, p1) and (p1, p2) are tried; the step that brackets `value` gives the
     * cubic Hermite of that step; the 3-point PCHIP interpolates every field only when neither step brackets it. Equal
     * key values give BCLIBCFFI_ERR_DOMAIN with f64_0, f64_1 = the first two key values. `key` is a
     * BCLIBCFFI_BaseTrajInterpKey.
     */
    BCLIBC_API int32_t BCLIBCFFI_base_traj_interpolate(int32_t key, double value, const BCLIBCFFI_BaseTrajData *p0,
                                                       const BCLIBCFFI_BaseTrajData *p1, const BCLIBCFFI_BaseTrajData *p2,
                                                       BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);

    /**
     * 3-point interpolation of a record field (`key` is a BCLIBCFFI_TrajectoryInterpKey, `method` a BCLIBCFFI_InterpMethod: PCHIP or linear). A record carries
     * no velocity, so this stays a 3-point interpolation.
     */
    BCLIBC_API int32_t BCLIBCFFI_interpolate_trajectory_data(int32_t key, double value, const BCLIBCFFI_TrajectoryData *t0,
                                                             const BCLIBCFFI_TrajectoryData *t1,
                                                             const BCLIBCFFI_TrajectoryData *t2, int32_t flag, int32_t method,
                                                             BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err);

    /* ---- BCLIBCFFI_V3_END --------------------------------------------------------------------------------------- */

#ifdef __cplusplus
} // extern "C"
#endif

#endif // BCLIBC_FFI_V3_H
