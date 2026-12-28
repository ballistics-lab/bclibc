#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <cstring>
#include "bclibc/traj_filter.hpp"
#include "bclibc/hermite_step.hpp"
#include "bclibc/log.hpp"
#include "bclibc/exceptions.hpp"

namespace bclibc
{
    namespace
    {
        // Return every crossing of the scalar position Hermite polynomial.
        // Bisection of endpoint signs alone misses an up/down pair contained
        // in one adaptive accepted interval.  Splitting at the quadratic
        // derivative roots makes each subinterval monotonic, so each crossing
        // is bracketed without imposing a solver-step-size policy here.
        std::vector<double> hermite_scalar_roots(double y0, double y1,
                                                  double dy0, double dy1,
                                                  double dt)
        {
            const double c = dt * dy0;
            const double b = -3.0 * y0 + 3.0 * y1 - 2.0 * c - dt * dy1;
            const double a = 2.0 * y0 - 2.0 * y1 + c + dt * dy1;
            const auto f = [a, b, c, y0](double u) { return ((a * u + b) * u + c) * u + y0; };
            std::vector<double> points{0.0, 1.0};
            const double qa = 3.0 * a, qb = 2.0 * b, qc = c;
            if (std::abs(qa) > 1e-15)
            {
                const double disc = qb * qb - 4.0 * qa * qc;
                if (disc >= 0.0)
                {
                    const double root = std::sqrt(disc);
                    const double u1 = (-qb - root) / (2.0 * qa);
                    const double u2 = (-qb + root) / (2.0 * qa);
                    if (u1 > 0.0 && u1 < 1.0) points.push_back(u1);
                    if (u2 > 0.0 && u2 < 1.0) points.push_back(u2);
                }
            }
            else if (std::abs(qb) > 1e-15)
            {
                const double u = -qc / qb;
                if (u > 0.0 && u < 1.0) points.push_back(u);
            }
            std::sort(points.begin(), points.end());
            std::vector<double> roots;
            for (size_t i = 1; i < points.size(); ++i)
            {
                double lo = points[i - 1], hi = points[i], flo = f(lo), fhi = f(hi);
                if (flo == 0.0 && lo > 1e-12 && lo < 1.0 - 1e-12) roots.push_back(lo);
                if ((flo < 0.0) == (fhi < 0.0)) continue;
                for (int n = 0; n < 48; ++n)
                {
                    const double mid = 0.5 * (lo + hi), fm = f(mid);
                    if ((flo < 0.0) != (fm < 0.0)) hi = mid;
                    else { lo = mid; flo = fm; }
                }
                // A root at the very end of the interval is a root: the step that ends the flight at a limit (a maximum
                // drop of 0 against a line of sight at the muzzle height, a velocity limit) ends 1e-15 of its length past
                // the crossing, and the next step, where it would be found again, never comes. The sign change over
                // [lo, hi] makes it one crossing: the next interval starts on the far side of it.
                const double root = 0.5 * (lo + hi);
                if (root > 1e-12 && root < 1.0) roots.push_back(root);
            }
            return roots;
        }
    } // namespace

    // ============================================================================
    // BCLIBC_TrajectoryDataFilter
    // ============================================================================

    /**
     * @brief Constructor for trajectory data filter.
     * @param records Reference to a vector where filtered trajectory data will be stored.
     * @param props Shot properties including initial conditions and atmosphere.
     * @param filter_flags Flags specifying which trajectory features to filter (apex, Mach crossings, etc.).
     * @param range_limit Maximum horizontal range to consider for filtering.
     * @param range_step Interval in horizontal distance for recording filtered points.
     * @param time_step Interval in simulation time for recording filtered points.
     */
    BCLIBC_TrajectoryDataFilter::BCLIBC_TrajectoryDataFilter(
        std::vector<BCLIBC_TrajectoryData> &records,
        const BCLIBC_ShotProps &props,
        BCLIBC_TrajFlag filter_flags,
        BCLIBC_TerminationReason &termination_reason_ref,
        double range_limit,
        double range_step,
        double time_step)
        : records(records),
          props(props),
          filter(filter_flags),
          time_of_last_record(0.0),
          time_step(time_step),
          range_step(range_step),
          range_limit(range_limit),
          prev_data(),
          prev_prev_data(),
          next_record_distance(0.0),
          look_angle_tangent(std::tan(props.look_angle)),
          termination_reason_ref(termination_reason_ref) {};

