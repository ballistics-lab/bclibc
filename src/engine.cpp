#include <cstdio>
#include <cmath>
#include "bclibc/engine.hpp"
#include "bclibc/scope_guard.hpp"
#include "bclibc/exceptions.hpp"
#include "bclibc/log.hpp"

/*
Possible call chains:

BCLIBC_BaseEngine.find_zero_angle
 ├─> BCLIBC_BaseEngine.init_zero_calculation
 │    └─> BCLIBC_BaseEngine.find_apex
 │         └─> BCLIBC_BaseEngine.integrate
 │              └─> BCLIBC_BaseEngine->integrate_func
 ├─> BCLIBC_BaseEngine.find_max_range
 │    ├─> BCLIBC_BaseEngine.find_apex
 │    │    └─> BCLIBC_BaseEngine.integrate
 │    │         └─> eng->integrate_func
 │    └─> BCLIBC_BaseEngine.range_for_angle
 │         └─> BCLIBC_BaseEngine.integrate
 │              └─> BCLIBC_BaseEngine->integrate_func
 └─> BCLIBC_BaseEngine.error_at_distance
      └─> BCLIBC_BaseEngine.integrate
      └─> BCLIBC_BaseTrajSeq.get_at / get_raw_item

BCLIBC_BaseEngine.zero_angle
 ├─> BCLIBC_BaseEngine.init_zero_calculation
 ├─> BCLIBC_BaseEngine.integrate
 └─> BCLIBC_BaseTrajSeq / get_at / release

 Longest callstack:

 BCLIBC_BaseEngine.find_zero_angle
 -> BCLIBC_BaseEngine.init_zero_calculation
    -> BCLIBC_BaseEngine.find_apex
       -> BCLIBC_BaseEngine.integrate
          -> eng->integrate_func
*/

namespace bclibc
{
    // ------------------------------------------------------------------------
    // Early-termination limits during a zero search
    //
    // A zero search fires shots that are far from the answer: the flat edge of a bracket, the first Newton guess. They
    // fall well below the muzzle before they reach the target. With a tight cMaximumDrop or cMinimumAltitude (0 is
    // "stop at muzzle level") the integration ends short of the target and the search has nothing to work with.
    // So for the duration of a zero search the two limits are widened to what is needed to see the drop to the target
    // (never narrowed): the result is then the unconstrained zero, whatever the limits are. The integration the caller
    // makes afterwards keeps the caller's limits.
    // ------------------------------------------------------------------------

    /** Drop below the muzzle that a zero search has to be able to follow (same bound in the Newton and Ridder paths). */
    static inline double zero_search_required_drop_ft(double target_x_ft, double target_y_ft)
    {
        return target_x_ft / 2.0 - target_y_ft;
    }

    /** cMaximumDrop for a zero search: the caller's value, widened to the required drop. */
    static inline double zero_search_max_drop(double cMaximumDrop, double required_drop_ft)
    {
        return std::fabs(cMaximumDrop) < required_drop_ft ? required_drop_ft : cMaximumDrop;
    }

    /**
     * cMinimumAltitude for a zero search: the caller's value, lowered so that the shot may descend `required_drop_ft`
     * below the muzzle altitude `alt0` (the descent allowed is alt0 - cMinimumAltitude).
     */
    static inline double zero_search_min_altitude(double cMinimumAltitude, double alt0, double required_drop_ft)
    {
        return (alt0 - cMinimumAltitude) < required_drop_ft ? alt0 - required_drop_ft : cMinimumAltitude;
    }

    /** Drop below the muzzle (and altitude below its own) that the maximum-range search of a downhill shot may follow. */
    static constexpr double DOWNHILL_NO_LIMIT_FT = 1e6;

    /** Longest flight (s) the maximum-range search of a downhill shot follows in search of its crossing of the line of sight. */
    /* A bound on a single probe's flight time (realistic flights are under ~400 s): a probe that exceeds it reports "no crossing", so for
     * extreme inputs (e.g. look -20 deg at 6000 fps in 0.05 hPa) find_max_range can return 0 ft instead of hanging. */
    static constexpr double DOWNHILL_MAX_FLIGHT_TIME_S = 600.0;

    /**
     * @brief Ensures the integration function is valid.
     *
     * @return BCLIBC_LogicError if integrate_func is empty.
     */
    BCLIBC_Result<std::monostate> BCLIBC_BaseEngine::integrate_func_not_empty()
    {
        if (!this->integrate_func)
        {
            return BCLIBC_Error{BCLIBC_LogicError{
                "Invalid integrate_func: std::function is empty (no callable object assigned)."}};
        }
        return std::monostate{};
    };

    /**
     * @brief Rejects a gravity constant the integrators cannot work with.
     *
     * The y axis points up, so the gravity constant is negative (-32.17404855643044 ft/s^2 by default, i.e. -9.80665 / 0.3048). With 0 or a positive
     * value the projectile never falls and no terminator is ever reached (an integration that never returns); a NaN or
     * an infinity is no gravity at all. One comparison per engine entry, never per step.
     *
     * @return BCLIBC_InvalidArgumentError ("Value error (...)") if cGravityConstant is not a finite negative number.
     */
    BCLIBC_Result<std::monostate> BCLIBC_BaseEngine::check_gravity() const
    {
        const double g = this->config.cGravityConstant;
        if (!(std::isfinite(g) && g < 0.0))
        {
            return BCLIBC_Error{BCLIBC_InvalidArgumentError{
                "Value error (gravity_constant must be negative and finite, in ft/s^2 with the y axis up, "
                "e.g. -32.17404855643044; got zero, a positive value, NaN or infinity)."}};
        }
        return std::monostate{};
    };

    /**
     * @brief Integrates the projectile trajectory using filters and optional dense trajectory storage.
     *
     * @param range_limit_ft Maximum range for integration in feet.
     * @param range_step_ft Step size along the range in feet for recording data.
     * @param time_step Integration timestep in seconds.
     * @param filter_flags Flags specifying which trajectory points to record.
     * @param records Vector to store filtered trajectory data.
     * @param reason Reference to store the termination reason.
     * @param dense_trajectory Optional pointer to store full dense trajectory data.
     *
     * @return BCLIBC_LogicError if integrate_func is null.
     */
    BCLIBC_Result<std::monostate> BCLIBC_BaseEngine::integrate_filtered(
        double range_limit_ft,
        double range_step_ft,
        double time_step,
        BCLIBC_TrajFlag filter_flags,
        std::vector<BCLIBC_TrajectoryData> &records,
        BCLIBC_TerminationReason &reason,
        BCLIBC_BaseTrajSeq *dense_trajectory)
    {
        const auto not_empty_result = this->integrate_func_not_empty();
        if (has_error(not_empty_result)) return not_empty_result;

        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);

        // 1. Create a mandatory filter/writer ON THE HEAP using unique_ptr.
        // This ensures that a large object does not pollute the stack frame.
        BCLIBC_TrajectoryDataFilter data_filter(
            records,
            this->shot,
            filter_flags,
            reason,
            range_limit_ft,
            range_step_ft,
            time_step);

