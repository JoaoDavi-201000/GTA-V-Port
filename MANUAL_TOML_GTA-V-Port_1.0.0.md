# Manual TOML — GTA V-Port 1.0.0

Referência das 214 variáveis de cada perfil oficial, extraída das declarações do código-fonte da build. As descrições originais em inglês são mantidas para evitar traduções que alterem o significado; os avisos de uso abaixo estão em português. Valores P/E/Q correspondem a Performance, Equilibrio e Qualidade, não necessariamente ao default genérico do SDK.

## Perfis oficiais e desempenho

| Perfil | Meta de FPS (não garantida) | Resolução interna aproximada | Estratégia |
|---|---:|---:|---|
| Performance | 28–30 | 448 × 252 | Cortes fortes de população, LOD, sombras locais, reflexos, grama e decals; upscale bilinear, sem RCAS. Escala abaixo de 0,5 experimental. |
| Equilibrio | acima de 25 | 704 × 396 | Mantém efeitos, FSR EASU/RCAS, frequência de reflexos e sombras locais 1, densidade moderada. Recomendado. |
| Qualidade | em torno de 20 | 896 × 504 | Preserva efeitos e amplia LOD; limita população para moderar pressão CPU. |

O limite de FPS permanece 30 nos três perfis; as metas não são limites de taxa nem medições. Não há overclock obrigatório. O Performance mantém população mínima e pode parecer vazio; não promete que todas as missões rodem a 30 FPS. O orçamento de criação de textura foi elevado de 1,5 para 2,5 ms para reduzir falta de texturas; a espera de pipeline passa de 1 para 2 ms, com retenção do quadro anterior se houver perda por pipeline. Essas opções podem reduzir a taxa aparente, mas evitam privilegiar quadros incompletos. O piso de pressão de memória do Performance passa para 800 MiB (não uma reserva garantida). Os cortes de áudio foram suavizados para preservar mais vozes. O Equilibrio mantém os valores de renderização da referência medida; Qualidade reduz a população de 0,55 para 0,45 e veículos de 0,45 para 0,35, alcance 0,7, preservando escala 0,70. Todos desativam sondas automáticas/trace por hash para jogo normal, mas mantêm logs info para telemetria e captura manual.

Evidência: sessão EXT1 000007818998b19b, 1602 amostras new_front_fps, média 28,89, 98,4% >=25, complete_front_fps média 28,87; heap disponível mínimo 1075,7 MiB. Não é medição de scanout físico nem benchmark controlado dos três novos perfis. Clocks não foram controlados. A sessão anterior a 720p nativo obteve média 23,12 FPS, em outra cena e revisão; não usar como previsão direta.

## Limitações conhecidas

A iluminação solar direta e sombras solares no mundo aberto e a composição subaquática permanecem defeituosas. Também houve relatos de triângulos brancos com chuva/neve, horizonte escuro e sombras de faróis ausentes. Não são considerados resolvidos por estes perfis. Nenhuma nova NRO ou alteração de shaderpack é necessária. Preserve saves e arquivos anteriores; copie somente os três TOMLs para perfis/ com o jogo fechado. Se houver quedas ou crash, experimente Equilibrio ou Performance, mantenha os arquivos originais e envie logs. Não altere anim_every/script_every/physics_max_step para aumentar FPS.

## Uso e limites

- Coloque arquivos .toml na pasta perfis/ ao lado de GTA-V-Port.nro. Default integrado = Equilibrio incorporado à NRO EXT1; para usar exatamente o perfil oficial distribuído, selecione Equilibrio.toml (o fallback incorporado não foi recompilado). O seletor aplica o Default e depois as substituições do perfil válido. Reinicie após editar.
- O seletor sobrescreve user_language e gtav_native_review_toml_only; log_file e gtav_native_spirv_dir são ajustados pelo caminho real da NRO. O arquivo shaders.pack fica na raiz ao lado da NRO, pois o runtime acrescenta .pack ao caminho de shaders.
- switch_code_blocks é uma exceção: o construtor antecipado lê TOMLs na raiz, não os perfis selecionados depois. Sem um arquivo de raiz com a chave, usa hot. Não precisa criar um TOML na raiz para os perfis oficiais.
- gtav_story_loading_min_seconds = 10.0: mínimo de 10 segundos nos caminhos de transição implementados. 0 desativa o atraso; faixa 0–120 segundos. Não é garantia para todos os caminhos do jogo.
- gtav_native_fps = false: HUD começa oculto nos perfis oficiais; Plus+Minus alterna. A telemetria não é o HUD.
- gtav_native_arena_growth_pct e gtav_native_arena_initial_mb são parâmetros legados preservados para compatibilidade; a arena segmentada no Switch não usa essas sugestões de crescimento contíguo.
- gtav_native_low_memory_mb: no Switch a proteção entra no piso configurado + 300 MiB, sai em piso + 500 MiB com espaço não comprometido suficiente, e pode entrar por emergência. Não é garantia de memória livre nem de ausência de crash.
- gtav_anim_every, gtav_script_every e gtav_physics_max_step afetam a simulação, animações ou scripts, não somente FPS. Manter 1/1/0 para comportamento original.
- gtav_native_render_scale: escala da cena; Performance 0.35, Equilibrio 0.55 e Qualidade 0.70. FSR não equivale a resolução nativa; valores abaixo de 0.5 são experimentais. Qualidade exige mais memória e pode travar.
- gtav_native_skip_resolves, gtav_render_skip e opções de pular depth/clear/desenhos podem mudar a imagem. Não usá-las para mascarar erros.
- Opções experimentais e condicionais não são garantias de desempenho nem se aplicam necessariamente a todos os backends. Alterar uma opção por vez, guardar o perfil original e comparar a mesma cena.
- Idiomas do seletor (IDs): 9 Português Brasil, 1 Inglês, 2 Japonês, 3 Alemão, 4 Francês, 5 Espanhol, 6 Italiano, 7 Coreano, 8 Chinês tradicional, 10 Chinês simplificado, 11 Polonês, 12 Russo. A disponibilidade do conteúdo depende dos dados do jogo.
- Os valores aqui documentados não são medições de FPS. Os três perfis desta distribuição ainda requerem teste físico comparável.

## Referência completa

P = Performance; E = Equilibrio; Q = Qualidade. As descrições e locais de declaração são a referência técnica original. Declarações alternativas de compilação são preservadas quando existem. Caminhos de código são relativos ao workspace fonte.

### Audio

#### `audio_output_gain_db`

**P:** `9.0` · **E:** `9.0` · **Q:** `9.0`

- Output gain in dB Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `sdk/src/audio/sdl/sdl_audio_driver.cpp:53`.

- Output gain in dB; above 0 the peaks over 0.7 are folded softly under 1.0 instead of clipped Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `sdk/src/audio/switch/switch_audio_system.cpp:31`.

#### `audio_xma_diag`

**P:** `false` · **E:** `false` · **Q:** `false`

- Stuck-voice diagnostics, measurement only (nothing decoded changes): logs a context that writes the same non-silent 256-byte block many times in a row, a context that is still kicked but has produced nothing for a second, and loops whose start and end are the same frame; counts them in the 10 s report ('XMA:' on the audio line). Hashes each block written (about 165 contexts/s, a few blocks each) Tipo: `BOOL`; default declarado: `true`. Fonte: `sdk/src/audio/xma_context.cpp:61`.

#### `xma_direct_decode`

**P:** `true` · **E:** `true` · **Q:** `true`

- Decode each XMA frame with the codec's decode callback instead of avcodec_send_packet / avcodec_receive_frame: same samples, without the per-frame packet reference, bitstream filter and skip-samples side data allocations Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/audio/xma_context.cpp:325`.

#### `xma_flush_streams`

**P:** `true` · **E:** `true` · **Q:** `true`