    /**
     * @brief Finalizes trajectory filtering.
     *
     * Ensures that the last trajectory point is recorded if needed.
     */
    BCLIBC_Result<std::monostate> BCLIBC_TrajectoryDataFilter::finalize()
    {
        if (this->termination_reason_ref != BCLIBC_TerminationReason::TARGET_RANGE_REACHED &&
            !this->records.empty())
        {
            const auto last_record = this->get_record(-1);
            const auto *last = last_record.has_value() ? &last_record.value() : nullptr;
            // The terminal row is a sample of its own: a physical event (ZERO / MACH / APEX / MRT) that lies on the last
            // instant of the flight does not stand for it (the Python spec keeps both rows: its event row is at the root, the
            // terminal row at the step end, and an adaptive engine that ends the step AT the event, a maximum drop of 0 against
            // a line of sight at the muzzle height, puts both at one time). Only a scheduled (RANGE) or terminal row already at
            // the last instant is the terminal row, and no second one follows it.
            bool need_terminal = last != nullptr && this->prev_data.time > last->get().time;
            if (last != nullptr && !need_terminal && !(this->prev_data.time < last->get().time))
            {
                constexpr int kEventFlags = BCLIBC_TRAJ_FLAG_ZERO | BCLIBC_TRAJ_FLAG_MACH | BCLIBC_TRAJ_FLAG_APEX | BCLIBC_TRAJ_FLAG_MRT;
                need_terminal = true;
                for (auto it = this->records.rbegin(); it != this->records.rend() && it->time == this->prev_data.time; ++it)
                {
                    if (!(static_cast<int>(it->flag) & kEventFlags))
                    {
                        need_terminal = false;
                        break;
                    }
                }
            }
            if (need_terminal)
            {
                const auto fin_result = BCLIBC_TrajectoryData::from_base(this->props, this->prev_data);
                if (has_error(fin_result)) return fin_result.error();
                this->append(fin_result.value());
            }
        }
        return std::monostate{};
    }
    /**
     * @brief Initializes the filter state based on the first trajectory point.
     * @param data The initial trajectory data point.
     *
     * Adjusts filter flags depending on starting altitude, velocity, and barrel orientation.
     */
    void BCLIBC_TrajectoryDataFilter::init(const BCLIBC_BaseTrajData &data)
    {
        if (filter & BCLIBC_TRAJ_FLAG_MACH)
        {
            double mach;
            double density_ratio;
            this->props.atmo.update_density_factor_and_mach_for_altitude(
                this->props.alt0 + data.py,
                density_ratio,
                mach);

            if (data.velocity().mag() < mach)
            {
                // If we start below Mach 1, we won't look for Mach crossings
                this->filter = (BCLIBC_TrajFlag)((int)this->filter & ~(int)BCLIBC_TRAJ_FLAG_MACH);
            }
        }

        if (filter & BCLIBC_TRAJ_FLAG_ZERO)
        {
            if (data.py >= 0)
            {
                // If shot starts above zero then we will only look for a ZERO_DOWN crossing through the line of sight.
                this->filter = (BCLIBC_TrajFlag)(this->filter & ~BCLIBC_TRAJ_FLAG_ZERO_UP);
            }
            else if (data.py < 0 && this->props.barrel_elevation <= this->props.look_angle)
            {
                // If shot starts below zero and barrel points below line of sight we won't look for any crossings.
                this->filter = (BCLIBC_TrajFlag)(this->filter & ~(BCLIBC_TRAJ_FLAG_ZERO | BCLIBC_TRAJ_FLAG_MRT));
            }
        }
    };

    /**
     * @brief Handles a new trajectory data point.
     * @param data The latest raw trajectory data.
     *
     * Delegates to `record()` for interpolation and filtering.
     */
    BCLIBC_Result<std::monostate> BCLIBC_TrajectoryDataFilter::handle(const BCLIBC_BaseTrajData &data)
    {
        return this->record(data);
    };

