#pragma once
#include <string_view>
namespace gtav::startup {
inline constexpr std::string_view kS01 = R"GTAVS01(# GTA V-Port 1.0.0 | Equilibrio | EXT1 candidate - physical validation pending
# GTA V-Port 1.0.0 - PERFIL EQUILIBRIO (escala 0.55; alvo 25-30 FPS, piso ~20)
# Mantem sombras, reflexos, grama e iluminacao; corta populacao e LOD pra aliviar o CPU. anim/script/physics em valores originais.
# Reinicie o jogo por completo.
log_file = "sdmc:/switch/GTA-V-Port/logs/gtav.log"
log_level = "info"
log_nonblocking = true
gpu_plugin = "xenos"
headless = true
dlc_enable = true
gtav_native = "on"
gpu_skip_rendering = true
gpu_skip_rendering_lag_ms = 4
gtav_native_spirv_dir = "sdmc:/switch/GTA-V-Port/shaders"
gtav_native_stats = false
gtav_native_vsync = true
gtav_fps_limit = 30
gtav_audio_unsync_at_30 = true
window_presenter = false
guest_memory_large_pages = 1
guest_thread_host_stack_kb = 2048
switch_code_blocks = "hot"
kernel_critsec_spin = 256
thread_address_waits = true
xam_overlapped_delay_ms = 0
heap_free_bitmap = true
guest_sleep_zero_us = 0
switch_guest_audio_threads = "8321B728/831E7ED0"
gtav_native_render_scale = 0.55 # EQUIL: resolucao interna ~704x396; FSR EASU + RCAS 0.35 (base)
gtav_native_render_scale_pitch = 1280
gtav_density = 0.3
gtav_lod_scale = 0.65
gtav_shadow_scale = 0.0
gtav_light_shadows = true
gtav_procobj = true
gtav_distant_cars = false
audio_output_gain_db = 9.0
gtav_audio_reverb = false
gtav_audio_kill_reverb_buses = true
gtav_audio_quiet_xma = 32
gtav_audio_quiet_loop_every = 8
gtav_audio_controller_ms = 50
gtav_audio_native_filters = true
gtav_audio_float_filters = true
gtav_audio_silence_db = -48.0
gtav_audio_max_wave_players = 16
gtav_audio_compact_channels = true
gtav_audio_batch_kicks = true
xma_direct_decode = true
xma_flush_streams = true
xma_frame_cache_mb = 128
audio_xma_diag = false
gtav_audio_diag = false
gtav_reflection_draws = true
gtav_reflection_every = 1
gtav_sun_shadow_every = 1
gtav_light_shadow_draws = true
gtav_scene_fog_meshes = true
gtav_pop_budget = 2
gtav_pop_range = 0.5
gtav_grass = true
gtav_decals = true
gtav_ambient_services = true
gtav_ambient_traffic = false
gtav_ambient_events = true
gtav_native_fence_wait = true
gtav_native_skip_alu_packets = false
gtav_native_skip_state_packets = 0
gtav_native_texture_stable_frames = 8
gtav_native_store_cards = true
gtav_native_fence_release = false
gtav_anim_every = 1
gtav_script_every = 1
gtav_script_throttle = "shop_controller,vehicle_gen_controller,building_controller,stats_controller,mp_registration,randomchar_controller,tuneables_processing"
gtav_physics_max_step = 0
gtav_native_pass_gpu_times = false
gtav_native_vertex_inputs_used = true
gtav_native_fsr = true
gtav_native_fsr_sharpness = 0.35
gtav_native_fsr_bilinear = false
gtav_native_rect_gs = true
gtav_native_fsr_full_size_ui = true
gtav_native_depth_zcull = false
gtav_native_early_depth_tests = 0
gtav_native_skip_silent_draws = false
gtav_native_skip_depth_restore_strips = false
gtav_native_light_fill_reuse = false
gtav_native_cube_every = 10
gtav_native_keep_targets = false
gtav_native_resolve_src_barrier = 2
gtav_pool_list_lock = true
gtav_switch_present_interval = 1
gtav_native_texture_arena = true
gtav_native_texture_arena_mb = 64
gtav_native_vma_block_mb = 32
gtav_native_vma_heap_mb = 4096
gtav_native_texture_memory_mb = 256
gtav_native_pipeline_cache_save_s = 180
gtav_native_preload_all_shaders = false
gtav_native_lazy_shaders = true
gtav_native_new_texture_ms = 3.0 # EQUIL: menos picos de textura
gtav_native_pipeline_wait_ms = 4.0
gtav_native_hold_lost_frames = true
gtav_native_upload_chunk_mb = 32
gtav_native_idle_target_frames = 900
masseffect_io_ranges_mb = 0
gtav_nr_lzx = true
dcbt_prefetch = 2
vsync = false
gtav_native_shader_opt_ubo = true
gtav_native_shader_opt_moves = true
gtav_native_shader_opt_texcoord32 = true
gtav_native_shader_opt_texsize = true
gtav_native_shader_opt_kill_skip = false
gtav_native_shader_opt_color_mask = false
gtav_native_shader_opt_blend_skip = false
gtav_native_shader_opt_vs_outputs = false
gtav_native_ab_sweep = ""
gtav_native_ab_sweep_seconds = 8
gtav_debug_commands = false
gtav_bench_script = ""
gtav_native_fps = false
gtav_deko3d_merge_barriers = false
gtav_deko3d_lean_barriers = false
gtav_deko3d_zcull = false
gtav_deko3d_depth_compression = false
gtav_native_render_scale_depth_pitch = 0
gtav_native_msaa_2x = false
gtav_render_skip = ""

# Logging: retain diagnostic information for comparable stock runs.
log_session_reuse = true
log_max_file_size_mb = 64
log_max_files = 1
gtav_light_shadow_every = 1
gtav_native_draw_clears = true

# Selected guest-frame metadata capture; normal gameplay leaves it disabled.
gtav_diag_capture_frame = 0
gtav_diag_capture_draws = 96

# Review: visual profile preserved; sampled pass timing.
gtav_diag_pass_sample_frames = 0
gtav_deko3d_same_targets_kept = false

gtav_deko3d_safe_color_rebind = false # exact color-only candidate; A/B physical test required

gtav_native_slot_init_fast = true # exact initialization; reversible for A/B

gtav_diag_auto = false

# 0.0.3 targeted candidates, reversible and measured on device.
gtav_native_exact_rgba_resolve_copy = false
gtav_native_small_bc4_decode = true
log_nonblocking_interval_ms = 500
gtav_native_touch_sweep = false

# Review: performance candidates; primary preserves existing visual profile.
gtav_native_graphics_read_wait = false
gtav_native_fsr_rgb_easu = false
gtav_deko3d_precise_depth_resolve = true
gtav_deko3d_tiled_cache = false

gtav_native_preserve_depth_growth = true

gtav_native_ui_texture_refresh = true

gtav_native_ui_texture_extra_ms = 0.0

gtav_native_fsr_rcas_safe = false

gtav_native_log_alpha_states = false

gtav_deko3d_tracked_image_invalidate = false

gtav_deko3d_tracked_target_wait = false

gtav_deko3d_tracked_read_wait = false


# Deterministic pre-release review (old user INI is preserved).
gtav_native_review_toml_only = true
gtav_native_tile_penumbra_all = true
gtav_deko3d_break_dual_issue = true
gtav_native_skip_depth_restore = false
gtav_native_skip_resolves = 0


# 0.0.5 independent controls (restart recommended).
gtav_native_shader_overlay = ""
gtav_native_fps_counter_mode = 1 # 0 queued, 1 fresh resolve, 2 fresh with no detected resource loss
gtav_frame_limit_strict = false # experimental; compare separately
gtav_ped_density = 0.3
gtav_vehicle_density = 0.22
gtav_ped_pop_range = -1.0 # inherits gtav_pop_range
gtav_vehicle_pop_range = 0.4
masseffect_io_ranges_entries = 2048
masseffect_io_ranges_min_kb = 16
masseffect_io_ranges_max_mb = 4

# Round 02: map sampling is optional; preserve authoritative resolves.
gtav_native_sun_map_divisor = 1
gtav_native_local_map_divisor = 1
gtav_native_reflection_map_divisor = 1
gtav_diag_manual_interval_ms = 5000

# Stage 6: coherent allocation, explicit diagnostic controls. Restart to apply raster scales.
gtav_native_coherent_target_scale = false
gtav_native_raster_scale_160 = 0.0
gtav_native_raster_scale_560 = 0.0
gtav_vehicle_light_cutoff_tweak = 0.0
gtav_native_exact_cache = false
gtav_native_check_draw_data = false
gtav_native_fence_copy = true

# External shader/runtime compatibility (restart after changing these)
gtav_native_shader_full_input_hashes = ""
gtav_native_full_constant_upload = true # full-sized aligned UBO, no sparse alias
gtav_native_strict_vertex_stride = false # validate actual guest spans
gtav_native_draw_error_log_limit = 8 # bounded per failure site

gtav_native_shader_compat_hashes = "" # "all" or selected VS/PS hashes; conservative shader execution

# Geometry: packed vertex ABI separates fixed vertex streams from indirect data.
gtav_native_indirect_input_contract = true
gtav_native_indirect_legacy_hashes = "" # restart: selected VS hashes or all; safe conservative fallback
gtav_native_indirect_raw_metadata = true

gtav_native_texture_budget_mb = 384

gtav_native_buffer_budget_mb = 192 # R01: bounded idle cache budget (MiB)


# New native candidate defaults; 0 requests all recorded entries in manual capture.
user_language = 9
gtav_diag_manual_file_mb = 8
gtav_diag_manual_draws = 0
gtav_diag_auto_draws = 16
gtav_diag_manual_resolves = 0
gtav_diag_manual_fetch_slots = 32
gtav_native_arena_growth_pct = 25
gtav_native_arena_initial_mb = 4
gtav_native_arena_spare_budget_mb = 48
gtav_native_low_memory_mb = 800 # EQUIL: protecao de memoria entra antes (min medido: ~912 MB livres)
gtav_native_texture_exact_hashes = ""
gtav_native_texture_no_memo_hashes = ""
gtav_diag_trace_hashes = "D1A3920B7F80DF06,C19A664D2429BFEF,DC3BCCEBDEE92C6F,A5F6332962DD5894,577EF67475FBC62D"
gtav_diag_trace_draws = 128

# Minimum original story loading duration (0 = original timing).
gtav_story_loading_min_seconds = 10.0

# External renderer revision (EXT1). Restart fully.
gtav_nr_d3d_consts = false
gtav_deko3d_texture_skip = false
gtav_native_solar_depth_mode = "guest"
gtav_native_water_alias_mode = "coherent"
gtav_native_water_wave_mode = "cached"
gtav_diag_gpu_probe_mode = "solar"
gtav_diag_manual_detail = true
gtav_native_depth_bias_hashes = ""
gtav_native_farpin_hashes = ""
gtav_native_snapshot_draw_hashes = ""
)GTAVS01";
}