- Experiment: a new XMA stream flushes the decoder instead of reopening it (rebuilding its tables); more audio bursts in tests Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/audio/xma_context.cpp:317`.

#### `xma_frame_cache_mb`

**P:** `128` · **E:** `128` · **Q:** `128`

- XMA frame cache: memory for the decoded frames Tipo: `INT32`; default declarado: `24`. Fonte: `sdk/src/audio/xma_context.cpp:358`.

### Filesystem

#### `masseffect_io_ranges_entries`

**P:** `2048` · **E:** `2048` · **Q:** `2048`

- Maximum exact range cache entries (16-8192), bounds metadata for small reads. Tipo: `INT32`; default declarado: `2048`. Fonte: `sdk/src/filesystem/devices/host_path_file.cpp:191`.

#### `masseffect_io_ranges_max_mb`

**P:** `4` · **E:** `4` · **Q:** `4`

- No entry of the range cache exceeds this many MB. Tipo: `INT32`; default declarado: `12`. Fonte: `sdk/src/filesystem/devices/host_path_file.cpp:193`.

#### `masseffect_io_ranges_mb`

**P:** `0` · **E:** `0` · **Q:** `0`

- Cache of reads by exact range, total cap in MB (0 = off). 64 = the measured footprint of a session (56.6 MB) without evictions; more buys nothing. Tipo: `INT32`; default declarado: `64`. Fonte: `sdk/src/filesystem/devices/host_path_file.cpp:177`.

#### `masseffect_io_ranges_min_kb`

**P:** `16` · **E:** `16` · **Q:** `16`

- Only reads of this many KB or more are cached. 256 = the point where the simulation stops gaining (with 128 evictions go up and hits go down). Tipo: `INT32`; default declarado: `256`. Fonte: `sdk/src/filesystem/devices/host_path_file.cpp:182`.

### GPU

#### `gpu_plugin`

**P:** `"xenos"` · **E:** `"xenos"` · **Q:** `"xenos"`

- GPU emulation plugin to load at startup (e.g. 'xenos'); empty disables GPU emulation Tipo: `STRING`; default declarado: `""`. Fonte: `sdk/src/ui/rex_app.cpp:71`.

#### `gpu_skip_rendering`

**P:** `true` · **E:** `true` · **Q:** `true`

- The title draws the frames with its own renderer (the only mode of a build without a host backend) Tipo: `BOOL`; default declarado: `true`. Fonte: `sdk/src/graphics/null_graphics_system.cpp:26`.

- Execute PM4 without rendering (a title-side renderer draws the frames) Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/graphics/d3d12/command_processor.cpp:47`.

- Execute PM4 without rendering (a title-side renderer draws the frames) Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/graphics/vulkan/command_processor.cpp:80`.

#### `gpu_skip_rendering_lag_ms`

**P:** `4` · **E:** `4` · **Q:** `4`

- Command processor latency behind the CPU's kicks (title-side renderer) Tipo: `INT32`; default declarado: `0`. Fonte: `sdk/src/graphics/command_processor.cpp:176`.

#### `vsync`

**P:** `false` · **E:** `false` · **Q:** `false`

- Enable vertical sync Tipo: `BOOL`; default declarado: `true`. Fonte: `sdk/src/graphics/command_processor.cpp:48`.

### GTAV

#### `gtav_ambient_events`

**P:** `true` · **E:** `true` · **Q:** `true`

- Ambient ped event reactions and shocking events Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:182`.

#### `gtav_ambient_services`

**P:** `true` · **E:** `true` · **Q:** `true`

- Random trains, boats, garbage trucks, cops, low priority parked cars, fire, ambulance, gangs, army Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:175`.

#### `gtav_ambient_traffic`

**P:** `false` · **E:** `false` · **Q:** `true`

- With gtav_ambient_services: random trains, boats, garbage trucks and low priority parked cars Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:177`.

#### `gtav_anim_every`

**P:** `1` · **E:** `1` · **Q:** `1`

- Animate peds and objects other than the player every Nth frame, with an N-frame step (1 = game) Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/game_cuts.cpp:25`.

#### `gtav_audio_batch_kicks`

**P:** `true` · **E:** `true` · **Q:** `true`

- Wake the XMA decoder thread once after the mixer has generated all sources instead of on every kick (audio_xma_in_worker 1 or 2) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/audio_cuts.cpp:53`.

#### `gtav_audio_compact_channels`

**P:** `true` · **E:** `true` · **Q:** `true`

- Mix a voice into a 6-channel submix only on the channels it has gain on (4, 2 or 1 of them, same samples): the speakers it is silent on are moved behind the ones it plays on for that call Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/audio_cuts.cpp:50`.

#### `gtav_audio_controller_ms`

**P:** `100` · **E:** `50` · **Q:** `50`

- Minimum time between two updates of the audio controller thread (sounds, categories, voice requests); 0 = the game's own period Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/audio_cuts.cpp:40`.

#### `gtav_audio_diag`

**P:** `false` · **E:** `false` · **Q:** `false`

- Log how often the game's audio mixer runs Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/audio_diag.cpp:9`.

#### `gtav_audio_float_filters`

**P:** `true` · **E:** `true` · **Q:** `true`

- With gtav_audio_native_filters, run the biquads in single precision with the guest's operation order instead of emulating each single-precision rounding in double Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/audio_dsp.cpp:15`.

#### `gtav_audio_kill_reverb_buses`

**P:** `true` · **E:** `true` · **Q:** `true`

- Do not feed, process or return the reverb and delay buses Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/audio_cuts.cpp:33`.

#### `gtav_audio_max_wave_players`

**P:** `8` · **E:** `16` · **Q:** `16`

- Only this many of the loudest audible wave players (XMA) of a mixer frame are decoded and mixed; quieter ones are treated as silent and their XMA is parsed without decoding; 0 = all Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/audio_cuts.cpp:47`.

#### `gtav_audio_native_filters`

**P:** `true` · **E:** `true` · **Q:** `true`

- Run the audio biquads (sub_83210BD0 scalar path, cascaded sub_8320CF78) as native code with the recompiled code's arithmetic (same samples) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/audio_dsp.cpp:12`.

#### `gtav_audio_quiet_loop_every`

**P:** `16` · **E:** `8` · **Q:** `8`

- A wave player kept quiet by gtav_audio_quiet_xma whose XMA loops forever runs only once in this many mixer frames (its output stays silent, its loop position advances slower); 0 = every frame Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/audio_cuts.cpp:37`.

#### `gtav_audio_quiet_xma`

**P:** `8` · **E:** `32` · **Q:** `32`

- A wave player whose voices have had zero gain for this many mixer frames (5.3 ms each) has its XMA parsed but not decoded (silence, the stream keeps its position); 0 = always decode Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/audio_cuts.cpp:34`.

#### `gtav_audio_reverb`

**P:** `false` · **E:** `false` · **Q:** `false`

- Run the game's reverb effect (off: its send buffers are silenced) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/audio_diag.cpp:10`.

#### `gtav_audio_silence_db`

**P:** `-40.0` · **E:** `-48.0` · **Q:** `-48.0`

- Sources whose loudest voice route gain is below this level in dB (e.g. -48) are treated as silent: not generated or mixed, their XMA parsed without decoding; 6 dB lower to stay audible; 0 = only zero gains Tipo: `DOUBLE`; default declarado: `0`. Fonte: `gtav/src/audio_cuts.cpp:43`.

#### `gtav_audio_unsync_at_30`

**P:** `true` · **E:** `true` · **Q:** `true`

- At gtav_fps_limit 30: pace frames with this limiter instead of the game's own, and stop the audio update waiting for the next 16 ms audio frame (frames otherwise take 32 or 48 ms) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/frame_limit.cpp:47`.

#### `gtav_bench_script`

**P:** `""` · **E:** `""` · **Q:** `""`

- Bench script (needs gtav_debug_commands): lines '[seconds after the player appears] command' run like native_cmd, plus wait <s>, settle <max s>, mark <name>, sweep <rounds>, quit; the A/B sweep then runs only on sweep Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/pc_controls.cpp:187`.

#### `gtav_debug_commands`

**P:** `false` · **E:** `false` · **Q:** `false`

- Test hook: <exe>/logs/native_cmd is run on the script thread once per second ('kill' = SET_ENTITY_HEALTH(player, 0)) and deleted Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/pc_controls.cpp:184`.

#### `gtav_decals`

**P:** `false` · **E:** `true` · **Q:** `true`

- Decal rendering Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:174`.

#### `gtav_deko3d_break_dual_issue`

**P:** `true` · **E:** `true` · **Q:** `true`

- deko3d: loaded shaders issue one instruction at a time (uam's dual-issue pairs made the sky dome flicker); applies to shaders loaded after it changes Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/renderer.cpp:165`.

#### `gtav_deko3d_depth_compression`

**P:** `false` · **E:** `false` · **Q:** `false`

- deko3d: compressed depth targets, decompressed before they are sampled (read when the device is made) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:199`.

#### `gtav_deko3d_lean_barriers`

**P:** `false` · **E:** `false` · **Q:** `false`

- deko3d (live): a transition into a written layout keeps the texture cache Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/renderer.cpp:179`.

#### `gtav_deko3d_merge_barriers`

**P:** `false` · **E:** `false` · **Q:** `false`