    BCLIBC_Result<std::monostate> BCLIBC_TrajectoryDataFilter::handle_step(
        const BCLIBC_BaseTrajData &start,
        const BCLIBC_BaseTrajData &end)
    {
        std::vector<BCLIBC_FlaggedData> rows;

        // Accepted Cash-Karp steps may be much wider than output sampling
        // intervals.  Produce all requested rows from this one step instead
        // of retaining a history only to interpolate it later.
        //
        // Time rows are emitted up to time `until` (exclusive of `exclusive_until`): a RANGE row restarts the time schedule
        // from its own time (the schedule's single "last record" clock), so the time rows due before it must be emitted
        // first. A wide step holds both (the last step before the range limit, the 1500 m row after a 3.3 s row); the time
        // loop below ran after the range loop and found its next row already behind the clock, losing the row. With the
        // small steps of the fixed-step methods a range row and an earlier time row rarely share a step.
        const auto emit_time_rows = [&](double until, bool exclusive_until)
        {
            if (!(this->time_step > 0.0)) return;
            while (this->time_of_last_record + this->time_step - this->EPSILON <= until)
            {
                const double record_time = this->time_of_last_record + this->time_step;
                if (exclusive_until && !(record_time < until)) break;
                BCLIBC_BaseTrajData sample;
                if (!hermite_step::at_time(start, end, record_time, sample))
                {
                    break;
                }
                this->time_of_last_record = record_time;
                this->add_row(rows, sample, BCLIBC_TRAJ_FLAG_RANGE);
            }
        };

        if (this->range_step > 0.0)
        {
            while (this->next_record_distance + this->range_step - this->EPSILON <= end.px)
            {
                const double record_distance = this->next_record_distance + this->range_step;
                if (record_distance > this->range_limit + this->EPSILON)
                {
                    this->range_step = -1.0;
                    break;
                }

                BCLIBC_BaseTrajData sample;
                if (!hermite_step::at_key(start, end, BCLIBC_BaseTrajData_InterpKey::POS_X, record_distance, sample))
                {
                    break;
                }
                emit_time_rows(sample.time, true);
                this->next_record_distance += this->range_step;
                this->time_of_last_record = sample.time;
                this->add_row(rows, sample, BCLIBC_TRAJ_FLAG_RANGE);
            }
        }

        // The time schedule ends where the trajectory does: a wide (adaptive) step that crosses the range limit holds the row at
        // the limit and, when the time step is shorter than the part of the step past it, time rows after it. The terminator
        // stops the shot at this step (px > range limit), so no row may lie past the limit: cut the schedule at the time of the
        // crossing (the Python SciPy engine does the same: its schedule ends at t_limit). A step that starts past the limit
        // (the limit is not tested before the third step) holds no time row at all.
        double time_rows_until = end.time;
        bool emit_time_rows_now = true;
        if (this->time_step > 0.0 && end.px > this->range_limit)
        {
            BCLIBC_BaseTrajData at_limit;
            if (start.px > this->range_limit)
                emit_time_rows_now = false;
            else if (hermite_step::at_key(start, end, BCLIBC_BaseTrajData_InterpKey::POS_X, this->range_limit, at_limit))
                time_rows_until = std::fmin(end.time, at_limit.time);
        }
        if (emit_time_rows_now)
            emit_time_rows(time_rows_until, false);

        if ((this->filter & BCLIBC_TRAJ_FLAG_APEX) && start.vy > 0.0 && end.vy <= 0.0)
        {
            BCLIBC_BaseTrajData sample;
            if (hermite_step::at_key(start, end, BCLIBC_BaseTrajData_InterpKey::VEL_Y, 0.0, sample))
            {
                this->add_row(rows, sample, BCLIBC_TRAJ_FLAG_APEX);
                this->filter = (BCLIBC_TrajFlag)(this->filter & ~BCLIBC_TRAJ_FLAG_APEX);
            }
        }

        if ((this->filter & BCLIBC_TRAJ_FLAG_MACH) &&
            start.velocity().mag() > start.mach && end.velocity().mag() < end.mach)
        {
            BCLIBC_BaseTrajData sample;
            if (hermite_step::at_value(start, end,
                                 [](const BCLIBC_BaseTrajData &data)
                                 { return data.velocity().mag() - data.mach; },
                                 0.0, sample))
            {
                this->add_row(rows, sample, BCLIBC_TRAJ_FLAG_MACH);
                this->filter = (BCLIBC_TrajFlag)(this->filter & ~BCLIBC_TRAJ_FLAG_MACH);
            }
        }

        const std::function<double(const BCLIBC_BaseTrajData &)> slant_height =
            [this](const BCLIBC_BaseTrajData &data)
            { return data.py - data.px * this->look_angle_tangent; };
        const double dt = end.time - start.time;
        const double slope0 = start.vy - start.vx * this->look_angle_tangent;
        const double slope1 = end.vy - end.vx * this->look_angle_tangent;
        for (const double u : hermite_scalar_roots(slant_height(start), slant_height(end), slope0, slope1, dt))
        {
            BCLIBC_BaseTrajData sample;
            if (!hermite_step::at_time(start, end, start.time + u * dt, sample)) continue;
            const double slope = sample.vy - sample.vx * this->look_angle_tangent;
            const BCLIBC_TrajFlag flag = slope > 0.0 ? BCLIBC_TRAJ_FLAG_ZERO_UP : BCLIBC_TRAJ_FLAG_ZERO_DOWN;
            if (this->filter & flag)
            {
                this->add_row(rows, sample, flag);
                this->filter = (BCLIBC_TrajFlag)(this->filter & ~flag);
            }
        }

        std::stable_sort(rows.begin(), rows.end(),
                         [](const BCLIBC_FlaggedData &a, const BCLIBC_FlaggedData &b)
                         { return a.data.time < b.data.time; });
        for (const auto &row : rows)
        {
            // Event roots and scheduled samples are separate observations.
            // Do not rewrite either one merely because their timestamps happen
            // to be close (or even equal at a step endpoint).
            const auto trajectory_result = BCLIBC_TrajectoryData::from_base(this->props, row);
            if (has_error(trajectory_result)) return trajectory_result.error();
            this->records.emplace_back(trajectory_result.value());
        }

        this->prev_prev_data = start;
        this->prev_data = end;
        return std::monostate{};
    }

    /**
     * @brief Checks if interpolation between previous data points is possible.
     * @param new_data The current trajectory data point.
     * @return True if we have sufficient previous points to interpolate.
     */
    bool BCLIBC_TrajectoryDataFilter::can_interpolate(const BCLIBC_BaseTrajData &new_data) const
    {
        return (this->prev_prev_data.time >= 0.0) &&
               (this->prev_data.time >= 0.0) &&
               (this->prev_prev_data.time < this->prev_data.time) &&
               (this->prev_data.time < new_data.time);
    };