        BCLIBC_DEBUG("Config values read: minVel=%f, minAlt=%f, maxDrop=%f\n",
                     this->config.cMinimumVelocity, this->config.cMinimumAltitude, this->config.cMaximumDrop);

        // 2. Create the Composer (on the stack, it's small and now safer)
        BCLIBC_BaseTrajDataHandlerCompositor composite_handler(
            // A mandatory filter
            &data_filter);

        // 3. Add the optional trajectory
        if (dense_trajectory != nullptr)
        {
            composite_handler.add_handler(dense_trajectory);
        }

        // 4. Call integration ONCE, passing the composite
        const auto integration_result = this->integrate(range_limit_ft, composite_handler, reason);
        const auto finalize_result = data_filter.finalize();
        if (has_error(integration_result)) return integration_result;
        if (has_error(finalize_result)) return finalize_result;
        return std::monostate{};
    };

    /**
     * @brief Calls the underlying integration function for the projectile trajectory.
     *
     * @param handler Reference to a data handler for trajectory recording.
     * @param reason Reference to store termination reason.
     *
     * @return BCLIBC_LogicError if integrate_func is null.
     */
    BCLIBC_Result<std::monostate> BCLIBC_BaseEngine::integrate(
        double range_limit_ft,
        BCLIBC_BaseTrajDataHandlerInterface &handler,
        BCLIBC_TerminationReason &reason)
    {
        const auto not_empty_result = this->integrate_func_not_empty();
        if (has_error(not_empty_result)) return not_empty_result;

        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);
        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        // Essential termination reason control
        BCLIBC_EssentialTerminators terminators(
            this->shot,
            range_limit_ft,
            this->config.cMinimumVelocity,
            this->config.cMaximumDrop,
            this->config.cMinimumAltitude,
            reason);

        BCLIBC_BaseTrajDataHandlerCompositor composite_handler(
            &terminators, // Essential terminators
            &handler      // Request handler
        );

        const auto integration_result = this->integrate_func(*this, composite_handler, reason);
        if (has_error(integration_result)) return integration_result;

        if (reason == BCLIBC_TerminationReason::TARGET_RANGE_REACHED)
        {
            BCLIBC_INFO("Integration completed successfully: (%d).", reason);
        }
        else
        {
            BCLIBC_INFO("Integration completed with acceptable termination reason: (%d).", reason);
        }
        return std::monostate{};
    };

    /**
     * @brief Performs trajectory integration and interpolates a single data point
     * where a specific key attribute reaches a target value.
     *
     * This method runs a full trajectory integration internally, using
     * BCLIBC_SinglePointHandler to find and interpolate the point where the
     * specified key (e.g., 'time', 'mach', 'position.z') equals the target value.
     * The integration runs up to MAX_INTEGRATION_RANGE using a default timestep (0.0).
     *
     * @param key The interpolation key (e.g., time, altitude, vector component)
     * to use as the independent variable.
     * @param target_value The value the key attribute must reach for the
     * integration to terminate and interpolation to occur.
     * @param raw_data Reference to a BCLIBC_BaseTrajData object that will store
     * the interpolated raw data point upon success.
     * @param full_data Reference to a BCLIBC_TrajectoryData object that will store
     * the full (processed) interpolated data point upon success.
     *
     * @note Access to the engine is protected by engine_mutex.
     * the actual step size is determined internally by the integrator.
     *
     * @return BCLIBC_LogicError if integrate_func is null; BCLIBC_SolverInterceptionError
     * if the target point is not found within the integrated trajectory (e.g., "No apex
     * flagged...").
     */
    BCLIBC_Result<std::monostate> BCLIBC_BaseEngine::integrate_at(
        BCLIBC_BaseTrajData_InterpKey key,
        double target_value,
        BCLIBC_BaseTrajData &raw_data,
        BCLIBC_TrajectoryData &full_data)
    {
        const auto not_empty_result = this->integrate_func_not_empty();
        if (has_error(not_empty_result)) return not_empty_result.error();

        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);

        BCLIBC_TerminationReason reason;
        BCLIBC_SinglePointHandler handler(key, target_value, &reason);

        // An integration that failed (a non-finite state, a drag lookup) is reported, not read as a short flight
        const auto integration_result = this->integrate(this->MAX_INTEGRATION_RANGE, handler, reason);
        if (has_error(integration_result)) return integration_result.error();

        if (!handler.found())
        {
            // Record last valid point
            const auto last_result = handler.get_last();
            const auto *last = last_result.has_value() ? &last_result.value() : nullptr;
            if (last == nullptr)
                return BCLIBC_Error{BCLIBC_RuntimeError{"Integration produced no trajectory data"}};
            raw_data = last->get();
            auto full_data_result = BCLIBC_TrajectoryData::from_base(this->shot, raw_data);
            if (has_error(full_data_result)) return full_data_result.error();
            full_data = full_data_result.value();
            return BCLIBC_Error{BCLIBC_SolverInterceptionError{
                "Intercept point not found for target key and value",
                raw_data, full_data}};
        }

        const auto result = handler.get_result();
        const auto *intercept = result.has_value() ? &result.value() : nullptr;
        if (intercept == nullptr)
            return BCLIBC_Error{BCLIBC_RuntimeError{"Single-point handler lost its interpolated result"}};
        raw_data = intercept->get();
        auto full_data_result = BCLIBC_TrajectoryData::from_base(this->shot, raw_data);
        if (has_error(full_data_result)) return full_data_result.error();
        full_data = full_data_result.value();
        return std::monostate{};
    };

    /**
     * Elevation and azimuth of a barrel pitched by r in a sight plane canted by c about the line of sight at look angle L:
     * the direction (cos r, sin r cos c, sin r sin c) of the look frame (x along the line of sight, y up, z right) in the
     * world frame. See BCLIBC_BaseEngine::set_aim.
     */
    static inline void canted_direction(
        double look, double cant_cos, double cant_sin, double r, double &elevation, double &azimuth)
    {
        const double cos_r = std::cos(r);
        const double sin_r = std::sin(r);
        const double x = std::cos(look) * cos_r - std::sin(look) * sin_r * cant_cos;
        const double y = std::sin(look) * cos_r + std::cos(look) * sin_r * cant_cos;
        const double z = sin_r * cant_sin;
        elevation = std::atan2(y, std::hypot(x, z));
        azimuth = std::atan2(z, x);
    }

    void BCLIBC_BaseEngine::set_aim(double elevation_rad)
    {
        this->aim_elevation = elevation_rad;
        if (this->shot.cant_sine == 0.0)
        {
            // No cant: the elevation is the unknown itself and the azimuth is the caller's. The same value, bit for bit, as
            // before the exact canted frame (nothing else is computed).
            this->shot.barrel_elevation = elevation_rad;
            return;
        }

        const double look = this->shot.look_angle;

        // sin(E) = a cos(r) + b sin(r) = R sin(r + phi)
        const double a = std::sin(look);
        const double b = std::cos(look) * this->shot.cant_cosine;
        const double big_r = std::hypot(a, b);
        double ratio = big_r > 1e-12 ? std::sin(elevation_rad) / big_r : 2.0;
        if (std::fabs(ratio) > 1.0 + 1e-12)
        {
            ratio = std::copysign(1.0, ratio); // not reachable with this cant: the nearest reachable pitch
        }
        const double r = std::asin(std::fmax(-1.0, std::fmin(1.0, ratio))) - std::atan2(a, b);

        canted_direction(look, this->shot.cant_cosine, this->shot.cant_sine, r,
                         this->shot.barrel_elevation, this->shot.barrel_azimuth);
    }

    /**
     * @brief Finds the apex (highest point) of the trajectory.
     *
     * @param apex_out Output variable to store apex trajectory data.
     *
     * @return BCLIBC_InvalidArgumentError if barrel elevation is <= 0;
     * BCLIBC_RuntimeError if apex cannot be determined.
     *
     * OPTIMIZATION: Uses ~192 bytes instead of ~N*64 bytes for full trajectory.
     */
    BCLIBC_Result<std::monostate> BCLIBC_BaseEngine::find_apex(BCLIBC_BaseTrajData &apex_out)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);
        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        if (this->shot.barrel_elevation <= 0)
        {
            return BCLIBC_Error{BCLIBC_InvalidArgumentError{
                "Value error (Barrel elevation must be greater than 0 to find apex)."}};
        }

        BCLIBC_TerminationReason reason;

        // Backup and adjust constraints
        BCLIBC_ValueGuard<double> cMinimumVelocity_guard(
            &this->config.cMinimumVelocity,
            this->config.cMinimumVelocity != 0.0
                ? 0.0
                : this->config.cMinimumVelocity);

        // Use SinglePointHandler to find where vertical velocity crosses zero
        BCLIBC_SinglePointHandler apex_handler(
            BCLIBC_BaseTrajData_InterpKey::VEL_Y, // Search by vertical velocity
            0.0,                                  // Apex is where vy = 0
            &reason);

        const auto integration_result = this->integrate(this->MAX_INTEGRATION_RANGE, apex_handler, reason);
        if (has_error(integration_result)) return integration_result.error();

        if (!apex_handler.found())
        {
            return BCLIBC_Error{
                BCLIBC_SolverRuntimeError{"Runtime error (No apex flagged in trajectory data)"}};
        }

        const auto apex_result = apex_handler.get_result();
        const auto *apex = (apex_result.has_value() ? &apex_result.value() : nullptr);
        if (apex == nullptr)
            return BCLIBC_Error{BCLIBC_RuntimeError{"Apex handler lost its interpolated result"}};
        apex_out = apex->get();
        return std::monostate{};
    };

    /**
     * @brief Computes the vertical error at a specific horizontal distance.
     *
     * @param angle_rad Barrel elevation angle in radians.
     * @param target_x_ft Horizontal distance to target in feet.
     * @param target_y_ft Target height in feet.
     *
     * @return Vertical error in feet, corrected for horizontal offset; or a
     * BCLIBC_RuntimeError if trajectory data is invalid or too short.
     *
     * OPTIMIZATION: Uses ~192 bytes instead of full trajectory buffer.
     */
    BCLIBC_Result<double> BCLIBC_BaseEngine::error_at_distance(
        double angle_rad,
        double target_x_ft,
        double target_y_ft,
        BCLIBC_BaseTrajData *hit_out)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);
        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        this->set_aim(angle_rad);

        BCLIBC_TerminationReason reason;

        // Use specialized single-point handler
        BCLIBC_SinglePointHandler handler(
            BCLIBC_BaseTrajData_InterpKey::POS_X,
            target_x_ft,
            &reason);

        const auto integration_result = integrate(this->MAX_INTEGRATION_RANGE, handler, reason);
        if (has_error(integration_result)) return integration_result.error();

        // The trajectory may end before the target (a limit, the minimum velocity): then the miss is measured at its
        // last point. It is still a valid, signed error -- the shot is short, the distance term makes it negative --
        // so a zero search can bracket with it instead of giving up (the Python engine does the same).
        const auto hit_result = handler.found() ? handler.get_result() : handler.get_last();
        const auto *hit_ref = (hit_result.has_value() ? &hit_result.value() : nullptr);
        if (hit_ref == nullptr)
        {
            return handler.found()
                       ? BCLIBC_Error{BCLIBC_RuntimeError{"Single-point handler lost its interpolated result"}}
                       : BCLIBC_Error{BCLIBC_SolverRuntimeError{"Trajectory too short to determine error at distance."}};
        }
        const BCLIBC_BaseTrajData &hit = hit_ref->get();

        if (hit_out != nullptr)
        {
            *hit_out = hit;
        }

        if (hit.time == 0.0)
        {
            return BCLIBC_Error{BCLIBC_RuntimeError{"Trajectory sequence error"}};
        }

        return (hit.py - target_y_ft) - std::fabs(hit.px - target_x_ft);
    };

    /**
     * @brief Initializes the zero-calculation routine for aiming.
     *
     * @param distance Slant distance to the target in feet.
     * @param APEX_IS_MAX_RANGE_RADIANS Threshold in radians to consider vertical shots.
     * @param ALLOWED_ZERO_ERROR_FEET Allowed range error in feet.
     * @param result Output structure with initial zero-finding data.
     *
     * @return BCLIBC_SolverOutOfRangeError if apex_slant_ft < result.slant_range_ft.
     *
     * Handles edge cases like very close or vertical shots (see the header for the cutoff and the angle).
     */
    BCLIBC_Result<std::monostate> BCLIBC_BaseEngine::init_zero_calculation(
        double distance,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET,
        BCLIBC_ZeroInitialData &result)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);
        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        BCLIBC_BaseTrajData apex;
        double apex_slant_ft;

        result.status = BCLIBC_ZeroInitialStatus::DONE;
        result.slant_range_ft = distance;
        result.look_angle_rad = this->shot.look_angle;
        result.target_x_ft = result.slant_range_ft * std::cos(result.look_angle_rad);
        result.target_y_ft = result.slant_range_ft * std::sin(result.look_angle_rad);
        result.start_height_ft = -this->shot.sight_height * this->shot.cant_cosine;

        // Edge case: Very close shot
        if (std::fabs(result.slant_range_ft) < ALLOWED_ZERO_ERROR_FEET)
        {
            return std::monostate{};
        }

        // Edge case: Very close shot; ignore gravity and drag.
        // The cutoff is twice the sight height, or the shot's calc_step if that is larger. This follows the Python
        // reference (props.calc_step); calc_step is a time step in seconds for RK4, Velocity Verlet and the adaptive
        // methods (distance-like only for Euler), so it is not a dimensionally clean comparison, and in practice the
        // cutoff is 2 * sight height. (The old code used cStepMultiplier, a factor, which made the cutoff about 2 ft.)
        // The bullet starts at start_height_ft (the negative sight height) and must cross the line of sight at the
        // target, so the angle is that of the straight line from the bore to the target: atan2(dy, dx) with
        // dy = target_y - start_height (a bore below the sight line points up).
        if (std::fabs(result.slant_range_ft) < 2.0 * std::fmax(std::fabs(result.start_height_ft),
                                                               this->shot.calc_step))
        {
            // With a cant the straight line from the bore to the target is not in the vertical plane: the bore is also offset
            // sideways (the engine starts the shot at z = -cant_sine * sight_height). The shot of the exact canted frame (see
            // set_aim) that crosses the line of sight at the target, ignoring gravity and drag as here, is pitched by
            // r = atan2(h cos L, D + h cos c sin L) in its sight plane (h the sight height, D the slant distance; for L = 0
            // the straight line of the bore to the target), and the angle returned is its elevation. Without a cant this
            // is the former atan2(dy, dx) (L + r), computed as before.
            if (this->shot.cant_sine != 0.0)
            {
                const double h = this->shot.sight_height;
                const double look = this->shot.look_angle;
                const double r = std::atan2(
                    h * std::cos(look),
                    result.slant_range_ft + h * this->shot.cant_cosine * std::sin(look));
                double azimuth;
                canted_direction(look, this->shot.cant_cosine, this->shot.cant_sine, r, result.look_angle_rad, azimuth);
            }
            else
            {
                result.look_angle_rad = std::atan2(result.target_y_ft - result.start_height_ft, result.target_x_ft);
            }
            return std::monostate{};
        }

        // Edge case: Virtually vertical shot; just check if it can reach the target
        if (std::fabs(result.look_angle_rad - 1.5707963267948966) < APEX_IS_MAX_RANGE_RADIANS)
        {
            // Compute slant distance at apex using robust accessor
            const auto apex_result = this->find_apex(apex);
            if (has_error(apex_result)) return apex_result;
            apex_slant_ft = apex.px * std::cos(result.look_angle_rad) + apex.py * std::sin(result.look_angle_rad);
            if (apex_slant_ft < result.slant_range_ft)
            {
                return BCLIBC_Error{BCLIBC_SolverOutOfRangeError{
                    "Out of range",
                    result.slant_range_ft,
                    apex_slant_ft,
                    result.look_angle_rad}};
            }
            return std::monostate{};
        }

        result.status = BCLIBC_ZeroInitialStatus::CONTINUE;
        return std::monostate{};
    };

    /**
     * @brief Attempts to compute zero angle and falls back to guaranteed method if primary fails.
     *
     * @param distance Target slant distance in feet.
     * @param APEX_IS_MAX_RANGE_RADIANS Threshold for vertical shots in radians.
     * @param ALLOWED_ZERO_ERROR_FEET Maximum allowable error in feet.
     *
     * @return Zero angle (barrel elevation) in radians.
     */
    BCLIBC_Result<double> BCLIBC_BaseEngine::zero_angle_with_fallback(
        double distance,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);

        const auto newton_result = this->zero_angle_newton(distance, APEX_IS_MAX_RANGE_RADIANS, ALLOWED_ZERO_ERROR_FEET);
        if (!has_error(newton_result)) return newton_result;

        // Only a failure to converge triggers the fallback; any other error propagates unchanged,
        // matching the original `catch (const BCLIBC_ZeroFindingException &)` which let anything
        // else keep unwinding.
        if (newton_result.error().payload<BCLIBC_SolverZeroFindingError>() == nullptr)
            return newton_result;

        BCLIBC_WARN("Primary zero-finding failed, switching to fallback.");

        // Fallback to guaranteed method
        return this->find_zero_angle_ridder(distance, 0, APEX_IS_MAX_RANGE_RADIANS, ALLOWED_ZERO_ERROR_FEET);
    };

    BCLIBC_Result<BCLIBC_ZeroPointResult> BCLIBC_BaseEngine::zero_point_with_fallback(
        double distance,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET)
    {
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);

        BCLIBC_ZeroPointResult result;
        const auto newton_result = this->zero_angle_newton(
            distance,
            APEX_IS_MAX_RANGE_RADIANS,
            ALLOWED_ZERO_ERROR_FEET,
            &result);
        if (!has_error(newton_result)) return result;

        if (newton_result.error().payload<BCLIBC_SolverZeroFindingError>() == nullptr)
            return newton_result.error();

        BCLIBC_WARN("Newton zero-point solve failed, switching to Ridder's fallback.");
        const auto ridder_result = this->find_zero_angle_ridder(
            distance,
            0,
            APEX_IS_MAX_RANGE_RADIANS,
            ALLOWED_ZERO_ERROR_FEET,
            &result);
        if (has_error(ridder_result)) return ridder_result.error();
        return result;
    };

    /**
     * @brief Computes the zero angle for a given target distance.
     *
     * @param distance Target slant distance in feet.
     * @param APEX_IS_MAX_RANGE_RADIANS Threshold for vertical shots in radians.
     * @param ALLOWED_ZERO_ERROR_FEET Maximum allowable error in feet.
     *
     * @return Zero angle (barrel elevation) in radians; or a BCLIBC_SolverZeroFindingError
     * if zero-finding fails to converge.
     * OPTIMIZATION: Uses SinglePointHandler instead of full trajectory buffer.
     * Memory: 192 bytes per iteration vs ~N*64 bytes
     * Speed: 50-90% faster with early termination
     */
    BCLIBC_Result<double> BCLIBC_BaseEngine::zero_angle_newton(
        double distance,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET,
        BCLIBC_ZeroPointResult *result_out)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);
        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        if (result_out != nullptr)
        {
            result_out->has_point = false;
        }

        BCLIBC_ZeroInitialData init_data;

        const auto init_result = this->init_zero_calculation(
            distance,
            APEX_IS_MAX_RANGE_RADIANS,
            ALLOWED_ZERO_ERROR_FEET,
            init_data); // pass pointer directly, not &range_error
        if (has_error(init_result)) return init_result.error();

        double look_angle_rad = init_data.look_angle_rad;
        double slant_range_ft = init_data.slant_range_ft;
        double target_x_ft = init_data.target_x_ft;
        double target_y_ft = init_data.target_y_ft;

        if (init_data.status == BCLIBC_ZeroInitialStatus::DONE)
        {
            if (result_out != nullptr)
            {
                result_out->angle_rad = look_angle_rad;
            }
            return look_angle_rad; // immediately return when already done
        }

        BCLIBC_BaseTrajData hit;

        double _cZeroFindingAccuracy = this->config.cZeroFindingAccuracy;
        int _cMaxIterations = this->config.cMaxIterations;

        int iterations_count = 0;
        double range_error_ft = 9e9;
        double prev_range_error_ft = 9e9;
        double prev_height_error_ft = 9e9;
        double damping_factor = 1.0;
        double damping_rate = 0.7;
        double last_correction = 0.0;
        double height_error_ft = _cZeroFindingAccuracy * 2;

        double required_drop_ft = zero_search_required_drop_ft(target_x_ft, target_y_ft);

        double current_distance = 0.0;
        double trajectory_angle = 0.0;

        // Backup, widen and restore the limits: the first guesses fall a long way before the target (see above).
        // The altitude test was `cMinimumAltitude - alt0 > required_drop_ft`, which compares a (negative) offset below
        // the muzzle with a positive drop and so was almost never true: the altitude limit was not widened at all.
        BCLIBC_ValueGuard<double> cMaximumDrop_guard(
            &this->config.cMaximumDrop,
            zero_search_max_drop(this->config.cMaximumDrop, required_drop_ft));

        BCLIBC_ValueGuard<double> cMinimumAltitude_guard(
            &this->config.cMinimumAltitude,
            zero_search_min_altitude(this->config.cMinimumAltitude, this->shot.alt0, required_drop_ft));

        // The unknown is the elevation E of the vertical plane (aim_elevation); with a cant the shot's elevation and azimuth
        // follow it (see set_aim). The first trial is the shot as given, aimed consistently.
        if (this->shot.cant_sine != 0.0)
        {
            this->set_aim(this->shot.barrel_elevation);
        }
        else
        {
            this->aim_elevation = this->shot.barrel_elevation;
        }

        // Main iteration loop
        while (iterations_count < _cMaxIterations)
        {
            // reset handler for integration result
            BCLIBC_TerminationReason reason;

            // Using SinglePointHandler with early termination
            BCLIBC_SinglePointHandler handler(
                BCLIBC_BaseTrajData_InterpKey::POS_X,
                target_x_ft,
                &reason // Enable early termination
            );

            const auto integration_result = this->integrate(target_x_ft, handler, reason);
            if (has_error(integration_result)) return integration_result.error();

            // A trajectory that ends before the target is used at its last point: the distance term then makes the
            // step non-convergent, which is a ZeroFindingError and so lets zero_angle_with_fallback switch to Ridder's
            // method. (It used to be a SolverRuntimeError, which no fallback catches.)
            const auto hit_result = handler.found() ? handler.get_result() : handler.get_last();
            const auto *hit_ref = (hit_result.has_value() ? &hit_result.value() : nullptr);
            if (hit_ref == nullptr)
            {
                return BCLIBC_Error{BCLIBC_SolverRuntimeError{"Failed to interpolate trajectory at target distance"}};
            }
            hit = hit_ref->get();

            if (hit.time == 0.0)
            {
                // Integrator returned initial point - consider removing constraints / bail out
                break;
            }

            current_distance = hit.px;
            if (2 * current_distance < target_x_ft && this->aim_elevation == 0.0 && look_angle_rad < 1.5)
            {
                this->set_aim(0.01);
                iterations_count++;
                continue;
            }

            double ca = std::cos(look_angle_rad);
            double sa = std::sin(look_angle_rad);
            double height_diff_ft = hit.py * ca - hit.px * sa;
            double look_dist_ft = hit.px * ca + hit.py * sa;
            double range_diff_ft = look_dist_ft - slant_range_ft;
            range_error_ft = std::fabs(range_diff_ft);
            height_error_ft = std::fabs(height_diff_ft);
            trajectory_angle = std::atan2(hit.vy, hit.vx);

            double sensitivity = (std::tan(this->aim_elevation - look_angle_rad) * std::tan(trajectory_angle - look_angle_rad));
            double denominator;
            if (sensitivity < -0.5)
            {
                denominator = look_dist_ft;
            }
            else
            {
                denominator = look_dist_ft * (1 + sensitivity);
            }

            if (std::fabs(denominator) > 1e-9)
            {
                double correction = -height_diff_ft / denominator;

                if (range_error_ft > ALLOWED_ZERO_ERROR_FEET)
                {
                    if (range_error_ft > prev_range_error_ft - 1e-6)
                    {
                        return BCLIBC_Error{BCLIBC_SolverZeroFindingError{
                            "Distance non-convergent",
                            range_error_ft,
                            iterations_count,
                            this->aim_elevation}};
                    }
                }
                else if (height_error_ft > std::fabs(prev_height_error_ft))
                {
                    damping_factor *= damping_rate;
                    if (damping_factor < 0.3)
                    {
                        return BCLIBC_Error{BCLIBC_SolverZeroFindingError{
                            "Error non-convergent",
                            height_error_ft,
                            iterations_count,
                            this->aim_elevation}};
                    }
                    // Revert previous adjustment
                    this->set_aim(this->aim_elevation - last_correction);
                    correction = last_correction;
                }
                else if (damping_factor < 1.0)
                {
                    damping_factor = 1.0;
                }

                prev_range_error_ft = range_error_ft;
                prev_height_error_ft = height_error_ft;

                if (height_error_ft > _cZeroFindingAccuracy || range_error_ft > ALLOWED_ZERO_ERROR_FEET)
                {
                    double applied_correction = correction * damping_factor;
                    this->set_aim(this->aim_elevation + applied_correction);
                    last_correction = applied_correction;
                }
                else
                {
                    // success
                    break;
                }
            }
            else
            {
                return BCLIBC_Error{BCLIBC_SolverZeroFindingError{
                    "Correction denominator is zero",
                    height_error_ft,
                    iterations_count,
                    this->aim_elevation}};
            }

            iterations_count++;
        }

        if (height_error_ft > _cZeroFindingAccuracy || range_error_ft > ALLOWED_ZERO_ERROR_FEET)
        {
            return BCLIBC_Error{BCLIBC_SolverZeroFindingError{
                "Zero finding failed to converge after maximum iterations",
                height_error_ft,
                iterations_count,
                this->aim_elevation}};
        }

        if (result_out != nullptr)
        {
            result_out->angle_rad = this->aim_elevation;
            auto point_result = BCLIBC_TrajectoryData::from_base(this->shot, hit, BCLIBC_TRAJ_FLAG_RANGE);
            if (has_error(point_result)) return point_result.error();
            result_out->point = point_result.value();
            result_out->has_point = true;
        }

        // success
        return this->aim_elevation;
    };

    /**
     * @brief Computes the range corresponding to a given barrel elevation angle.
     *
     * @param angle_rad Barrel elevation angle in radians.
     *
     * @return Slant distance in feet where the projectile crosses the line-of-sight.
     *
     * OPTIMIZATION: Uses ~128 bytes instead of full trajectory buffer.
     */
    double BCLIBC_BaseEngine::range_for_angle(double angle_rad)
    {
        const auto range = this->range_for_angle_checked(angle_rad);
        return has_error(range) ? 0.0 : range.value();
    }

    /**
     * @brief range_for_angle() that reports a failed integration (a non-finite state) instead of answering 0.
     */
    BCLIBC_Result<double> BCLIBC_BaseEngine::range_for_angle_checked(double angle_rad)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);
        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        this->set_aim(angle_rad);

        // A shot that cannot rise above a downhill line of sight has no crossing to find, and with the limits lifted by
        // find_max_range it would be integrated until the range limit: answer "no crossing" without integrating. The
        // highest the shot gets above the line of sight, in vacuum (drag only lowers it), is its start height over the
        // line plus (v sin(elevation - look))^2 / (2 g cos(look)); it must reach the line. (Wind is not considered.)
        if (this->shot.look_angle < 0.0)
        {
            const double v_perp = this->shot.muzzle_velocity * std::sin(this->shot.barrel_elevation - this->shot.look_angle);
            const double h0 = -this->shot.cant_cosine * this->shot.sight_height * std::cos(this->shot.look_angle);
            const double g = std::fabs(this->config.cGravityConstant);
            const double peak = (v_perp > 0.0 && g > 0.0) ? h0 + v_perp * v_perp / (2.0 * g * std::cos(this->shot.look_angle)) : h0;
            if (peak <= 0.0)
                return 0.0;
        }

        BCLIBC_TerminationReason reason;

        // Use specialized zero-crossing handler
        // For a downhill line of sight the limits are lifted (find_max_range), so a flight time bound ends a shot that
        // never crosses.
        BCLIBC_ZeroCrossingHandler handler(
            this->shot.look_angle,
            &reason,
            this->shot.look_angle < 0.0 ? DOWNHILL_MAX_FLIGHT_TIME_S : 0.0);

        const auto integration_result = this->integrate(this->MAX_INTEGRATION_RANGE, handler, reason);
        if (has_error(integration_result)) return integration_result.error();

        if (handler.found())
        {
            return handler.get_slant_distance();
        }

        // No crossing found - return 0.0
        return 0.0;
    };

    /**
     * @brief Finds the maximum range and corresponding angle for the current shot.
     *
     * @param low_angle_deg Lower bound of angle search in degrees.
     * @param high_angle_deg Upper bound of angle search in degrees.
     * @param APEX_IS_MAX_RANGE_RADIANS Threshold for vertical shots in radians.
     *
     * @return Structure containing maximum range (ft) and angle (rad).
     */
    BCLIBC_Result<BCLIBC_MaxRangeResult> BCLIBC_BaseEngine::find_max_range(
        double low_angle_deg,
        double high_angle_deg,
        double APEX_IS_MAX_RANGE_RADIANS)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);

        // A non-finite bound (NaN or +-Inf) is rejected for every look angle and cant, with the error of a failed
        // integration (the text of the EssentialTerminators check): it used to be swallowed by the cant clip (fmin/fmax
        // drop a NaN), and by a downhill or near-vertical shot, and answer a range of 0 ft.
        if (!std::isfinite(low_angle_deg) || !std::isfinite(high_angle_deg))
        {
            return BCLIBC_Error{BCLIBC_SolverRuntimeError{
                "Non-finite integration state (NaN or Inf in position or velocity): check the shot, atmosphere and configuration inputs"}};
        }

        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        double look_angle_rad = this->shot.look_angle;
        double max_range_ft;
        double angle_at_max_rad;
        BCLIBC_BaseTrajData apex;
        double sdist;

        // Virtually vertical shot
        // π/2 radians = 90 degrees
        if (std::fabs(look_angle_rad - 1.5707963267948966) < APEX_IS_MAX_RANGE_RADIANS)
        {
            const auto apex_result = this->find_apex(apex);
            if (has_error(apex_result)) return apex_result.error();
            sdist = apex.px * std::cos(look_angle_rad) + apex.py * std::sin(look_angle_rad);
            return BCLIBC_MaxRangeResult{sdist, look_angle_rad};
        }

        // A downhill line of sight lies below the muzzle: a shot crosses it far below the muzzle altitude, so the usual
        // "stop at muzzle level" (cMaximumDrop 0) and the caller's altitude limit would end every shot before the
        // crossing and range_for_angle() would answer 0 (no crossing) for all but near-vertical elevations. For such a
        // look angle the two limits are lifted for the search (restored on return); for a level or uphill line of sight
        // nothing changes.
        const bool downhill = look_angle_rad < 0.0;

        // Backup, adjust and restore constraints (emulate @with_max_drop_zero and @with_no_minimum_velocity)
        BCLIBC_ValueGuard<double> cMaximumDrop_guard(
            &this->config.cMaximumDrop,
            downhill
                ? DOWNHILL_NO_LIMIT_FT
                : (this->config.cMaximumDrop != 0.0
                       ? 0.0
                       : this->config.cMaximumDrop));

        BCLIBC_ValueGuard<double> cMinimumAltitude_guard(
            &this->config.cMinimumAltitude,
            downhill
                ? std::fmin(this->config.cMinimumAltitude, this->shot.alt0 - DOWNHILL_NO_LIMIT_FT)
                : this->config.cMinimumAltitude);

        BCLIBC_ValueGuard<double> cMinimumVelocity_guard(
            &this->config.cMinimumVelocity,
            this->config.cMinimumVelocity != 0.0
                ? 0.0
                : this->config.cMinimumVelocity);

        double inv_phi = 0.6180339887498949;              // (std::sqrt(5) - 1) / 2
        double inv_phi_sq = 0.38196601125010515;          // inv_phi^2
        double a = low_angle_deg * 0.017453292519943295;  // Convert to radians
        double b = high_angle_deg * 0.017453292519943295; // Convert to radians
        if (this->shot.cant_sine != 0.0)
        {
            // With a cant the elevation E the search brackets cannot exceed asin(R), R = hypot(sin L, cos L cos cant) (see
            // set_aim). Probes above that limit would all be clamped to one state (equal ranges, `yc > yd` false) and the
            // search would walk away from the maximum, towards the upper bound. Without a cant the bounds are untouched.
            const double reach = std::hypot(std::sin(look_angle_rad), std::cos(look_angle_rad) * this->shot.cant_cosine);
            if (std::isfinite(reach) && reach < 1.0)
            {
                const double limit = std::asin(reach);
                b = std::fmin(b, limit);
                a = std::fmax(a, -limit);
            }
        }
        double h = b - a;
        double c = a + inv_phi_sq * h;
        double d = a + inv_phi * h;
        double yc, yd;

        // A range that cannot be computed (a failed integration) ends the search with its error
        BCLIBC_Result<double> range = this->range_for_angle_checked(c);
        if (has_error(range)) return range.error();
        yc = range.value();
        range = this->range_for_angle_checked(d);
        if (has_error(range)) return range.error();
        yd = range.value();

        // Golden-section search: cMaxIterations iterations, stopping when the bracket is narrower than 1e-6 rad (angle
        // tolerance), as the Python reference. With cMaxIterations 0 the angle is the centre of the initial bracket.
        for (int i = 0; i < this->config.cMaxIterations; i++)
        {
            if (h < 1e-6)
            {
                break;
            }
            if (yc > yd)
            {
                b = d;
                d = c;
                yd = yc;
                h = b - a;
                c = a + inv_phi_sq * h;
                range = this->range_for_angle_checked(c);
                if (has_error(range)) return range.error();
                yc = range.value();
            }
            else
            {
                a = c;
                c = d;
                yc = yd;
                h = b - a;
                d = a + inv_phi * h;
                range = this->range_for_angle_checked(d);
                if (has_error(range)) return range.error();
                yd = range.value();
            }
        }

        angle_at_max_rad = (a + b) / 2;
        range = this->range_for_angle_checked(angle_at_max_rad);
        if (has_error(range)) return range.error();
        max_range_ft = range.value();

        return BCLIBC_MaxRangeResult{max_range_ft, angle_at_max_rad};
    };

    /**
     * @brief A bracketed root that ended on the angle tolerance is a root, not a jump of the error function.
     *
     * The miss at the target is not continuous for a lofted shot near the vertical (a shot that falls short and one that
     * carries past the target differ by thousands of feet) and Ridder's method converges on such a jump all the same. A real
     * root leaves an error that is tiny against the errors at the ends of the initial search bracket (at most 0.005 of the
     * smaller one on the measured grid, all six integration methods); a jump leaves one of their order (at least 1.27).
     * The ratio is the same as the Python reference's CONTINUOUS_ROOT_RATIO. Scale free. Not applied to the exits on the
     * height accuracy (|f| < cZeroFindingAccuracy), which are roots by construction.
     */
    static constexpr double kContinuousRootRatio = 0.45;

    static bool is_continuous_root(double f_root, double f_low0, double f_high0)
    {
        return std::fabs(f_root) <= kContinuousRootRatio * std::fmin(std::fabs(f_low0), std::fabs(f_high0));
    }

    static BCLIBC_Error discontinuity_error(
        double f_root, double f_low0, double f_high0, int iterations, double angle_rad, int lofted)
    {
        // The same text as the Python reference's ZeroFindingError; the error owns a copy of it.
        char reason[BCLIBC_SolverZeroFindingError::kMessageCapacity];
        std::snprintf(
            reason,
            sizeof reason,
            "No continuous %s zero: the error at the returned angle (%.4f deg), %.2f ft, is comparable to the "
            "bracket-end errors f(low)=%.2f, f(high)=%.2f (a discontinuity, not a root)",
            lofted ? "lofted" : "low",
            angle_rad * 57.29577951308232,
            f_root,
            f_low0,
            f_high0);
        BCLIBC_WARN("%s", reason);
        return BCLIBC_Error{BCLIBC_SolverZeroFindingError{reason, std::fabs(f_root), iterations, angle_rad}};
    }

    /**
     * @brief Finds the zero angle using Ridder's method.
     *
     * @param distance Target slant distance in feet.
     * @param lofted Non-zero if a lofted trajectory is allowed.
     * @param APEX_IS_MAX_RANGE_RADIANS Threshold for vertical shots in radians.
     * @param ALLOWED_ZERO_ERROR_FEET Maximum allowable error in feet.
     *
     * @return Zero angle (barrel elevation) in radians; or a BCLIBC_SolverOutOfRangeError
     * if slant_range_ft > max_range_ft, or a BCLIBC_SolverZeroFindingError if zero-finding
     * fails.
     */
    BCLIBC_Result<double> BCLIBC_BaseEngine::find_zero_angle_ridder(
        double distance,
        int lofted,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET,
        BCLIBC_ZeroPointResult *result_out)
    {
        // Block access to engine if it is needed for integration
        std::lock_guard<BCLIBC_Mutex> lock(this->engine_mutex);
        const auto gravity_result = this->check_gravity();
        if (has_error(gravity_result)) return gravity_result.error();

        if (result_out != nullptr)
        {
            result_out->has_point = false;
        }

        auto return_with_point = [this, result_out](double angle_rad, const BCLIBC_BaseTrajData &hit) -> BCLIBC_Result<double>
        {
            if (result_out != nullptr)
            {
                result_out->angle_rad = angle_rad;
                auto point_result = BCLIBC_TrajectoryData::from_base(this->shot, hit, BCLIBC_TRAJ_FLAG_RANGE);
                if (has_error(point_result)) return point_result.error();
                result_out->point = point_result.value();
                result_out->has_point = true;
            }
            return angle_rad;
        };

        BCLIBC_ZeroInitialData init_data;

        const auto init_result = this->init_zero_calculation(
            distance,
            APEX_IS_MAX_RANGE_RADIANS,
            ALLOWED_ZERO_ERROR_FEET,
            init_data);
        if (has_error(init_result)) return init_result.error();

        double look_angle_rad = init_data.look_angle_rad;
        double slant_range_ft = init_data.slant_range_ft;
        double target_x_ft = init_data.target_x_ft;
        double target_y_ft = init_data.target_y_ft;
        double start_height_ft = init_data.start_height_ft;

        if (init_data.status == BCLIBC_ZeroInitialStatus::DONE)
        {
            if (result_out != nullptr)
            {
                result_out->angle_rad = look_angle_rad;
            }
            return look_angle_rad;
        }

        // 1. Find the maximum possible range to establish a search bracket.
        const auto max_range_wrapped = this->find_max_range(
            0,
            90,
            APEX_IS_MAX_RANGE_RADIANS);
        if (has_error(max_range_wrapped)) return max_range_wrapped.error();
        BCLIBC_MaxRangeResult max_range_result = max_range_wrapped.value();

        double max_range_ft = max_range_result.max_range_ft;
        double angle_at_max_rad = max_range_result.angle_at_max_rad;

        // 2. Handle edge cases based on max range.
        if (slant_range_ft > max_range_ft)
        {
            return BCLIBC_Error{BCLIBC_SolverOutOfRangeError{
                "Out of range",
                distance,
                max_range_ft,
                look_angle_rad}};
        }
        if (std::fabs(slant_range_ft - max_range_ft) < ALLOWED_ZERO_ERROR_FEET)
        {
            if (result_out != nullptr)
            {
                result_out->angle_rad = angle_at_max_rad;
            }
            return angle_at_max_rad;
        }

        // Backup, adjust and restore constraints (emulate @with_no_minimum_velocity)
        BCLIBC_ValueGuard<double> cMinimumVelocity_guard(
            &this->config.cMinimumVelocity,
            this->config.cMinimumVelocity != 0.0
                ? 0.0
                : this->config.cMinimumVelocity);

        // The flat edge of the bracket falls below the muzzle before it reaches the target: do not let the drop and
        // altitude limits cut it short (see the note at the top of the file). Only widened, restored on return.
        const double required_drop_ft = zero_search_required_drop_ft(target_x_ft, target_y_ft);
        BCLIBC_ValueGuard<double> cMaximumDrop_guard(
            &this->config.cMaximumDrop,
            zero_search_max_drop(this->config.cMaximumDrop, required_drop_ft));
        BCLIBC_ValueGuard<double> cMinimumAltitude_guard(
            &this->config.cMinimumAltitude,
            zero_search_min_altitude(this->config.cMinimumAltitude, this->shot.alt0, required_drop_ft));

        // 3. Establish search bracket for the zero angle.
        double low_angle, high_angle;
        double sight_height_adjust = 0.0;
        double f_low, f_high;

        if (lofted)
        {
            low_angle = angle_at_max_rad;
            // Upper bound of the lofted search: 89.9 degrees, bit-identical to Python's math.radians(89.9)
            // (1.5690509975429023). The literal that stood here, 1.5690308719637473, is 89.8988 degrees.
            constexpr double kLoftedHighAngleRad = 89.9 * 3.14159265358979323846 / 180.0;
            high_angle = kLoftedHighAngleRad;
        }
        else
        {
            if (start_height_ft > 0.0)
            {
                sight_height_adjust = std::atan2(start_height_ft, target_x_ft);
            }
            low_angle = look_angle_rad - sight_height_adjust;
            high_angle = angle_at_max_rad;
        }

        // Prepare variables for Ridder's method
        double mid_angle, s, next_angle, f_mid, f_next;
        BCLIBC_BaseTrajData low_hit, high_hit, mid_hit, next_hit;

        {
            const auto f_low_result = this->error_at_distance(low_angle, target_x_ft, target_y_ft, &low_hit);
            if (has_error(f_low_result)) return f_low_result.error();
            f_low = f_low_result.value();
        }

        {
            const auto f_high_result = this->error_at_distance(high_angle, target_x_ft, target_y_ft, &high_hit);
            if (has_error(f_high_result)) return f_high_result.error();
            f_high = f_high_result.value();
        }

        // The errors at the ends of the initial bracket: the scale of the error function for the discontinuity check below
        // (never updated by the loop).
        const double f_low0 = f_low;
        const double f_high0 = f_high;

        if (f_low * f_high >= 0)
        {
            // The same text as the Python reference's ZeroFindingError; the error owns a copy of it.
            char reason[BCLIBC_SolverZeroFindingError::kMessageCapacity];
            std::snprintf(
                reason,
                sizeof reason,
                "No %s zero trajectory in elevation range (%.2f, %.2f deg). "
                "Errors at bracket: f(low)=%.2f, f(high)=%.2f",
                lofted ? "lofted" : "low",
                low_angle * 57.29577951308232,
                high_angle * 57.29577951308232,
                f_low,
                f_high);
            BCLIBC_WARN("%s", reason);
            return BCLIBC_Error{BCLIBC_SolverZeroFindingError{
                reason,
                target_y_ft,
                0,
                this->aim_elevation}};
        }

        // 4. Ridder's method implementation
        // cZeroFindingAccuracy is a height tolerance in feet; use a separate
        // constant for the Ridder's angle-bracket convergence checks so they
        // are not affected by the height accuracy setting. 1e-7 rad is the angle
        // tolerance of the Python reference (py_ballisticcalc base_engine.py);
        // a looser one returns a bracket that still misses by feet at a long
        // flight time (near-vertical lofted zeros).
        static const double kRiddersAngleTolRad = 1e-7;
        for (int i = 0; i < this->config.cMaxIterations; i++)
        {
            mid_angle = (low_angle + high_angle) / 2.0;

            {
                const auto f_mid_result = this->error_at_distance(mid_angle, target_x_ft, target_y_ft, &mid_hit);
                if (has_error(f_mid_result)) return f_mid_result.error();
                f_mid = f_mid_result.value();
            }

            // Check if we found exact solution at midpoint
            if (std::fabs(f_mid) < this->config.cZeroFindingAccuracy)
            {
                BCLIBC_DEBUG("Ridder: found exact solution at mid_angle=%.6f", mid_angle);
                return return_with_point(mid_angle, mid_hit);
            }

            // s is the updated point using the root of the linear function
            // through (low_angle, f_low) and (high_angle, f_high)
            // and the quadratic function that passes through those points and (mid_angle, f_mid)
            double _inner = f_mid * f_mid - f_low * f_high;

            BCLIBC_DEBUG("Ridder iteration %d: low_angle=%.12f, high_angle=%.12f, mid_angle=%.12f, "
                         "f_low=%.12f, f_high=%.12f, f_mid=%.12f, _inner=%.12e",
                         i, low_angle, high_angle, mid_angle, f_low, f_high, f_mid, _inner);

            // Check for invalid sqrt argument - should not happen if bracket is valid
            if (_inner <= 0.0)
            {
                BCLIBC_DEBUG("Ridder: _inner <= 0 (%.12e), breaking iteration", _inner);
                break;
            }

            s = std::sqrt(_inner);

            // Should not happen if f_low and f_high have opposite signs
            if (s == 0.0)
            {
                BCLIBC_DEBUG("Ridder: s == 0, breaking iteration");
                break;
            }

            next_angle = mid_angle + (mid_angle - low_angle) * (copysign(1.0, f_low - f_high) * f_mid / s);

            {
                const auto f_next_result = this->error_at_distance(next_angle, target_x_ft, target_y_ft, &next_hit);
                if (has_error(f_next_result)) return f_next_result.error();
                f_next = f_next_result.value();
            }

            // Check if we found exact solution at next_angle
            if (std::fabs(f_next) < this->config.cZeroFindingAccuracy)
            {
                BCLIBC_DEBUG("Ridder: found exact solution at next_angle=%.6f", next_angle);
                return return_with_point(next_angle, next_hit);
            }

            if (std::fabs(next_angle - mid_angle) < kRiddersAngleTolRad)
            {
                if (!is_continuous_root(f_next, f_low0, f_high0))
                    return discontinuity_error(f_next, f_low0, f_high0, i + 1, next_angle, lofted);
                return return_with_point(next_angle, next_hit);
            }

            // Update the bracket
            if (f_mid * f_next < 0)
            {
                low_angle = mid_angle;
                f_low = f_mid;
                high_angle = next_angle;
                f_high = f_next;
            }
            else if (f_low * f_next < 0)
            {
                high_angle = next_angle;
                f_high = f_next;
            }
            else if (f_high * f_next < 0)
            {
                low_angle = next_angle;
                f_low = f_next;
            }
            else
            {
                // If we are here, something is wrong, the root is not bracketed anymore
                BCLIBC_DEBUG("Ridder: root not bracketed anymore, breaking");
                break;
            }

            if (std::fabs(high_angle - low_angle) < kRiddersAngleTolRad)
            {
                if (!is_continuous_root(f_next, f_low0, f_high0))
                    return discontinuity_error(f_next, f_low0, f_high0, i + 1, next_angle, lofted);
                if (result_out != nullptr)
                {
                    return return_with_point(next_angle, next_hit);
                }
                // The same angle as with a point (find_zero_point), not the midpoint of the bracket.
                return next_angle;
            }
        }

        // The loop ran out of iterations (or broke out of an unusable bracket) without a converged exit: every
        // converging exit returns from inside the loop. Report the failure, as the Python reference does
        // (ZeroFindingError "Ridder's method failed to converge."), instead of accepting a bracket or an end error that
        // is merely small: the angle of such a result can miss by feet at a lofted zero.
        return BCLIBC_Error{BCLIBC_SolverZeroFindingError{
            "Ridder's method failed to converge.",
            target_y_ft,
            this->config.cMaxIterations,
            (low_angle + high_angle) / 2.0}};
    };

    BCLIBC_Result<double> BCLIBC_BaseEngine::zero_angle(
        double distance,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET)
    {
        return this->zero_angle_newton(
            distance,
            APEX_IS_MAX_RANGE_RADIANS,
            ALLOWED_ZERO_ERROR_FEET);
    };

    BCLIBC_Result<BCLIBC_ZeroPointResult> BCLIBC_BaseEngine::find_zero_point(
        double distance,
        int lofted,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET)
    {
        BCLIBC_ZeroPointResult result;
        const auto ridder_result = this->find_zero_angle_ridder(
            distance,
            lofted,
            APEX_IS_MAX_RANGE_RADIANS,
            ALLOWED_ZERO_ERROR_FEET,
            &result);
        if (has_error(ridder_result)) return ridder_result.error();
        return result;
    };

    BCLIBC_Result<double> BCLIBC_BaseEngine::find_zero_angle(
        double distance,
        int lofted,
        double APEX_IS_MAX_RANGE_RADIANS,
        double ALLOWED_ZERO_ERROR_FEET)
    {
        return this->find_zero_angle_ridder(
            distance,
            lofted,
            APEX_IS_MAX_RANGE_RADIANS,
            ALLOWED_ZERO_ERROR_FEET);
    };
}; // namespace bclibc