- deko3d (live): barriers with no GPU work between them become one Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/renderer.cpp:177`.

#### `gtav_deko3d_precise_depth_resolve`

**P:** `true` · **E:** `true` · **Q:** `true`

- Switch: with depth compression, decompress only written depth surfaces; startup setting. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:195`.

#### `gtav_deko3d_safe_color_rebind`

**P:** `false` · **E:** `false` · **Q:** `false`

- Revision 2 candidate: skip identical color-only target rebinds with no pending barrier. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:185`.

#### `gtav_deko3d_same_targets_kept`

**P:** `false` · **E:** `false` · **Q:** `false`

- deko3d (live): binding the framebuffer that is bound already does nothing Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:187`.

#### `gtav_deko3d_tiled_cache`

**P:** `false` · **E:** `false` · **Q:** `false`

- Switch experimental Maxwell tiled cache; startup setting. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:197`.

#### `gtav_deko3d_tracked_image_invalidate`

**P:** `false` · **E:** `false` · **Q:** `false`

- Experimental startup: tracked image cache invalidation; physical A/B required. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:189`.

#### `gtav_deko3d_tracked_read_wait`

**P:** `false` · **E:** `false` · **Q:** `false`

- Experimental startup: tracked read waits; requires tracked image invalidation. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:193`.

#### `gtav_deko3d_tracked_target_wait`

**P:** `false` · **E:** `false` · **Q:** `false`

- Experimental startup: tracked attachment waits; requires lean barriers. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:191`.

#### `gtav_deko3d_zcull`

**P:** `false` · **E:** `false` · **Q:** `false`

- deko3d: hierarchical depth culling in the queue (read when the device is made) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:201`.

#### `gtav_density`

**P:** `0.05` · **E:** `0.3` · **Q:** `0.45`

- Ped and vehicle density multiplier applied every frame (1 = game) Tipo: `DOUBLE`; default declarado: `1.0`. Fonte: `gtav/src/pc_controls.cpp:159`.

#### `gtav_diag_auto`

**P:** `false` · **E:** `false` · **Q:** `false`

- Bounded automatic diagnostic capture Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/renderer.cpp:79`.

- Bounded automatic diagnostic capture Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:81`.

#### `gtav_diag_auto_draws`

**P:** `16` · **E:** `16` · **Q:** `16`

- Automatic capture draw budget, 1..256 Tipo: `INT32`; default declarado: `16`. Fonte: `gtav/src/native/renderer.cpp:88`.

#### `gtav_diag_capture_draws`

**P:** `96` · **E:** `96` · **Q:** `96`

- Maximum draw metadata entries in the selected frame (1-2048) Tipo: `INT32`; default declarado: `1024`. Fonte: `gtav/src/native/renderer.cpp:85`.

#### `gtav_diag_capture_frame`

**P:** `0` · **E:** `0` · **Q:** `0`

- Capture metadata of one selected guest frame to CAPTURE.log (0 disables) Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/renderer.cpp:84`.

#### `gtav_diag_manual_draws`

**P:** `0` · **E:** `0` · **Q:** `0`

- Manual capture draw budget, 0=all recorded draws Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/renderer.cpp:87`.

#### `gtav_diag_manual_fetch_slots`

**P:** `32` · **E:** `32` · **Q:** `32`

- Manual fetch slots per draw, 0..32 Tipo: `INT32`; default declarado: `32`. Fonte: `gtav/src/native/renderer.cpp:90`.

#### `gtav_diag_manual_file_mb`

**P:** `8` · **E:** `8` · **Q:** `8`

- Manual metadata snapshot and file byte budget in MiB (1..8). Tipo: `INT32`; default declarado: `64`. Fonte: `gtav/src/native/renderer.cpp:86`.

#### `gtav_diag_manual_interval_ms`

**P:** `5000` · **E:** `5000` · **Q:** `5000`

- Minimum interval between full manual diagnostic captures (1000-30000 ms) Tipo: `INT32`; default declarado: `5000`. Fonte: `gtav/src/native/renderer.cpp:83`.

#### `gtav_diag_manual_resolves`

**P:** `0` · **E:** `0` · **Q:** `0`

- Manual resolve budget, 0=all Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/renderer.cpp:89`.

#### `gtav_diag_pass_sample_frames`

**P:** `0` · **E:** `0` · **Q:** `0`

- Sample GPU pass timestamps every N frames (0 disables sampled mode). Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/backend.cpp:416`.

#### `gtav_diag_trace_draws`

**P:** `0` · **E:** `0` · **Q:** `0`

- Manual binding trace limit (0..1024). Tipo: `INT32`; default declarado: `128`. Fonte: `gtav/src/native/backend.cpp:323`.

#### `gtav_diag_trace_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

- Restart: shader hashes selected for manual capture binding trace. Tipo: `STRING`; default declarado: `"D1A3920B7F80DF06,C19A664D2429BFEF,DC3BCCEBDEE92C6F,A5F6332962DD5894,577EF67475FBC62D"`. Fonte: `gtav/src/native/backend.cpp:321`.

#### `gtav_distant_cars`

**P:** `false` · **E:** `false` · **Q:** `true`

- Distant cars and their lights Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:169`.

#### `gtav_fps_limit`

**P:** `30` · **E:** `30` · **Q:** `30`

- Frame-rate limit: 30 = the game's own limiter, 0 = uncapped, other = that rate Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/frame_limit.cpp:31`.

#### `gtav_frame_limit_strict`

**P:** `false` · **E:** `false` · **Q:** `false`

- Opt-in host pacing with no short catch-up intervals after late frames Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/frame_limit.cpp:33`.

#### `gtav_grass`

**P:** `false` · **E:** `true` · **Q:** `true`

- Procedural grass Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:173`.

#### `gtav_light_shadow_draws`

**P:** `false` · **E:** `true` · **Q:** `true`

- Draw objects into the local light shadow maps (off: the maps are still cleared, lights unshadowed) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/render_cuts.cpp:39`.

#### `gtav_light_shadow_every`

**P:** `0` · **E:** `1` · **Q:** `1`

- Render a local light's shadow map at most every Nth frame, the lights in turn (1 = game, 0 = never) Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/render_cuts.cpp:36`.

#### `gtav_light_shadows`

**P:** `false` · **E:** `true` · **Q:** `true`

- Shadows from local lights Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:167`.

#### `gtav_lod_scale`

**P:** `0.35` · **E:** `0.65` · **Q:** `0.9`

- LOD distance scale applied every frame (0 = game) Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/pc_controls.cpp:164`.

#### `gtav_native`

**P:** `"on"` · **E:** `"on"` · **Q:** `"on"`

- Native renderer: off | shadow | on Tipo: `STRING`; default declarado: `"off"`. Fonte: `gtav/src/native/renderer.cpp:77`.

#### `gtav_native_ab_sweep`

**P:** `""` · **E:** `""` · **Q:** `""`

- Native renderer benchmark: name=a|b;other=c|d;... runs each as gtav_native_ab for gtav_native_ab_sweep_seconds, logs one SWEEP line per setting, restores it, then the next (wraps) Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/renderer.cpp:132`.

#### `gtav_native_ab_sweep_seconds`

**P:** `8` · **E:** `8` · **Q:** `8`

- Native renderer: seconds each gtav_native_ab_sweep setting is flipped Tipo: `INT32`; default declarado: `12`. Fonte: `gtav/src/native/renderer.cpp:142`.

#### `gtav_native_arena_growth_pct`

**P:** `25` · **E:** `25` · **Q:** `25`

- Restart: legacy contiguous arena growth percent; retained for TOML compatibility (Switch uses segments); 0..50 Tipo: `INT32`; default declarado: `25`. Fonte: `gtav/src/native/capture.cpp:75`.

#### `gtav_native_arena_initial_mb`

**P:** `4` · **E:** `4` · **Q:** `4`

- Restart: legacy contiguous initial arena hint, MiB; retained for TOML compatibility (Switch uses segments); 1..32 Tipo: `INT32`; default declarado: `4`. Fonte: `gtav/src/native/capture.cpp:76`.

#### `gtav_native_arena_spare_budget_mb`

**P:** `32` · **E:** `48` · **Q:** `48`

- Restart: idle arena budget per spare pool, MiB; 0..256 Tipo: `INT32`; default declarado: `64`. Fonte: `gtav/src/native/capture.cpp:77`.

#### `gtav_native_buffer_budget_mb`

**P:** `192` · **E:** `192` · **Q:** `192`

- Cached vertex/index buffer budget: buffers idle for 2 s are released above it (0: no limit) Tipo: `INT32`; default declarado: `GTAV_BUFFER_BUDGET_DEFAULT`. Fonte: `gtav/src/native/backend.cpp:244`.

#### `gtav_native_check_draw_data`

**P:** `false` · **E:** `false` · **Q:** `false`

- Hash every draw's vertex and index data at capture and again at record time, and log how many draws the game rewrote in between (diagnostic; costs ~40% of both threads) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/capture.cpp:129`.