    /**
     * @brief Records a new trajectory point, interpolates missing points based on time or range,
     *        and applies feature-specific filters (apex, Mach, zero crossings).
     * @param new_data The latest trajectory point from simulation.
     */
    BCLIBC_Result<std::monostate> BCLIBC_TrajectoryDataFilter::record(const BCLIBC_BaseTrajData &new_data)
    {
        std::vector<BCLIBC_FlaggedData> rows;
        bool is_can_interpolate = this->can_interpolate(new_data);

        if (new_data.time == 0.0)
        {
            // Init on first point handle
            this->init(new_data);
            // Always record starting point
            this->add_row(rows, new_data, (this->range_step > 0 || this->time_step) ? BCLIBC_TRAJ_FLAG_RANGE : BCLIBC_TRAJ_FLAG_NONE);
        }
        else
        {
            // region RANGE steps
            if (this->range_step > 0.0)
            {
                while (this->next_record_distance + this->range_step - this->EPSILON <= new_data.px)
                {
                    BCLIBC_BaseTrajData result_data = BCLIBC_BaseTrajData();

                    bool found_data = false;
                    double record_distance = this->next_record_distance + this->range_step;
                    if (record_distance > this->range_limit + this->EPSILON)
                    {
                        this->range_step = -1;
                        break;
                    }
                    if (std::fabs(record_distance - new_data.px) < this->EPSILON)
                    {
                        result_data = new_data;
                        found_data = true;
                    }
                    else if (is_can_interpolate) /* if (this->prev_data && this->prev_prev_data) */
                    {
                        const auto interpolation = BCLIBC_BaseTrajData::interpolate(
                            BCLIBC_BaseTrajData_InterpKey::POS_X, record_distance,
                            this->prev_prev_data, this->prev_data, new_data, result_data);
                        if (has_error(interpolation)) break;
                        found_data = true;
                    }
                    if (found_data)
                    {
                        this->next_record_distance += this->range_step;
                        this->add_row(rows, result_data, BCLIBC_TRAJ_FLAG_RANGE);
                        this->time_of_last_record = result_data.time;
                    }
                    else
                    {
                        // Can't interpolate without valid data/segment
                        break;
                    }
                }
            }
            // endregion RANGE steps
            // region Time steps
            if (is_can_interpolate && this->time_step > 0.0)
            {
                while (this->time_of_last_record + this->time_step - this->EPSILON <= new_data.time)
                {

                    this->time_of_last_record += this->time_step;

                    BCLIBC_BaseTrajData result_data = BCLIBC_BaseTrajData();

                    const auto interpolation = BCLIBC_BaseTrajData::interpolate(
                        BCLIBC_BaseTrajData_InterpKey::TIME, this->time_of_last_record,
                        this->prev_prev_data, this->prev_data, new_data, result_data);
                    if (has_error(interpolation)) break;
                    this->add_row(rows, result_data, BCLIBC_TRAJ_FLAG_RANGE);
                }
            }
            // endregion Time steps
            if (
                is_can_interpolate &&
                this->filter & BCLIBC_TRAJ_FLAG_APEX &&
                this->prev_data.vy > 0 &&
                new_data.vy <= 0)
            {
                // "Apex" is the point where the vertical component of velocity goes from positive to negative.
                BCLIBC_BaseTrajData result_data = BCLIBC_BaseTrajData();

                const auto interpolation = BCLIBC_BaseTrajData::interpolate(
                    BCLIBC_BaseTrajData_InterpKey::VEL_Y, 0.0,
                    this->prev_prev_data, this->prev_data, new_data, result_data);
                if (!has_error(interpolation))
                {
                    this->add_row(rows, result_data, BCLIBC_TRAJ_FLAG_APEX);
                    this->filter = (BCLIBC_TrajFlag)(this->filter & ~BCLIBC_TRAJ_FLAG_APEX);
                }
            }
        }

        // Commit
        if (!rows.empty())
        {
            for (const auto &new_row : rows)
            {
                const auto trajectory_result = BCLIBC_TrajectoryData::from_base(this->props, new_row);
                if (has_error(trajectory_result)) return trajectory_result.error();
                this->records.emplace_back(trajectory_result.value());
            }
        }

        // region Points that must be interpolated on TrajectoryData instances
        if (is_can_interpolate)
        {
            BCLIBC_TrajFlag compute_flags = BCLIBC_TRAJ_FLAG_NONE;
            if (
                this->filter & BCLIBC_TRAJ_FLAG_MACH &&
                new_data.velocity().mag() < new_data.mach)
            {
                compute_flags = (BCLIBC_TrajFlag)(compute_flags | BCLIBC_TRAJ_FLAG_MACH);
                this->filter = (BCLIBC_TrajFlag)(this->filter & ~BCLIBC_TRAJ_FLAG_MACH); // Don't look for more Mach crossings
            }
            // region ZERO checks (done on TrajectoryData objects so we can interpolate for .slant_height)
            if (this->filter & BCLIBC_TRAJ_FLAG_ZERO)
            {
                // Zero reference line is the sight line defined by look_angle
                double reference_height = new_data.px * this->look_angle_tangent;
                // If we haven't seen ZERO_UP, we look for that first
                if (this->filter & BCLIBC_TRAJ_FLAG_ZERO_UP)
                {
                    if (new_data.py >= reference_height)
                    {
                        compute_flags = (BCLIBC_TrajFlag)(compute_flags | BCLIBC_TRAJ_FLAG_ZERO_UP);
                        this->filter = (BCLIBC_TrajFlag)(this->filter & ~BCLIBC_TRAJ_FLAG_ZERO_UP);
                    }
                }
                // We've crossed above sight line; now look for crossing back through it
                else if (this->filter & BCLIBC_TRAJ_FLAG_ZERO_DOWN)
                {
                    if (new_data.py < reference_height)
                    {
                        compute_flags = (BCLIBC_TrajFlag)(compute_flags | BCLIBC_TRAJ_FLAG_ZERO_DOWN);
                        this->filter = (BCLIBC_TrajFlag)(this->filter & ~BCLIBC_TRAJ_FLAG_ZERO_DOWN);
                    }
                }
            }
            // endregion ZERO checks
            if (compute_flags)
            {
                // Instantiate TrajectoryData and interpolate
                const auto t0_result = BCLIBC_TrajectoryData::from_base(this->props, new_data);
                if (has_error(t0_result)) return t0_result.error();
                const auto t1_result = BCLIBC_TrajectoryData::from_base(this->props, this->prev_data);
                if (has_error(t1_result)) return t1_result.error();
                const auto t2_result = BCLIBC_TrajectoryData::from_base(this->props, this->prev_prev_data);
                if (has_error(t2_result)) return t2_result.error();
                const auto &t0 = t0_result.value();
                const auto &t1 = t1_result.value();
                const auto &t2 = t2_result.value();
                std::vector<BCLIBC_TrajectoryData> add_td;
                if (compute_flags & BCLIBC_TRAJ_FLAG_MACH)
                {
                    const auto interpolated = BCLIBC_TrajectoryData::interpolate(
                            BCLIBC_TrajectoryData_InterpKey::MACH,
                            1.0,
                            t0, t1, t2,
                            BCLIBC_TRAJ_FLAG_MACH);
                    if (has_error(interpolated)) return interpolated.error();
                    add_td.push_back(interpolated.value());
                }
                if (compute_flags & BCLIBC_TRAJ_FLAG_ZERO)
                {
                    const auto interpolated = BCLIBC_TrajectoryData::interpolate(
                            BCLIBC_TrajectoryData_InterpKey::SLANT_HEIGHT,
                            0.0,
                            t0, t1, t2,
                            compute_flags);
                    if (has_error(interpolated)) return interpolated.error();
                    add_td.push_back(interpolated.value());
                }
                // Add TrajectoryData, keeping `results` sorted by time.
                for (const auto &td : add_td)
                {
                    this->merge_sorted_record(
                        this->records,
                        td,
                        [](const BCLIBC_TrajectoryData &t)
                        { return t.time; });
                }
            }
        }

        // endregion
        this->prev_prev_data = this->prev_data;
        this->prev_data = new_data;
        return std::monostate{};
    };

