# The 45 exported functions of include/bclibc/ffi/bclibc_ffi.h (plan 1.5), the single source of the lists that
# check_ffi_v3_header.cmake (the header text) and check_ffi_exports.cmake (the shared library) compare against.
set(BCLIBCFFI_EXPECTED_SYMBOLS
    # general (2)
    BCLIBCFFI_get_version BCLIBCFFI_get_layout
    # lifecycle (4)
    BCLIBCFFI_engine_create BCLIBCFFI_engine_destroy BCLIBCFFI_engine_set_method BCLIBCFFI_engine_get_method
    # state (7)
    BCLIBCFFI_engine_set_config BCLIBCFFI_engine_get_config BCLIBCFFI_engine_set_shot
    BCLIBCFFI_engine_set_tolerances BCLIBCFFI_engine_get_tolerances BCLIBCFFI_engine_get_step_stats
    BCLIBCFFI_engine_trajectory_data_from_base
    # operations (12)
    BCLIBCFFI_engine_integrate BCLIBCFFI_engine_integrate_at BCLIBCFFI_engine_find_apex
    BCLIBCFFI_engine_error_at_distance BCLIBCFFI_engine_init_zero_calculation BCLIBCFFI_engine_find_max_range
    BCLIBCFFI_engine_zero_angle_with_fallback BCLIBCFFI_engine_zero_angle BCLIBCFFI_engine_find_zero_angle
    BCLIBCFFI_engine_zero_point_with_fallback BCLIBCFFI_engine_find_zero_point BCLIBCFFI_engine_range_for_angle
    # dense trajectory (9)
    BCLIBCFFI_traj_seq_create BCLIBCFFI_traj_seq_destroy BCLIBCFFI_traj_seq_append BCLIBCFFI_traj_seq_length
    BCLIBCFFI_traj_seq_data BCLIBCFFI_traj_seq_get BCLIBCFFI_traj_seq_get_at BCLIBCFFI_traj_seq_get_at_slant_height
    BCLIBCFFI_traj_seq_interpolate_at
    # span forms (3)
    BCLIBCFFI_traj_get_at BCLIBCFFI_traj_get_at_slant_height BCLIBCFFI_traj_interpolate_at
    # stateless helpers (8)
    BCLIBCFFI_get_correction BCLIBCFFI_calculate_energy BCLIBCFFI_calculate_ogw BCLIBCFFI_hermite
    BCLIBCFFI_interpolate_3pt BCLIBCFFI_interpolate_2pt BCLIBCFFI_base_traj_interpolate
    BCLIBCFFI_interpolate_trajectory_data)