#### `gtav_native_coherent_target_scale`

**P:** `false` · **E:** `false` · **Q:** `false`

- Switch: use one physical scale for every color/depth attachment at a pitch; preserve 320/640 EDRAM aliases; restart required. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:328`.

#### `gtav_native_cube_every`

**P:** `45` · **E:** `10` · **Q:** `4`

- Native renderer: the game redraws its reflection cube map (six multisampled faces) every frame. N > 1 redraws it every Nth frame and passes over its draws, clears and resolves on the others: reflections on cars and windows then move at 1/N of the frame rate (live) Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/native/backend.cpp:402`.

#### `gtav_native_depth_zcull`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer: depth targets without transfer-destination usage, cleared in a render pass when created, so NVK gives them a ZCULL plane (hidden pixels rejected before shading); read when a depth target is created Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:361`.

#### `gtav_native_draw_clears`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer: colour clears as draws instead of vkCmdClearAttachments (MoltenVK restarts the Metal render pass for a clear at its start) Tipo: `BOOL`; default declarado: `GTAV_DRAW_CLEARS_DEFAULT`. Fonte: `gtav/src/native/backend.cpp:425`.

#### `gtav_native_draw_error_log_limit`

**P:** `8` · **E:** `8` · **Q:** `8`

- Maximum detailed messages per draw failure site per process (0..64). Tipo: `INT32`; default declarado: `8`. Fonte: `gtav/src/native/backend.cpp:326`.

#### `gtav_native_early_depth_tests`

**P:** `0` · **E:** `0` · **Q:** `0`

- Native renderer: depth/stencil tests before the pixel shader (same images, hidden pixels are not shaded): 1 = draws whose pixel shader can kill pixels and that write neither depth nor stencil, 2 = also every draw whose pixel shader cannot kill (no texkill, alpha test or alpha-to-mask) Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/backend.cpp:369`.

#### `gtav_native_exact_cache`

**P:** `false` · **E:** `false` · **Q:** `false`

- Check cached vertex/index buffers and textures with a full content hash every frame (no sampled-hash shortcut for large ones) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:154`.

#### `gtav_native_exact_rgba_resolve_copy`

**P:** `false` · **E:** `false` · **Q:** `false`

- Switch: use native copy for exact whole RGBA8 single-sample resolves. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:444`.

#### `gtav_native_fence_copy`

**P:** `true` · **E:** `true` · **Q:** `true`

- Copy a draw's vertex and index data when the GPU fence after it is reached before the frame was recorded (the game may reuse that memory from then on) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/capture.cpp:118`.

#### `gtav_native_fence_release`

**P:** `false` · **E:** `false` · **Q:** `false`

- The game sees a GPU fence only once the renderer recorded every draw issued before it (no copies and no command processor waits); draw data is copied only when the game blocks on a fence of the frame it is still building Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/capture.cpp:121`.

#### `gtav_native_fence_wait`

**P:** `true` · **E:** `true` · **Q:** `true`

- The command processor waits at a GPU fence until the renderer recorded the draws before it (textures too) when their frame is complete, instead of copying their vertex data Tipo: `BOOL`; default declarado: `GTAV_FENCE_WAIT_DEFAULT`. Fonte: `gtav/src/native/capture.cpp:102`.

#### `gtav_native_fps`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer: on-screen frames-per-second counter Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:153`.

#### `gtav_native_fps_counter_mode`

**P:** `1` · **E:** `1` · **Q:** `1`

- On-screen FPS: 0 queued (legacy), 1 fresh front resolves, 2 fresh without detected lost resources. Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/renderer.cpp:154`.

#### `gtav_native_fsr`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer (live): upscale the scene rendered below full size (--gtav_native_render_scale under 1) with FSR 1 (EASU, then RCAS); a frame still reduced at the present is upscaled whole Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:342`.

#### `gtav_native_fsr_bilinear`

**P:** `true` · **E:** `false` · **Q:** `false`

- Native renderer (live), with --gtav_native_fsr: upscale with a bilinear filter instead of EASU (one texture fetch a pixel: cheaper, softer); RCAS still follows unless the sharpness is negative Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:355`.

#### `gtav_native_fsr_full_size_ui`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer (live), with --gtav_native_fsr: only the 3D scene draw list renders reduced. The frame is upscaled after it, so HUD, text, menus and fades draw at full size, and frames without a scene (loading screens, pause menu) render at full size throughout; off: every frame is drawn reduced and upscaled whole Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:345`.

#### `gtav_native_fsr_rcas_safe`

**P:** `false` · **E:** `false` · **Q:** `false`

- Experimental RCAS with bounded texture loads and defined zero denominators. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:353`.

#### `gtav_native_fsr_rgb_easu`

**P:** `false` · **E:** `false` · **Q:** `false`

- Switch experimental EASU: same twelve RGB taps with direct center sampling rather than per-channel gather. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:438`.

#### `gtav_native_fsr_sharpness`

**P:** `-1.0` · **E:** `0.35` · **Q:** `0.35`

- Native renderer (live): --gtav_native_fsr sharpening (RCAS) in stops of reduction, 0 = sharpest, 2 = soft; negative skips RCAS (EASU only, cheaper) Tipo: `DOUBLE`; default declarado: `0.25`. Fonte: `gtav/src/native/backend.cpp:350`.

#### `gtav_native_full_constant_upload`

**P:** `true` · **E:** `true` · **Q:** `true`

- Restart: allocate complete aligned constant banks; unread registers zeroed, selected guest registers preserved. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:324`.

#### `gtav_native_graphics_read_wait`

**P:** `false` · **E:** `false` · **Q:** `false`

- Switch: render-written textures becoming shader inputs use a graphics wait, not a transfer-engine drain. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:436`.

#### `gtav_native_hold_lost_frames`

**P:** `true` · **E:** `true` · **Q:** `true`

- Show the previous frame again instead of a frame that lost draws to pipelines still compiling Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:494`.

#### `gtav_native_idle_target_frames`

**P:** `900` · **E:** `900` · **Q:** `900`

- Native renderer: render targets not drawn, cleared or resolved for this many frames are released (recreated empty when the game uses them again), and so are resolve copies of guest memory the CPU has rewritten since (0: both kept for good) Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/backend.cpp:410`.

#### `gtav_native_indirect_input_contract`

**P:** `true` · **E:** `true` · **Q:** `true`

- Restart: separate conventional vertex attributes from raw indirect inputs using packed shader metadata. Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:307`.

#### `gtav_native_indirect_legacy_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

- Restart: all or selected vertex shader hashes use the original conservative stream selection, retaining bounds. Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/backend.cpp:309`.

#### `gtav_native_indirect_raw_metadata`

**P:** `true` · **E:** `true` · **Q:** `true`

- Restart: honor explicit gtav_raw masks in packed vertex modules; absent metadata retains all raw records. Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:311`.

#### `gtav_native_keep_targets`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer: draws into some of the bound pass's attachments (fewer colour targets, or no depth) keep the pass and leave the others unwritten, instead of starting a pass with the smaller set (live) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:406`.

#### `gtav_native_lazy_shaders`

**P:** `true` · **E:** `true` · **Q:** `true`

- Read and create a shader that is not in memory yet on a worker thread (its draws are skipped until it is ready) instead of stalling the frame Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:508`.

#### `gtav_native_light_fill_reuse`

**P:** `true` · **E:** `false` · **Q:** `false`

- Native renderer, with --gtav_light_shadow_draws=false: a local light shadow face that is only its fill quad and a resolve into a texture that already holds that fill keeps the texture (no copy; the quad itself is skipped too when it writes neither depth nor stencil) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:398`.

#### `gtav_native_local_map_divisor`

**P:** `4` · **E:** `1` · **Q:** `1`

- Optional sampled local shadow map resolution divisor (1/2/4; original resolve preserved). Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/native/backend.cpp:338`.

#### `gtav_native_log_alpha_states`

**P:** `false` · **E:** `false` · **Q:** `false`

- Log first 128 distinct alpha states to identify affected shaders. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:365`.

#### `gtav_native_low_memory_mb`

**P:** `800` · **E:** `800` · **Q:** `1000`