    /**
     * @brief Returns the vector of filtered and processed trajectory data.
     * @return Const reference to stored trajectory records.
     */
    std::vector<BCLIBC_TrajectoryData> const &BCLIBC_TrajectoryDataFilter::get_records() const
    {
        return this->records;
    };

    /**
     * @brief Appends a new trajectory data point to the stored records.
     * @param new_data Trajectory data to append.
     */
    void BCLIBC_TrajectoryDataFilter::append(const BCLIBC_TrajectoryData &new_data)
    {
        this->records.push_back(new_data);
    };

    /**
     * @brief Retrieves a specific trajectory record by index.
     * @param index Positive or negative index (negative counts from end).
     * @return A reference wrapper for the requested record, or BCLIBC_OutOfRangeError.
     *
     * @warning The referenced record is invalidated when the records vector reallocates.
     */
    BCLIBC_Result<std::reference_wrapper<const BCLIBC_TrajectoryData>>
    BCLIBC_TrajectoryDataFilter::get_record(std::ptrdiff_t index) const noexcept
    {
        const size_t size = this->records.size();
        if (size == 0)
        {
            return BCLIBC_Error{BCLIBC_OutOfRangeError{
                "Cannot get record from empty trajectory data.", static_cast<double>(index), 0.0, 0.0}};
        }
        const std::ptrdiff_t signed_size = static_cast<std::ptrdiff_t>(size);
        const std::ptrdiff_t effective_index = (index >= 0) ? index : signed_size + index;
        if (effective_index < 0 || effective_index >= signed_size)
        {
            return BCLIBC_Error{BCLIBC_OutOfRangeError{
                "Index is out of bounds.", static_cast<double>(index), 0.0,
                static_cast<double>(signed_size - 1)}};
        }
        return std::cref(this->records[static_cast<size_t>(effective_index)]);
    };

    /**
     * @brief Inserts a legacy record into a sorted container, merging only at
     *        an exactly identical timestamp.
     * @tparam T Type of record (TrajectoryData or FlaggedData)
     * @tparam TimeAccessor Function to access time from record.
     * @param container The vector to insert into.
     * @param new_record The new record to insert.
     * @param getTime Function to access the record's timestamp.
     */
    template <typename T, typename TimeAccessor>
    void BCLIBC_TrajectoryDataFilter::merge_sorted_record(
        std::vector<T> &container,
        const T &new_record,
        TimeAccessor getTime)
    {
        double new_time = getTime(new_record);

        auto it = std::lower_bound(
            container.begin(),
            container.end(),
            new_time,
            [&getTime](const T &record_data, double time_to_find)
            {
                return getTime(record_data) < time_to_find;
            });

        if (it != container.end() && getTime(*it) == new_time)
        {
            it->flag = (BCLIBC_TrajFlag)(it->flag | new_record.flag);
            return;
        }

        if (it != container.begin())
        {
            auto prev_it = std::prev(it);

            if (getTime(*prev_it) == new_time)
            {
                prev_it->flag = (BCLIBC_TrajFlag)(prev_it->flag | new_record.flag);
                return;
            }
        }

        container.insert(it, new_record);
    };

    /**
     * @brief Adds a new row of trajectory data with a specific flag to a container,
     *        maintaining sorted order by time.
     * @param rows Vector to add the row to.
     * @param data Trajectory data to add.
     * @param flag Trajectory feature flag.
     */
    void BCLIBC_TrajectoryDataFilter::add_row(std::vector<BCLIBC_FlaggedData> &rows, const BCLIBC_BaseTrajData &data, BCLIBC_TrajFlag flag)
    {
        rows.push_back({data, flag});
    };

    // ============================================================================
    // BCLIBC_GenericTerminator
    // ============================================================================

    /**
     * @brief Constructs generic terminator with lambda condition.
     *
     * @param reason_ref Reference to reason variable
     * @param reason_value Value to set when condition triggers
     * @param condition Lambda that returns true when termination should occur
     * @param debug_name Optional name for debug logging
     */
    BCLIBC_GenericTerminator::BCLIBC_GenericTerminator(
        BCLIBC_TerminationReason &termination_reason_ref,
        BCLIBC_TerminationReason reason_value,
        std::function<bool(const BCLIBC_BaseTrajData &)> condition,
        const char *debug_name)
        : termination_reason_ref(termination_reason_ref),
          reason_value(reason_value),
          condition(condition),
          debug_name(debug_name) {};