- iOS: below this much memory left before the OS kills the app, the texture and buffer caches shrink to half their budgets and release what was idle for 0.5 s (0: off) Tipo: `INT32`; default declarado: `GTAV_LOW_MEMORY_DEFAULT`. Fonte: `gtav/src/native/backend.cpp:246`.

#### `gtav_native_msaa_2x`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer: 2x multisampled guest surfaces are multisampled on the host (off: one sample a pixel; read at start) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:334`.

#### `gtav_native_new_texture_ms`

**P:** `2.5` · **E:** `3.0` · **Q:** `4.0`

- A frame creates new guest textures for this long; the draws of the ones left over are skipped until a later frame creates them (0: no limit) Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/native/backend.cpp:501`.

#### `gtav_native_pass_gpu_times`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer diagnostic: GPU timestamps between render passes, logged every 300 frames as ms per frame by kind of pass Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:418`.

#### `gtav_native_pipeline_cache_save_s`

**P:** `180` · **E:** `180` · **Q:** `180`

- Native renderer: at most one pipeline cache save in this many seconds while new pipelines appear (each save copies the whole cache in memory) Tipo: `INT32`; default declarado: `20`. Fonte: `gtav/src/native/renderer.cpp:96`.

#### `gtav_native_pipeline_wait_ms`

**P:** `2.0` · **E:** `4.0` · **Q:** `8.0`

- Background pipeline compiles: a frame waits up to this long in total for its draws' pipelines before skipping them (0: never wait) Tipo: `DOUBLE`; default declarado: `GTAV_PIPELINE_WAIT_DEFAULT`. Fonte: `gtav/src/native/backend.cpp:206`.

#### `gtav_native_preload_all_shaders`

**P:** `false` · **E:** `false` · **Q:** `false`

- Read every SPIR-V file at start and create its shader module ahead of use (the modules stay in memory); off: only the shaders of the pipelines from earlier runs (shader_cache/pipelines.bin), the others are read when first drawn Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:497`.

#### `gtav_native_preserve_depth_growth`

**P:** `true` · **E:** `true` · **Q:** `true`

- Preserve growable depth targets; disables no-copy depth allocation. Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:367`.

#### `gtav_native_raster_scale_160`

**P:** `0.0` · **E:** `0.0` · **Q:** `0.0`

- Switch experimental: shared single-sample pitch-160 raster group scale (0 inherits, 0.35..1.0); restart required. Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/native/backend.cpp:330`.

#### `gtav_native_raster_scale_560`

**P:** `0.0` · **E:** `0.0` · **Q:** `0.0`

- Switch experimental: shared single-sample pitch-560 raster group scale (0 inherits, 0.35..1.0); restart required. Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/native/backend.cpp:332`.

#### `gtav_native_rect_gs`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer: expand rect lists with a geometry shader (else on the CPU) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:253`.

- Native renderer: expand rect lists with a geometry shader (else on the CPU) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:255`.

#### `gtav_native_reflection_map_divisor`

**P:** `4` · **E:** `1` · **Q:** `1`

- Optional sampled reflection map resolution divisor (1/2/4; original resolve preserved). Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/native/backend.cpp:339`.

#### `gtav_native_render_scale`

**P:** `0.35` · **E:** `0.55` · **Q:** `0.7`

- Native renderer: render the full-width (1280) targets at this fraction of their size (0.35-2: below 0.5 experimental; above 1 renders above Xbox 720p; read at start) Tipo: `DOUBLE`; default declarado: `GTAV_RENDER_SCALE_DEFAULT`. Fonte: `gtav/src/native/backend.cpp:295`.

#### `gtav_native_render_scale_depth_pitch`

**P:** `0` · **E:** `0` · **Q:** `0`

- Native renderer: single-sampled depth targets of exactly this pitch take --gtav_native_render_scale too (560 with --gtav_native_render_scale_pitch 560: the reflection passes; 0: only the full-width depth; read at start) Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/backend.cpp:303`.

#### `gtav_native_render_scale_pitch`

**P:** `1280` · **E:** `1280` · **Q:** `1280`

- Native renderer: single-sampled colour targets at least this many pixels wide take --gtav_native_render_scale too (640: the half-width effect targets, ambient occlusion and the half-size scene copies; depth below 1280, the sun cascades among it, stays full size; read at start) Tipo: `INT32`; default declarado: `1280`. Fonte: `gtav/src/native/backend.cpp:298`.

#### `gtav_native_resolve_src_barrier`

**P:** `2` · **E:** `2` · **Q:** `2`

- Native renderer: a colour resolve first ends its source's render pass and makes the source SHADER_READ, before anything else of the resolve (0: off, 1: full-width sources only, 2: every colour resolve; live) Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/backend.cpp:456`.

#### `gtav_native_review_toml_only`

**P:** `true` · **E:** `true` · **Q:** `true`

- Controlled review: use TOML at startup, save menu edits to a separate review INI. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/menu.cpp:33`.

#### `gtav_native_shader_compat_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

- Restart: all or selected shader hashes; disable optional shader simplifications and early tests for affected draws. Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/backend.cpp:315`.

#### `gtav_native_shader_full_input_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

- Restart: all or a list of 16-digit shader hashes; capture every guest float constant and texture fetch slot for selected replacement shaders. Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/capture.cpp:80`.

#### `gtav_native_shader_opt_blend_skip`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer (live): alpha-blended pixels with alpha 0 or less, which leave an 8-bit target unchanged, are discarded before the blend Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:392`.

#### `gtav_native_shader_opt_color_mask`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer (live): pixel shaders write 0 to colour channels that no target writes and no blend, alpha test or alpha to mask reads Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:389`.

#### `gtav_native_shader_opt_kill_skip`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer (live): pixel shaders skip the rest of their work in 2x2 quads that their first kill discards entirely Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:386`.

#### `gtav_native_shader_opt_moves`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer (live): Xenos moves (max/min of a value with itself) as plain copies Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:377`.

#### `gtav_native_shader_opt_texcoord32`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer (live): vertex shaders test the swapped-texcoord mask with 32-bit integers Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:379`.

#### `gtav_native_shader_opt_texsize`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer (live): 1D/2D texture sizes from the shared constants instead of size queries Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:381`.

#### `gtav_native_shader_opt_ubo`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer (live): translated shaders read their constants from dynamic uniform buffers (set 4) instead of buffer device address loads Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:374`.

#### `gtav_native_shader_opt_vs_outputs`

**P:** `false` · **E:** `false` · **Q:** `false`

- Zero the vertex shader outputs the pixel shader of the pipeline does not read (all of them without a pixel shader), so the driver drops the vertex work that only fed them Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:602`.

#### `gtav_native_shader_overlay`

**P:** `""` · **E:** `""` · **Q:** `""`

- Switch startup: optional GDKP shader replacement pack, strict subset of the base pack. Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/backend.cpp:340`.

#### `gtav_native_skip_alu_packets`

**P:** `false` · **E:** `false` · **Q:** `false`

- With --gtav_native=on and --gpu_skip_rendering: the D3D runtime does not write ALU constant packets into the command buffer (only the emulated GPU read them; the native renderer takes constants from the device shadow) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/d3d_hooks.cpp:30`.

#### `gtav_native_skip_depth_restore`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer: skip GTA V's depth restore strips (EDRAM aliasing trick; native depth targets keep their contents) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:265`.

#### `gtav_native_skip_depth_restore_strips`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer: skip every draw of the depth restore vertex shader, whatever its pixel shader (TU27 draws the strips with pixel shader 7AFFD9F0F46AECFC and a null one, which the check above misses: 24 render passes a frame) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:268`.

#### `gtav_native_skip_resolves`

**P:** `0` · **E:** `0` · **Q:** `0`

- Native renderer (benchmark only, wrong images): skip colour resolve copies of at least N texels Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/backend.cpp:442`.

#### `gtav_native_skip_silent_draws`

**P:** `false` · **E:** `false` · **Q:** `false`

- Native renderer: skip draws that write no colour, depth, stencil or memory outside occlusion queries Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:395`.

#### `gtav_native_skip_state_packets`

**P:** `0` · **E:** `0` · **Q:** `0`

- With --gtav_native=on and --gpu_skip_rendering: packets the D3D runtime does not write into the command buffer (only the emulated GPU read them; the native renderer takes state from the device shadow), a bit mask: 1 render state registers from 0x2000 up, 2 fetch constants, 4 shader state Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/d3d_hooks.cpp:37`.

#### `gtav_native_slot_init_fast`

**P:** `true` · **E:** `true` · **Q:** `true`

- Revision 2: bulk-initialize texture slot defaults then visit sampled slots only. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:414`.