    BCLIBC_Result<std::monostate> BCLIBC_GenericTerminator::handle(const BCLIBC_BaseTrajData &data)
    {
        if (condition(data))
        {
            termination_reason_ref = reason_value;
            BCLIBC_DEBUG("%s triggered", debug_name);
        }
        return std::monostate{};
    };

    // ============================================================================
    // BCLIBC_EssentialTerminators
    // ============================================================================

    BCLIBC_EssentialTerminators::BCLIBC_EssentialTerminators(
        const BCLIBC_ShotProps &shot,
        double range_limit_ft,
        double min_velocity_fps,
        double max_drop_ft,
        double min_altitude_ft,
        BCLIBC_TerminationReason &termination_reason_ref)
        : range_limit_ft(range_limit_ft),
          step_count(0), // Always start from 0
          initial_seen(false),
          min_velocity_fps(min_velocity_fps),
          max_drop_ft(-std::fabs(max_drop_ft) + std::fmin(0.0, -shot.cant_cosine * shot.sight_height)),
          min_altitude_ft(min_altitude_ft),
          initial_altitude_ft(shot.alt0),
          termination_reason_ref(termination_reason_ref) {};

    BCLIBC_Result<std::monostate> BCLIBC_EssentialTerminators::handle(const BCLIBC_BaseTrajData &data)
    {
        if (this->termination_reason_ref != BCLIBC_TerminationReason::NO_TERMINATE) return std::monostate{};
        // A non-finite state (NaN or Inf in a position or velocity component: an invalid input, an atmosphere or a
        // gravity that is NaN) makes every limit below compare false, so no terminator would ever fire and the integration
        // (and every search that calls it) would never return. It is checked once per step, here, not in the stages; one
        // sum is non-finite if any of its terms is.
        const double velocity = data.velocity().mag();
        if (!std::isfinite(velocity + data.px + data.py + data.pz))
        {
            return BCLIBC_Error{BCLIBC_SolverRuntimeError{
                "Non-finite integration state (NaN or Inf in position or velocity): check the shot, atmosphere and configuration inputs"}};
        }
        // The first sample is the initial point, not the end of a step. The limits are tested after a step (the Python
        // engines integrate one step and then test), so a shot that starts outside a limit still takes that step and
        // keeps its terminal point: the filter's finalize() adds the last step end as the terminal row. Stopping at the
        // initial point left the integrator without a first handle_step(), and the shot ended with the start row alone.
        if (!this->initial_seen) { this->initial_seen = true; return std::monostate{}; }
        // step_count counts step ends only (the initial sample is not one): the range limit is not tested before the
        // third step, as the Python engines (`while x <= range_limit or step_count < 3`) and tiny_bclibc. The other
        // limits are not gated there either.
        ++this->step_count;
        if (this->step_count >= this->MIN_ITERATIONS_COUNT && data.px > this->range_limit_ft)
        { this->termination_reason_ref = BCLIBC_TerminationReason::TARGET_RANGE_REACHED; BCLIBC_DEBUG("MaxRange limit reached: %.2f > %.2f", data.px, this->range_limit_ft); return std::monostate{}; }
        const BCLIBC_TerminationReason limit = this->limit_reached(data, velocity);
        if (limit != BCLIBC_TerminationReason::NO_TERMINATE)
        {
            this->termination_reason_ref = limit;
            BCLIBC_DEBUG("Limit %d reached: v=%.2f y=%.2f alt=%.2f", (int)limit, velocity, data.py, this->initial_altitude_ft + data.py);
        }
        return std::monostate{};
    };

    BCLIBC_TerminationReason BCLIBC_EssentialTerminators::limit_reached(const BCLIBC_BaseTrajData &data, double velocity) const
    {
        if (velocity < this->min_velocity_fps) return BCLIBC_TerminationReason::MINIMUM_VELOCITY_REACHED;
        if (data.py < this->max_drop_ft) return BCLIBC_TerminationReason::MAXIMUM_DROP_REACHED;
        // downward only: a shot below the minimum altitude that still climbs is not stopped
        if (data.vy <= 0.0 && this->initial_altitude_ft + data.py < this->min_altitude_ft) return BCLIBC_TerminationReason::MINIMUM_ALTITUDE_REACHED;
        return BCLIBC_TerminationReason::NO_TERMINATE;
    }

    bool BCLIBC_EssentialTerminators::truncate_step(
        const BCLIBC_BaseTrajData &start,
        const BCLIBC_BaseTrajData &end,
        BCLIBC_BaseTrajData &truncated)
    {
        if (this->termination_reason_ref != BCLIBC_TerminationReason::NO_TERMINATE || !this->initial_seen) return false;
        const double end_velocity = end.velocity().mag();
        if (!std::isfinite(end_velocity + end.px + end.py + end.pz)) return false; // handle() reports it
        // handle() will count this step: the range limit (priority over the others) ends the flight at it
        if (this->step_count + 1 >= this->MIN_ITERATIONS_COUNT && end.px > this->range_limit_ft) return false;
        if (this->limit_reached(end, end_velocity) == BCLIBC_TerminationReason::NO_TERMINATE) return false;
        if (this->limit_reached(start, start.velocity().mag()) != BCLIBC_TerminationReason::NO_TERMINATE) return false;
        const double dt = end.time - start.time;
        if (!(dt > 0.0)) return false;

        // The event is the first instant of the step at which a limit holds: bisection on the dense output (position cubic
        // Hermite, velocity its derivative), 50 halvings take the bracket to dt * 1e-15. `hi` always holds a limit, so the
        // state returned is on the far side of the limit by the bisection residue and handle() fires on it.
        double lo = start.time;
        double hi = end.time;
        BCLIBC_BaseTrajData hi_state = end;
        for (int i = 0; i < 50; ++i)
        {
            const double mid = 0.5 * (lo + hi);
            if (!(mid > lo && mid < hi)) break;
            BCLIBC_BaseTrajData sample;
            if (!hermite_step::at_time(start, end, mid, sample)) return false;
            if (this->limit_reached(sample, sample.velocity().mag()) != BCLIBC_TerminationReason::NO_TERMINATE)
            {
                hi = mid;
                hi_state = sample;
            }
            else
            {
                lo = mid;
            }
        }
        // The limit holds from the very first instant: the flight starts ON the limit (a maximum drop equal to the start
        // height, for one). That is a shot that starts outside a limit, not an event inside the step: it keeps its first
        // full step and its terminal row, as above.
        if (hi - start.time <= 1e-6 * dt) return false; // within rounding of the start (a drop of g t^2 / 2 below a limit at the start height is not representable before ~1e-8 of the step)
        truncated = hi_state;
        return true;
    };

    // ============================================================================
    // BCLIBC_SinglePointHandler
    // ============================================================================

    /**
     * @brief Constructs handler for single-point interpolation.
     * @param key_kind Type of key to search by (POS_X, VEL_Y, etc.)
     * @param target_value Target value to interpolate at
     * @param termination_reason_ptr Optional pointer to reason for early termination
     */
    BCLIBC_SinglePointHandler::BCLIBC_SinglePointHandler(
        BCLIBC_BaseTrajData_InterpKey key_kind,
        double target_value,
        BCLIBC_TerminationReason *termination_reason_ptr)
        : key_kind(key_kind),
          target_value(target_value),
          is_found(false),
          count(0),
          target_passed(false),
          termination_reason_ptr(termination_reason_ptr) {};

    void BCLIBC_SinglePointHandler::push_point(const BCLIBC_BaseTrajData &data)
    {
        if (this->count >= 3) { this->points[0] = this->points[1]; this->points[1] = this->points[2]; this->points[2] = data; }
        else { this->points[this->count] = data; ++this->count; }
    }

    BCLIBC_Result<std::monostate> BCLIBC_SinglePointHandler::handle(const BCLIBC_BaseTrajData &data)
    {
        if (this->is_found) return std::monostate{};
        this->push_point(data);
        if (this->count < 3 || this->target_passed) return std::monostate{};
        const auto crosses = [this](const BCLIBC_BaseTrajData &a, const BCLIBC_BaseTrajData &b)
        {
            const double va = a[this->key_kind];
            const double vb = b[this->key_kind];
            return (va <= this->target_value && this->target_value <= vb) || (vb <= this->target_value && this->target_value <= va);
        };
        // The first segment (start point .. end of the first step) has no window of its own before the third point
        // arrives, so it is checked once, here, with the very window the later steps use (the x <= x1 branch of the
        // 3-point interpolation): a crossing inside the first step (the apex of a shot with a tiny elevation, time 0)
        // is no longer missed. If this finds nothing (no crossing, or a degenerate segment) the later steps are
        // handled exactly as before.
        if (this->count == 3 && !this->first_segment_checked)
        {
            this->first_segment_checked = true;
            if (crosses(this->points[0], this->points[1])
                && !has_error(BCLIBC_BaseTrajData::interpolate(this->key_kind, this->target_value, this->points[0], this->points[1], this->points[2], this->result)))
            {
                this->target_passed = true;
                this->is_found = true;
                if (termination_reason_ptr != nullptr) { *this->termination_reason_ptr = BCLIBC_TerminationReason::HANDLER_REQUESTED_STOP; BCLIBC_INFO("BCLIBC_SinglePointHandler requested early termination"); }
                return std::monostate{};
            }
        }
        if (!crosses(this->points[1], this->points[2])) return std::monostate{};
        this->target_passed = true;
        const auto interpolation = BCLIBC_BaseTrajData::interpolate(this->key_kind, this->target_value, this->points[0], this->points[1], this->points[2], this->result);
        if (has_error(interpolation)) return std::monostate{};
        this->is_found = true;
        if (termination_reason_ptr != nullptr) { *this->termination_reason_ptr = BCLIBC_TerminationReason::HANDLER_REQUESTED_STOP; BCLIBC_INFO("BCLIBC_SinglePointHandler requested early termination"); }
        return std::monostate{};
    };

    BCLIBC_Result<std::monostate> BCLIBC_SinglePointHandler::handle_step(
        const BCLIBC_BaseTrajData &start,
        const BCLIBC_BaseTrajData &end)
    {
        if (this->is_found) return std::monostate{};
        // The crossing is located on the Hermite interpolant of this step, whatever the key (as the rows of the trajectory
        // filter): a step that brackets the target ends the search. Only a step that cannot be interpolated (not
        // increasing in time) falls back to the 3-point window of raw points.
        if (!hermite_step::brackets(hermite_step::key_value(start, this->key_kind), hermite_step::key_value(end, this->key_kind), this->target_value))
        {
            // Not bracketed: the 3-point window would not find a crossing either; keep the window for the fallback only.
            this->push_point(end);
            return std::monostate{};
        }
        if (!hermite_step::at_key(start, end, this->key_kind, this->target_value, this->result)) return this->handle(end);
        this->is_found = true; this->target_passed = true;
        if (this->termination_reason_ptr != nullptr) { *this->termination_reason_ptr = BCLIBC_TerminationReason::HANDLER_REQUESTED_STOP; BCLIBC_INFO("BCLIBC_SinglePointHandler requested early termination"); }
        return std::monostate{};
    }