#### `gtav_native_small_bc4_decode`

**P:** `true` · **E:** `true` · **Q:** `true`

- Switch: decode small single-level DXT5A masks to R8 instead of uploading BC4 blocks. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/textures.cpp:24`.

#### `gtav_native_spirv_dir`

**P:** `"sdmc:/switch/GTA-V-Port/shaders"` · **E:** `"sdmc:/switch/GTA-V-Port/shaders"` · **Q:** `"sdmc:/switch/GTA-V-Port/shaders"`

- Directory of precompiled shaders (<vs|ps>_<hash>.spv); default derive/native/census1/spirv Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/renderer.cpp:203`.

#### `gtav_native_stats`

**P:** `false` · **E:** `false` · **Q:** `false`

- Log per-second frame time and D3D call counts Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/stats.cpp:22`.

#### `gtav_native_store_cards`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer: track guest writes with the store cards of the generated code (a byte per 4 KB page, built with REX_STORE_CARDS) instead of the kernel's write watch or hashing Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/write_watch.cpp:85`.

#### `gtav_native_strict_vertex_stride`

**P:** `false` · **E:** `false` · **Q:** `false`

- Restart: reject attributes crossing a vertex stride even when the complete guest byte range is valid (diagnostic). Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:313`.

#### `gtav_native_sun_map_divisor`

**P:** `4` · **E:** `1` · **Q:** `1`

- Optional sampled sun map resolution divisor (1/2/4; original resolve preserved). Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/native/backend.cpp:337`.

#### `gtav_native_texture_arena`

**P:** `true` · **E:** `true` · **Q:** `true`

- Guest textures up to 8 MB are placed in 32 MB memory blocks shared with other textures instead of allocations of their own (NVK: a texture over 1 MB was a vkAllocateMemory of its own) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:227`.

#### `gtav_native_texture_arena_mb`

**P:** `64` · **E:** `64` · **Q:** `64`

- With --gtav_native_texture_arena: memory reserved for the blocks with the first texture (kept for good; the arena grows beyond it on demand) Tipo: `INT32`; default declarado: `64`. Fonte: `gtav/src/native/backend.cpp:230`.

#### `gtav_native_texture_budget_mb`

**P:** `320` · **E:** `384` · **Q:** `448`

- Decoded texture cache budget: textures idle for 2 s are released above it (unified memory) Tipo: `INT32`; default declarado: `1024`. Fonte: `gtav/src/native/backend.cpp:221`.

#### `gtav_native_texture_exact_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

- Restart: selected shader hashes recheck guest texture bytes without sampled hashes; no resolve substitution. Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/backend.cpp:317`.

#### `gtav_native_texture_memory_mb`

**P:** `256` · **E:** `256` · **Q:** `256`

- Guest texture budget in device memory actually allocated (0: none): textures not drawn for 120 frames are released above it (NVK rounds every texture up to 64 KB, so small ones cost far more than their decoded size) Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/backend.cpp:223`.

#### `gtav_native_texture_no_memo_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

- Restart: bypass slot/block memo for selected shader hashes. Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/native/backend.cpp:319`.

#### `gtav_native_texture_stable_frames`

**P:** `12` · **E:** `8` · **Q:** `4`

- Frames between the checks of a cached texture whose guest bytes never changed in its last 8 checks (1: every frame it is used; one change makes it checked every frame for good) Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/native/backend.cpp:151`.

#### `gtav_native_tile_penumbra_all`

**P:** `false` · **E:** `true` · **Q:** `true`

- Deferred sun lighting: every 16x16 tile takes the per-pixel penumbra variant (variant made by the shader compiler); false uses the game's classification (blocky) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/native/backend.cpp:536`.

#### `gtav_native_touch_sweep`

**P:** `false` · **E:** `false` · **Q:** `false`

- Switch: a touch on the screen runs one round of gtav_native_ab_sweep; the number of the setting being flipped is drawn under the frame counter Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:139`.

#### `gtav_native_ui_texture_extra_ms`

**P:** `0.0` · **E:** `0.0` · **Q:** `0.0`

- Experimental extra texture creation budget for full-size passes, in ms. Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/native/backend.cpp:504`.

#### `gtav_native_ui_texture_refresh`

**P:** `true` · **E:** `true` · **Q:** `true`

- Check full-size pass textures every frame instead of skipping stable ones. Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:506`.

#### `gtav_native_upload_chunk_mb`

**P:** `32` · **E:** `32` · **Q:** `32`

- Native renderer: size of the per-frame upload memory blocks (constants, converted vertices); each frame in flight keeps as many as its largest frame needed (read at start) Tipo: `INT32`; default declarado: `GTAV_UPLOAD_CHUNK_DEFAULT`. Fonte: `gtav/src/native/backend.cpp:663`.

#### `gtav_native_vertex_inputs_used`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer: pipelines declare only the vertex inputs their vertex shader reads (from the SPIR-V) instead of the declaration plus zero inputs at all 32 locations Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/backend.cpp:605`.

#### `gtav_native_vma_block_mb`

**P:** `32` · **E:** `32` · **Q:** `32`

- Size of the device memory blocks the allocator shares between resources (0: its default, 256 MB on a heap over 1 GB). On Switch each block is one allocation in the game's malloc heap Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/renderer.cpp:99`.

#### `gtav_native_vma_heap_mb`

**P:** `4096` · **E:** `4096` · **Q:** `4096`