    /**
     * @brief Returns whether target point was found and interpolated.
     */
    bool BCLIBC_SinglePointHandler::found() const { return this->is_found; };

    /**
     * @brief Returns interpolated result.
     * @return A reference wrapper for the result, or BCLIBC_RuntimeError if not found.
     */
    BCLIBC_Result<std::reference_wrapper<const BCLIBC_BaseTrajData>>
    BCLIBC_SinglePointHandler::get_result() const noexcept
    {
        if (!this->is_found)
        {
            return BCLIBC_Error{BCLIBC_RuntimeError{"Target point not found during integration"}};
        }
        return std::cref(this->result);
    };

    BCLIBC_Result<std::reference_wrapper<const BCLIBC_BaseTrajData>>
    BCLIBC_SinglePointHandler::get_last() const noexcept
    {
        if (this->count == 0)
        {
            return BCLIBC_Error{BCLIBC_OutOfRangeError{
                "Cannot get last point: the handler is empty (count = 0).", 0.0, 1.0, 3.0}};
        }

        if (this->count >= 3)
        {
            return std::cref(this->points[2]);
        }
        return std::cref(this->points[this->count - 1]);
    }

    /**
     * @brief Returns number of points processed.
     */
    int BCLIBC_SinglePointHandler::get_count() const { return this->count; };

    // ============================================================================
    // BCLIBC_ZeroCrossingHandler
    // ============================================================================

    /**
     * @brief Constructs handler for zero-crossing detection.
     * @param look_angle_rad Look angle in radians (line of sight angle)
     * @param termination_reason_ptr Optional pointer to reason for early termination
     */
    BCLIBC_ZeroCrossingHandler::BCLIBC_ZeroCrossingHandler(
        double look_angle_rad, BCLIBC_TerminationReason *termination_reason_ptr, double max_time_s)
        : look_angle_cos_(std::cos(look_angle_rad)),
          look_angle_sin_(std::sin(look_angle_rad)),
          is_found(false),
          result_slant_distance(0.0),
          has_prev_(false),
          termination_reason_ptr(termination_reason_ptr),
          max_time_s_(max_time_s) {};

    BCLIBC_Result<std::monostate> BCLIBC_ZeroCrossingHandler::handle(const BCLIBC_BaseTrajData &data)
    {
        if (this->is_found)
            return std::monostate{}; // Already found crossing

        if (!this->has_prev_)
        {
            this->prev_point = data;
            this->has_prev_ = true;
            return std::monostate{};
        }

        // Compute slant heights
        double h_prev = this->prev_point.py * this->look_angle_cos_ - this->prev_point.px * this->look_angle_sin_;
        double h_curr = data.py * this->look_angle_cos_ - data.px * this->look_angle_sin_;

        // Check for zero-down crossing (positive -> negative/zero)
        if (h_prev > 0.0 && h_curr <= 0.0)
        {
            // Locate the crossing on the cubic Hermite interpolant of the step (position and velocity at both ends),
            // as the trajectory filter does for its ZERO_DOWN rows. A straight chord between two raw points is
            // far off for the large steps of the adaptive integrators (several percent of the range).
            BCLIBC_BaseTrajData hit;
            double ix, iy;
            if (hermite_step::at_slant(this->prev_point, data, this->look_angle_cos_, this->look_angle_sin_, 0.0, hit))
            {
                ix = hit.px;
                iy = hit.py;
            }
            else
            {
                // The interpolant could not be evaluated (degenerate step): fall back to the chord.
                const double denom = h_prev - h_curr;
                const double t = denom == 0.0 ? 1.0 : std::fmax(0.0, std::fmin(1.0, h_prev / denom));
                ix = this->prev_point.px + t * (data.px - this->prev_point.px);
                iy = this->prev_point.py + t * (data.py - this->prev_point.py);
            }

            // Compute slant distance (the height over the line of sight is zero here, so there is nothing to penalise
            // as the Python engine does with `slant_distance - |slant_height|`).
            this->result_slant_distance = ix * this->look_angle_cos_ + iy * this->look_angle_sin_;
            this->is_found = true;
            if (this->termination_reason_ptr != nullptr)
            {
                *this->termination_reason_ptr = BCLIBC_TerminationReason::HANDLER_REQUESTED_STOP;
                BCLIBC_INFO("BCLIBC_ZeroCrossingHandler requested early termination");
            }
        }

        // A shot that never comes back down (a wind that carries it along the line of sight) has no crossing to wait for.
        if (this->max_time_s_ > 0.0 && data.time > this->max_time_s_ && !this->is_found)
        {
            if (this->termination_reason_ptr != nullptr)
                *this->termination_reason_ptr = BCLIBC_TerminationReason::HANDLER_REQUESTED_STOP;
        }

        this->prev_point = data;
        return std::monostate{};
    };

    /**
     * @brief Returns whether zero-crossing was found.
     */
    bool BCLIBC_ZeroCrossingHandler::found() const { return this->is_found; };

    /**
     * @brief Returns slant distance at zero-crossing.
     * @return Slant distance in feet, or 0.0 if not found.
     */
    double BCLIBC_ZeroCrossingHandler::get_slant_distance() const { return this->result_slant_distance; };

}; // namespace bclibc