- Memory heap size the allocator assumes (0: the driver's). Past 80% of it the allocator gives every new resource memory of its own and frees emptied blocks at once; on Switch the driver reports a fraction of the process heap that all GPU and CPU memory shares anyway Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/native/renderer.cpp:102`.

#### `gtav_native_vsync`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native renderer: wait for vertical sync when presenting (off by default: uncapped) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native/renderer.cpp:92`.

#### `gtav_nr_lzx`

**P:** `true` · **E:** `true` · **Q:** `true`

- Native LZX aligned-offset block decoder of XCompress (sub_837A0D88) Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/native_rewrites.cpp:72`.

#### `gtav_ped_density`

**P:** `0.05` · **E:** `0.3` · **Q:** `0.45`

- Ped density override, -1 inherits gtav_density Tipo: `DOUBLE`; default declarado: `-1.0`. Fonte: `gtav/src/pc_controls.cpp:160`.

#### `gtav_ped_pop_range`

**P:** `-1.0` · **E:** `-1.0` · **Q:** `-1.0`

- Ped spawn range override, -1 inherits gtav_pop_range Tipo: `DOUBLE`; default declarado: `-1.0`. Fonte: `gtav/src/pc_controls.cpp:162`.

#### `gtav_physics_max_step`

**P:** `0` · **E:** `0` · **Q:** `0`

- Run the physics once per frame instead of twice while the frame step is at most this many seconds (0 = game: two half steps a frame below 60 fps) Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/game_cuts.cpp:28`.

#### `gtav_pool_list_lock`

**P:** `true` · **E:** `true` · **Q:** `true`

- Serialize the reservation pair 83829CC0/83829CD8 of the pool free lists (pop 83570218, push 835702C0): the generated stdcx. is a compare-and-swap and accepts a recycled list head (ABA) the console's reservation would reject Tipo: `BOOL`; default declarado: `false`. Fonte: `gtav/src/guest_irq_lock.cpp:8`.

#### `gtav_pop_budget`

**P:** `0` · **E:** `2` · **Q:** `2`

- Ped and vehicle population budget 0-3 (3 = game) Tipo: `INT32`; default declarado: `3`. Fonte: `gtav/src/pc_controls.cpp:170`.

#### `gtav_pop_range`

**P:** `0.2` · **E:** `0.5` · **Q:** `0.7`

- Ambient ped and vehicle spawn range multiplier (1 = game) Tipo: `DOUBLE`; default declarado: `1.0`. Fonte: `gtav/src/pc_controls.cpp:171`.

#### `gtav_procobj`

**P:** `false` · **E:** `true` · **Q:** `true`

- Procedural objects (grass, rocks, litter) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/pc_controls.cpp:168`.

#### `gtav_reflection_draws`

**P:** `false` · **E:** `true` · **Q:** `true`

- Draw objects into the paraboloid reflection map (off: the map is still cleared, no environment reflections) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/render_cuts.cpp:41`.

#### `gtav_reflection_every`

**P:** `1` · **E:** `1` · **Q:** `1`

- Render the paraboloid reflection map (cars, glass, wet surfaces) every Nth frame (1 = game) Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/render_cuts.cpp:31`.

**Importante — mantenha `gtav_reflection_every = 1`.** A atualização a cada quadro preserva a continuidade dos reflexos de veículos, vidros e superfícies molhadas. Valores maiores que 1 pulam a lista de desenhos de reflexos em alguns quadros e podem provocar cintilação de luzes/reflexos, especialmente à noite. Não aumente este valor para buscar FPS. A frequência de reflexos não substitui os mapas de sombra solar nem controla diretamente todas as luzes do cenário.

#### `gtav_render_skip`

**P:** `""` · **E:** `""` · **Q:** `""`

- Diagnostic: draw lists the render thread skips, comma-separated TT[.I][/N] (type TT in hex, only its Ith one of the frame, run every Nth frame) Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/render_cuts.cpp:58`.

#### `gtav_scene_fog_meshes`

**P:** `false` · **E:** `true` · **Q:** `true`

- Draw the fog-lit forward meshes of the scene pass (callback 8270E2A8, one shader, ~65 draws in the prologue bank with no visible change when off) Tipo: `BOOL`; default declarado: `true`. Fonte: `gtav/src/render_cuts.cpp:47`.

#### `gtav_script_every`

**P:** `1` · **E:** `1` · **Q:** `1`

- Run the scripts named in gtav_script_throttle every Nth frame (1 = game) Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/game_cuts.cpp:31`.

#### `gtav_script_throttle`

**P:** `"shop_controller,vehicle_gen_controller,building_controller,stats_controller,mp_registration,randomchar_controller,tuneables_processing"` · **E:** `"shop_controller,vehicle_gen_controller,building_controller,stats_controller,mp_registration,randomchar_controller,tuneables_processing"` · **Q:** `"shop_controller,vehicle_gen_controller,building_controller,stats_controller,mp_registration,randomchar_controller,tuneables_processing"`

- Scripts that gtav_script_every slows down, comma-separated names Tipo: `STRING`; default declarado: `""`. Fonte: `gtav/src/game_cuts.cpp:33`.

#### `gtav_shadow_scale`

**P:** `0.25` · **E:** `0.0` · **Q:** `0.0`

- Cascade shadow bounds scale (0 = game) Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/pc_controls.cpp:166`.

#### `gtav_story_loading_min_seconds`

**P:** `10.0` · **E:** `10.0` · **Q:** `10.0`

- Switch: minimum time of the original loading screen in polled story transitions (0 disables; 0..120 seconds) Tipo: `DOUBLE`; default declarado: `10.0`. Fonte: `gtav/src/story_loading_gate.cpp:6`.

#### `gtav_sun_shadow_every`

**P:** `24` · **E:** `1` · **Q:** `1`

- Render the sun's cascaded shadow map (the shadow draw list with the 640x640 cascades) every Nth frame; the frames between keep the previous map and its matrices (1 = game; live) Tipo: `INT32`; default declarado: `1`. Fonte: `gtav/src/render_cuts.cpp:33`.

#### `gtav_switch_present_interval`

**P:** `1` · **E:** `1` · **Q:** `1`

- Vblanks each presented frame stays on screen on Switch (0 = the window's default) Tipo: `INT32`; default declarado: `0`. Fonte: `gtav/src/switch_compat.cpp:17`.

#### `gtav_vehicle_density`

**P:** `0.05` · **E:** `0.22` · **Q:** `0.35`

- Vehicle density override, -1 inherits gtav_density Tipo: `DOUBLE`; default declarado: `-1.0`. Fonte: `gtav/src/pc_controls.cpp:161`.

#### `gtav_vehicle_light_cutoff_tweak`

**P:** `0.0` · **E:** `0.0` · **Q:** `0.0`

- Vehicle light cutoff distance native tweak (-100..100; 0 preserves game default on startup) Tipo: `DOUBLE`; default declarado: `0.0`. Fonte: `gtav/src/pc_controls.cpp:165`.

#### `gtav_vehicle_pop_range`

**P:** `-1.0` · **E:** `0.4` · **Q:** `-1.0`

- Vehicle spawn range override, -1 inherits gtav_pop_range Tipo: `DOUBLE`; default declarado: `-1.0`. Fonte: `gtav/src/pc_controls.cpp:163`.

### Kernel

#### `dlc_enable`

**P:** `true` · **E:** `true` · **Q:** `true`

- List and mount downloadable content (Marketplace packages) from the content root. Off = the game sees no DLC, as before Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/system/xam/content_manager.cpp:70`.

#### `guest_sleep_zero_us`

**P:** `0` · **E:** `0` · **Q:** `0`

- Guest Sleep(0): 0 = yield the core, N = sleep N microseconds (live) Tipo: `INT32`; default declarado: `REX_GUEST_SLEEP_ZERO_US_DEFAULT`. Fonte: `sdk/src/system/xthread.cpp:58`.

#### `guest_thread_host_stack_kb`

**P:** `2048` · **E:** `2048` · **Q:** `2048`

- Host stack of each guest thread in KB: the recompiled code runs on it, and on the Switch the whole stack comes out of the heap when the thread is created Tipo: `INT32`; default declarado: `16384`. Fonte: `sdk/src/system/xthread.cpp:60`.

#### `headless`

**P:** `true` · **E:** `true` · **Q:** `true`

- Don't display any UI, using defaults for prompts as needed Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/kernel/xam/xam_ui.cpp:24`.

#### `kernel_critsec_spin`

**P:** `256` · **E:** `256` · **Q:** `256`

- RtlEnterCriticalSection on a critical section initialised without a spin count: tries to take the lock this many times (with a CPU yield between tries, ~1-2 us for 64) before falling back to the full host waiter. 0 = the original behaviour (no spin) Tipo: `INT32`; default declarado: `0`. Fonte: `sdk/src/kernel/xboxkrnl/xboxkrnl_rtl.cpp:343`.

#### `switch_guest_audio_threads`

**P:** `"8321B728/831E7ED0"` · **E:** `"8321B728/831E7ED0"` · **Q:** `"8321B728/831E7ED0"`

- Switch: guest threads (hex, comma-separated) that run just below the presentation threads instead of at the guest priority, as a start routine or as start routine/first word of the start context (a trampoline whose context starts with the real routine); only for threads that sleep or block between short bursts of work, such as the game's audio feeder. Their Sleep(0) sleeps instead of yielding Tipo: `STRING`; default declarado: `""`. Fonte: `sdk/src/system/xthread.cpp:71`.

#### `user_language`

**P:** `9` · **E:** `9` · **Q:** `9`

- User's language ID Tipo: `UINT32`; default declarado: `1`. Fonte: `sdk/src/kernel/xam/xam_user.cpp:32`.

#### `xam_overlapped_delay_ms`

**P:** `0` · **E:** `0` · **Q:** `0`

- Sleep before a deferred XAM operation completes (enumerations, content creation, UI); the operation's event is reset when it is queued, so 0 is safe Tipo: `INT32`; default declarado: `100`. Fonte: `sdk/src/system/kernel_state.cpp:47`.

### Log

#### `log_file`

**P:** `"sdmc:/switch/GTA-V-Port/logs/gtav.log"` · **E:** `"sdmc:/switch/GTA-V-Port/logs/gtav.log"` · **Q:** `"sdmc:/switch/GTA-V-Port/logs/gtav.log"`

- Log file path (empty = auto sequential naming) Tipo: `STRING`; default declarado: `""`. Fonte: `sdk/src/core/logging.cpp:59`.

#### `log_level`

**P:** `"info"` · **E:** `"info"` · **Q:** `"info"`

- Global log level: trace, debug, info, warn, error, critical, off Tipo: `STRING`; default declarado: `"info"`. Fonte: `sdk/src/core/logging.cpp:55`.

#### `log_max_file_size_mb`

**P:** `64` · **E:** `64` · **Q:** `64`

- Max log file size in MB before rotation Tipo: `INT32`; default declarado: `5`. Fonte: `sdk/src/core/logging.cpp:79`.

#### `log_max_files`

**P:** `1` · **E:** `1` · **Q:** `1`

- Max number of rotated log files to keep Tipo: `INT32`; default declarado: `20`. Fonte: `sdk/src/core/logging.cpp:83`.

#### `log_nonblocking`

**P:** `true` · **E:** `true` · **Q:** `true`

- Write the log file from a dedicated writer thread through a lock-free in-memory ring: threads that log never touch the SD card or wait; a full ring drops lines (counted in the log) Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/core/logging.cpp:146`.

#### `log_nonblocking_interval_ms`

**P:** `500` · **E:** `500` · **Q:** `500`

- Non-blocking log: the writer thread writes a batch this often (earlier on a flush request such as a warn line, or when the ring is half full) Tipo: `INT32`; default declarado: `250`. Fonte: `sdk/src/core/logging.cpp:157`.

#### `log_session_reuse`

**P:** `true` · **E:** `true` · **Q:** `true`

- Reset fixed diagnostics files once per launch; bounded session output Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/core/logging.cpp:60`.

### Memory

#### `dcbt_prefetch`

**P:** `2` · **E:** `2` · **Q:** `2`

- Guest dcbt / dcbtst cache hints in the generated code: 0 ignored, 1 prefetch the host line holding the address, 2 prefetch the whole 128-byte guest block (two 64-byte host lines) Tipo: `INT32`; default declarado: `1`. Fonte: `sdk/src/system/xmemory.cpp:53`.

#### `guest_memory_large_pages`

**P:** `1` · **E:** `1` · **Q:** `1`

- Switch: map the guest window so the kernel can use 2 MB blocks instead of 4 KB pages. 0 = off, 1 = 2 MB-aligned window (all views but 0xE0000000), 2 = as 1 but 0xE0000000 is the 2 MB view and 0xA0000000/0xC0000000/raw physical are not Tipo: `INT32`; default declarado: `0`. Fonte: `sdk/src/core/memory_switch.cpp:54`.

#### `heap_free_bitmap`

**P:** `true` · **E:** `true` · **Q:** `true`

- BaseHeap::AllocRange searches a free-page bitmap (64 pages per load) instead of reading one page-table entry per page; the chosen address is the same as the page-table scan. Removes the per-call scan over the used top of the physical heap (XPhysicalAlloc / MmAllocatePhysicalMemoryEx) Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/system/xmemory.cpp:61`.

#### `switch_code_blocks`

**P:** `"hot"` · **E:** `"hot"` · **Q:** `"hot"`

- Switch executable code mapping: off, hot or all. Read by the early constructor from a root-level TOML, before the profile selector. The value inside perfis/ does not drive this early parser. Tipo: `STRING`; default declarado: `"hot"`. Fonte: `sdk/src/ui/switch_code_blocks.cpp:159`.

### Threading

#### `thread_address_waits`

**P:** `true` · **E:** `true` · **Q:** `true`

- Events, semaphores, mutants, timers and the WaitMultiple/alertable wake points wait on an address (svcWaitForAddress on Switch, os_sync on macOS, futex on Linux) instead of a mutex and condition variable: Set/Release change the state without a lock and make a system call only when a thread is waiting. Read when each object is created Tipo: `BOOL`; default declarado: `false`. Fonte: `sdk/src/core/threading_posix.cpp:98`.

### UI

#### `window_presenter`

**P:** `false` · **E:** `false` · **Q:** `false`

- Attach the emulated GPU's presenter to the window (off when the title presents to the window with its own renderer) Tipo: `BOOL`; default declarado: `true`. Fonte: `sdk/src/ui/rex_app.cpp:68`.



## Controles externos e diagnóstico

A versão pública continua 1.0.0. Identificador interno do renderizador: 20261207V100_EXT1. Reinicie totalmente ao mudar estes controles. A EXT1 foi executada no Switch; os ajustes destes três perfis ainda não foram medidos em condições comparáveis.

- `gtav_native_solar_depth_mode` (STRING): guest (default) mantém a conversão float24; reference preserva precisão host no atlas 640x2560. Comparação diagnóstica, não é luz artificial.
- `gtav_native_water_alias_mode` (STRING): coherent (default) pré-registra somente o par observado de superfícies 658/710 de 320 pixels 4x MSAA. learned mantém a descoberta original. Não corrige todos os resolves MSAA.
- `gtav_native_water_wave_mode` (STRING): cached (default) mantém a materialização da onda com barreira explícita compute/copy/graphics; conservative acrescenta espera antes da materialização 128x128. Efeito depende do backend; teste A/B.
- `gtav_diag_gpu_probe_mode` (STRING): off, solar, water. Acione captura manual L+R+ZL+ZR. Amostras 4x4, até 32 por frame, lidas após fence. Outros subsistemas usam os hashes de trace existentes. Não há diagnóstico de faróis/clima/horizonte por readback específico nesta revisão.
- `gtav_diag_manual_detail` (BOOL): true grava snapshot limitado de metadata em worker; false mantém resumo/captura de imagem. O limite de arquivo é 1..8 MiB. Pode truncar ou descartar se fila ocupada. Não há garantia de saída rápida se o sistema de arquivos travar durante encerramento.
- `gtav_native_depth_bias_hashes` (STRING) e `gtav_native_farpin_hashes` (STRING): vazios aplicam multiplicadores globais existentes; lista de VS/PS hex de 16 dígitos limita os multiplicadores aos draws selecionados. Valores neutros 1.0; bias/slope entre -16 e 16 e farpin entre 0 e 16. Não use valores arbitrários sem identificar o draw.
- `gtav_native_snapshot_draw_hashes` (STRING): lista de hashes para copiar dados convencionais de vértices/índices no D3D call, limite de 4 MiB por frame e fallback para o caminho normal de fence. Diagnóstico de geometria dinâmica; dados podem ainda estar em produção quando copiados. Vazio desativa.
- `gtav_nr_d3d_consts` (BOOL), `gtav_deko3d_texture_skip` (BOOL): false nos três perfis, preservando a estratégia Fidelity. Pode reduzir FPS.

Use o shaderpack SOLAR-03 já fornecido com a NRO EXT1. Este pacote contém apenas perfis e manual. O overlay opcional solar-original.pack contém a variante original única. Para testar, no TOML use `gtav_native_shader_overlay = "sdmc:/switch/GTA-V-Port/shader_overlays/solar-original.pack"`. Vazio volta ao SOLAR-03. Não misture os packs diagnósticos 05/06/07.

O seletor inicia após persistência confirmada do padrão; A continua iniciando sem salvar. A observação de modo de carregamento foi acrescentada a cada Swap, mas a cobertura da transição final ainda requer teste físico. A seleção de profundidade foi endurecida por representação e dimensões, com vínculo da cópia packed ao serial raw. Outros formatos e aliases continuam com regras anteriores.

As sombras locais e reflexos em E/Q atualizam a cada quadro; P conserva as reduções de qualidade intencionais, inclusive sombras locais desativadas. Perfil E mantém 0.55, Q 0.7, P 0.35. Os seis ajustes Fidelity permanecem; não há comprovação de FPS final.

## Referência individual dos controles EXT1

#### `gtav_native_solar_depth_mode`

**P:** `"guest"` · **E:** `"guest"` · **Q:** `"guest"`

STRING; guest mantém conversão float24; reference testa precisão alternativa do atlas solar. Não corrige comprovadamente o sol.

#### `gtav_native_water_alias_mode`

**P:** `"coherent"` · **E:** `"coherent"` · **Q:** `"coherent"`

STRING; coherent pré-registra o par MSAA observado; learned usa descoberta anterior. Não corrige comprovadamente a água.

#### `gtav_native_water_wave_mode`

**P:** `"cached"` · **E:** `"cached"` · **Q:** `"cached"`

STRING; cached usa caminho padrão; conservative acrescenta barreira para ondas 128x128.

#### `gtav_diag_gpu_probe_mode`

**P:** `"off"` · **E:** `"off"` · **Q:** `"off"`

STRING; off/solar/water. Sondas de GPU apenas sob captura diagnóstica; off para uso normal.

#### `gtav_diag_manual_detail`

**P:** `true` · **E:** `true` · **Q:** `true`

BOOL; true grava detalhes em worker limitado; false reduz detalhes da captura.

#### `gtav_native_depth_bias_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

STRING; hashes VS/PS para restringir escalas de bias/slope; vazio = comportamento global.

#### `gtav_native_farpin_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

STRING; hashes VS/PS para restringir escala farpin; vazio = comportamento global.

#### `gtav_native_snapshot_draw_hashes`

**P:** `""` · **E:** `""` · **Q:** `""`

STRING; hashes para snapshots seletivos com orçamento 4 MiB por frame; vazio desativa.

#### `gtav_nr_d3d_consts`

**P:** `false` · **E:** `false` · **Q:** `false`

BOOL; seleciona reescrita de constantes D3D; false mantém caminho original da estratégia Fidelity.

#### `gtav_deko3d_texture_skip`

**P:** `false` · **E:** `false` · **Q:** `false`

BOOL; permite otimização de omissão de rebind de texturas; false preserva estratégia Fidelity.
