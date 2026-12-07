# Agent guide: OpenJKDF2 for the NVIDIA Shield Tablet K1

This file is for AI agents and new contributors picking up this fork. It covers the goals, the rules the owner set, how to build and test, where the K1 code lives, and what was learned the hard way. For the full rendering design and measurements, read [docs/K1_RENDERING.md](docs/K1_RENDERING.md). For user-facing behavior (controls, settings), read [README.md](README.md).

## 1. What this fork is

- **Fork:** `dleer/OpenJKDF2_ARMv7-A`, from OpenJKDF2, a reimplementation of *Star Wars Jedi Knight: Dark Forces II* (1997) and *Mysteries of the Sith*.
- **One target device:** NVIDIA Shield Tablet K1. Android 7.0 (API 24), 32-bit ARMv7, Tegra K1 (4× Cortex-A15, GK20A Kepler GPU, OpenGL ES 3.2).
- **How it's played:** often in console mode on a TV at 1920×1080 with the original Shield controller. The tablet's own screen is 1920×1200.
- **Work branch:** `k1-render-build2b`. `master` holds the last merged state (the initial ARMv7 port). Older branches (`k1-render-build1`, `k1-render-build2`, `android-armv7-shield-k1`) are history.
- **Builds are named in commit subjects:** `K1 build 2a` … `K1 build 2u`. The owner refers to builds by these names when reporting results. Continue the sequence (`2v`, `2w`, …) for each build sent for testing.

## 2. Owner's standing requirements (do not violate)

1. Build only for Android 7.0, ARMv7 (`armeabi-v7a`). No arm64 or other platform targets.
2. Render at full resolution. No resolution scaling as an optimization.
3. No noticeable quality loss from optimizations.
4. No lower color depths. 16-bit color bands visibly on the K1, which doesn't dither it. 32-bit formats only: RGBA8, RGB10_A2, R11G11B10F.
5. OpenGL ES 3.2 features are allowed. Keep fallbacks for 3.0/3.1 contexts; CI validates shaders at all three.
6. Optimize for the Cortex-A15, but the APK must still run on newer ARM CPUs (32-bit apps).
7. Keep the original Shield gamepad working, both the button layout and its Back button.
8. **Keep repo docs updated as you work.** Every build that changes behavior updates `docs/K1_RENDERING.md` (rendering) and/or `README.md` (user-facing), in the same commit.
9. Document rendering behavior and optimizations, and how they relate to the Tegra K1 hardware.
10. Ask before starting large or ambiguous work. Once the owner says "proceed" or "do X", build it.

## 3. Build, CI and the test loop

There's no device in the agent environment. Every build is tested by the owner on the tablet.

1. **Commit and push** to `k1-render-build2b`. Commit subject: `K1 build 2x: <summary>`. The body lists the changes.
2. **CI:** `.github/workflows/android-armv7.yml` ("Android ARMv7 (Shield Tablet K1)") runs on push. It:
   - validates every shader pair with `glslangValidator` as GLSL ES 3.00, 3.10 and 3.20 (`.github/validate_shaders.sh`);
   - builds via `./build_android_armv7.sh` (NDK r27c, JDK 17);
   - verifies the APK: armeabi-v7a only, no API ≥ 26 libraries, A15 instructions present (`sdiv`/`udiv`, `vfma`);
   - uploads the APK artifact `OpenJKDF2-armeabi-v7a-arm-apk` and a simpleperf profiling kit;
   - publishes a GitHub Release only on `v*` tag pushes.
3. **Watching CI:**
   - `gh run list --branch k1-render-build2b --limit 1`, then `timeout 560 gh run watch <id> --exit-status`. Run it in the foreground with a ~600 s tool timeout; a full build takes ~5–9 min.
   - **A push sometimes doesn't trigger a run.** Start one with `gh workflow run android-armv7.yml --ref k1-render-build2b`.
   - **Failures can be transient** (Gradle or dependency downloads). Check with `gh run view <id> --log-failed | grep -B2 -A12 "What went wrong"`, then `gh run rerun <id> --failed`.
   - A plain `git push` may print a "repository moved" notice; it's harmless.
4. **On the device:** the owner installs the APK, plays, and replies with screenshots and/or a logcat file.
   - Profiler lines begin with `k1prof:`.
   - Renderer messages begin with `std3D:`.
   - Input diagnostics use the tag `OpenJKDF2Input`.

   When analysing a log, extract the `GPU scene/post/ui` and `CPU …` lines with grep, and compare against the previous build.
5. **No local Android build** in the agent sandbox, and normally no network for package installs. Rely on CI for compile errors. Keep C changes conservative: declare externs, check field names in `src/types.h`.

**Commit trailers:** use the attribution lines given by the session (`Co-Authored-By`, `Claude-Session`), if any.

## 4. Code conventions

- **Mark every change** with a `// Added (K1): <why>` comment (or `/* */` in shaders). This makes upstream merges and audits possible. Original decompiled code keeps its names (`v27`, `sithSector_flt_8553C0`, …); don't rename them.
- **Guards:**
  - GL-only work goes under `#ifdef SDL2_RENDER` (and `!defined(TARGET_TWL)` where the DSi path shares the file).
  - Gameplay/QoL additions go under `QOL_IMPROVEMENTS`.
  - New modules provide stubs when the guard is off; see `jkHudWheel.h`.
- **Globals from the original binary** are declared via `symbols.syms` and reached through `#include "jk.h"`. Examples: `rdCamera_g_camMatrix`, `rdCamera_g_pCurCamera`. Search `symbols.syms` before declaring an extern.
- **Settings:** each user setting is a cvar plus a JSON key.
  - The cvar is registered in `jkPlayer_StartupVars`.
  - The JSON key is saved and loaded in `jkPlayer.c`.
  - The UI lives on the Display or Advanced page in `src/Platform/SDL2/jkGUIDisplay.c`.
  - Strings go in `resource/ui/openjkdf2.uni`. Bump `MSGS` there when adding strings.
- **Shaders** are in `resource/shaders/`. `create_shader()` (`src/Platform/GL/shader_utils.c`) prepends `#version 300/310/320 es`, the defines and the precision block. Look up new uniforms in `std3D.c` next to the existing `uniform_k1*` ones, and set them where the related state is set.

## 5. Map of the K1 work

### Rendering (`src/Platform/GL/std3D.c` unless noted)

| Area | Key symbols / files | Notes |
|---|---|---|
| Palette → true-color textures, mipmaps, anisotropy | `std3D_K1_ConvertPaletted` | Converted on first use. The colormap comes from `sithWorld_g_pCurrentWorld->colormaps`, or `rdColormap_pCurMap` for the multiplayer preview. Glow maps use light rows 0 and 10. |
| Scene framebuffer formats | `std3D_K1_WantHdr`, `WantK1Bloom`, `WantGlow8`; `bHdr`, `bK1Bloom` | With HDR, the scene and glow buffers are R11G11B10F, falling back to RGBA8 / RGBA16F. The framebuffer is recreated when these flags change. |
| Single-pass combine | `resource/shaders/combine_f.glsl` | Linear sum of scene + glow, plus bloom, then a hue-preserving shoulder (knee 0.8), gamma and dither. |
| Bloom (dual filter) | `std3D_K1_GenBloomLevel`, `std3D_K1_DrawQuadPass`, `resource/shaders/k1bloom_*.glsl` | Prefilter at ½ resolution (glow plus scene above 0.8, knee 0.3), 5 levels down to 1/32, upsample into separate textures (no float blending). Strength = setting × 1.6 / 5. |
| HDR lighting (light above 1.0) | `rdroid_k1LightCeiling` (`src/Engine/rdroid.c`); clamps in `rdPrimit3.c`, `rdLight.c`, `rdCache.c`, `sithRender.c` | The ceiling is 2.0 while HDR is active, set in `std3D_StartScene`. Vertex color is stored at half scale under HDR and doubled in `default_f.glsl` (`k1_hdrLight`). |
| MSAA + alpha to coverage | `std3D_K1_MsaaActive`, `gl_SampleMask` in `default_f.glsl` | Hardware blit resolve, then invalidate. MSAA and SSAO are mutually exclusive. |
| Horizon sky per pixel | `sithRenderSky_HorizonFaceToPlane`, `rdProcEntry.k1SkyScale`, `std3D_K1_SetSkyUniforms`, `k1SkyCam`/`k1SkyRot`/`k1SkyFwd` | Sky vertices carry a **negative** `lightLevel` = −(texels per radian / texture width). The shader turns it into per-pixel yaw/elevation UVs. `k1Light` replaces `f_light` everywhere in the shader. |
| Scene-space 2D quads | `std3D_K1_DrawSceneRect` | Translucent premultiplied rects in the scene pass (wheel backgrounds). Halves its color under HDR. |
| Integer menu/HUD scaling | `Window_GetMenuRect`, `Window_bMenuIntegerScale`, `stdDisplay_SetMode`, `jkMain` resize functions, `jkPlayer_K1_SnapHudScale` | 2D buffers are created at the window size, not 960 lines tall. |
| 2D layer bandwidth | `stdDisplay.c`, `std3D_DrawMenu` | Row-major fills and copies; dirty 16-row bands; triple-buffered uploads; overlay only drawn when used. |
| Profiler | `src/Platform/GL/k1Prof.c`, `src/Platform/k1Prof.h`; GPU timer queries in `std3D.c` | GPU zones: SCENE, POST, BLOOM, COMBINE, UI. On screen with *Show performance timings*. See "Reading the profiler" in the rendering doc. |
| CPU codegen | `cmake_modules/android_armv7_cpu_flags.cmake`, `toolchain_android_armv7.cmake` | `-march=armv7ve -mfpu=neon-vfpv4 -mtune=cortex-a15`, ARM (not Thumb). |

### Input, HUD and game features

| Feature | Files | Notes |
|---|---|---|
| Default pad layout | `sithControl_MapDefaultsJoystick` (`src/Devices/sithControl.c`) | A jump, B crouch, X activate, Y next weapon / hold for weapon wheel, X hold for Force wheel, LB use Force, RB use item, LT secondary fire, RT fire, L3 previous weapon, R3 fists (`SELECT1`), d-pad inventory and Force selection, Back tap = map, Back hold = pause, Start = menu. |
| Back button | `SDLActivity.java` (`handleKeyEvent`), `Window_K1_BackEvent`, `Window_K1_BackMapKey` (`src/Win95/Window.c`) | The Shield pad's Back arrives as `KEYCODE_BACK` from a *Virtual* source, not as a gamepad button. Java forwards it to SDL as `AC_BACK`. In menus: escape. In game: tap pulses `KEY_JOY1_B5` (map); a 700 ms hold sends escape. Back has its own edge latch, because stdControl rewrites `stdControl_bControllerEscapeKey_last`. |
| Weapon / Force wheels | `src/Main/jkHudWheel.c/.h`; hooks in `stdControl.c`, `jkGame.c` (after `jkPlayer_DrawPov`), `jkHud.c` | Hold 250 ms to open; a tap keeps the original button action. Left stick selects. Time runs at 0.25× in single player (`sithTime_k1Scale`). Weapons show their 3D pickup models, found by scanning item-template cog bytecode for `changeinv`/`setinv`/`setinvavailable` calls. Hand meshes are hidden as a fallback. Models get an automatic side-view orientation. |
| Mesh skip hook | `rdModel3_k1pSkipNodeMesh`, `rdModel3_k1numSkipNodes` | Lets one draw hide chosen hierarchy nodes. |
| Cheats / level select | `src/Gui/jkGUIEsc.c` | Single player only. Level changes are queued and run from `jkGuiEsc_K1_GameplayTick` in `jkMain_GameplayTick`. |
| Menu gamepad fixes | `src/Gui/jkGUIRend.c` (`b1Swallow`) | A on a slider, or A that opens the keyboard, is consumed until released, so it doesn't also press OK. |

### Settings added (cvar / JSON key)

| Setting | Cvar | Default |
|---|---|---|
| HDR lighting | `r_k1Hdr` / `bK1Hdr` | 1 (takes effect only with single-pass combine on) |
| Bloom strength (0–4: Subtle…Intense) | `r_k1BloomStrength` / `k1BloomStrength` | 2 |
| Single-pass combine | `r_singlePassCombine` / `bSinglePassCombine` | 0 (the owner runs with it on; consider defaulting it on before release) |
| 10-bit scene color | `r_sceneColor10bit` / `bSceneColor10` | 0 |
| Dither | `r_dither` / `bDither` | 0 |
| 8-bit glow | `r_glow8bit` / `bGlow8` | 0 |
| Anisotropy | `r_anisotropy` / `k1Anisotropy` | 0 |
| MSAA | `k1Msaa` | 0 |
| Alpha to coverage | `bK1AlphaToCoverage` | 0 |
| Show timings | `r_showGpuTimings` / `bShowGpuTimings` | 0 |
| HUD scale | `jkPlayer_hudScale` | Integer, 1×–4× slider |

Advanced-page dependencies:
- Dither and HDR need the single-pass combine, and that is unavailable while SSAO is on.
- 10-bit color is disabled while HDR is on.
- Bloom strength needs bloom and the single-pass combine.

## 6. Lessons learned (read before changing things)

### Performance on the Tegra K1

- **Bandwidth is the budget.** CPU and GPU share ~14.9 GB/s, and the K1 renders directly to memory (it is not a tile-based GPU). Each full-screen pass at 1920×1200 costs ~0.6–1 ms in memory traffic alone. Merge passes instead of adding them. ALU is cheap; memory isn't.
- **The 1997 engine itself is cheap** (logic + visibility + geometry ≈ 4–5 ms CPU). The original slowness came from the port's 2D layer handling: column-major loops over 2 MB buffers, full re-uploads every frame, palette rebuilds per blit. It also came from 13 dependent texture fetches per pixel for palette filtering.
- **Measured as performance-neutral on the K1:**
  - anisotropic filtering (off / 4× / 16×);
  - a `KHR_no_error` context;
  - ARM vs Thumb-2 code;
  - an R11G11B10F scene vs RGB10_A2;
  - bloom drawn on a static quad VBO;
  - invalidating bloom targets before drawing.

  Don't spend time re-testing these.
- **Kepler has no double-rate FP16.** `mediump` gains nothing; FP16 render targets cost twice the bandwidth of 32-bit packed formats.
- **The bloom chain still costs ~3.8 ms** (4.4 ms with an FP16 glow buffer). The cost seems per pass, not per pixel. Next experiments: fewer levels, starting at ¼ resolution, merging the prefilter into the first downsample.
- **Latest typical frame** (1920×1200, HDR on, bloom off):

  | Part | Time |
  |---|---|
  | GPU scene | ~9.2 ms |
  | GPU post | ~3.5 ms |
  | GPU UI | ~2.2 ms |
  | CPU 3D | ~1.5–3 ms |
  | CPU weapon (pov) | ~1.9 ms |
  | CPU presentation | ~2.5 ms (UI 2.2) |
  | Frame | ~15.6 ms (64 fps) |

  The frame is GPU-bound: the CPU spends ~4 ms in swap-wait.

### Engine quirks and the bugs they caused

- **Texture conversion can run before the world colormap is set.** Converting with the wrong or a missing colormap gave no mipmaps at startup. Pick the colormap explicitly (see `std3D_K1_ConvertPaletted`).
- **Per-vertex clamping breaks interpolation.** If vertex colors saturate at 1.0 and a per-pixel multiplier carries the rest, quads show a darker triangle along the diagonal. Encode the full range in the vertex (half scale) and expand in the shader.
- **`sithRender` lighting shortcuts.** It turns uniform-gouraud faces into flat-lit `DIFFUSE` faces, and faces in sectors with ambient ≥ 1 into `FULLYLIT` (an old software-renderer optimization). Any lighting change must cover flat light in `rdCache` (lighting capability 1/2) and both surface paths in `sithRender`, not only the gouraud path.
- **8-bit casts wrap.** `(uint8_t)` of a value above 255 wraps to dark instead of saturating. Clamp first; this bit the colormap tint path once lights exceeded 1.0.
- **`RD_TEXTUREMODE_AFFINE` is 0,** so many faces are "affine". Don't use the texture mode (or the `0x20000` triangle flag) to detect sky. Use `rdProcEntry.k1SkyScale`.
- **`rdProcEntry`s come from `rdCache_GetProcEntry`.** Initialize any new field there; entries are reused and qsorted by value.
- **Original horizon sky** is screen-space (2.5D): it slides against geometry and repeats at wide FOV. The port's default FOV is 90° *vertical* (`r_fovIsVertical`), which is ~116° horizontal at 16:10. The per-pixel sky fixes this. Ceiling skies were always 3D-correct.
- **Cog symbol tables:** a script's table has the hash table; instance copies (`pCog->pSymbolTable`) don't. Look a name up in `pCog->pScript->pSymbolTable`, then index the instance table by the same id. Symbol ids ≥ 0x100 refer to the global table.
- **Weapon `*0` models (`kyw0.3do` etc.) include the player's hand.** Pickup models come from item templates' cogs. Fists have no pickup; use the view model with no mesh hiding.
- **The POV pass is skipped in the idle third-person camera.** Anything drawn "with the weapon" must hook `jkGame` after `jkPlayer_DrawPov()`, not inside it.
- **stdControl rewrites `stdControl_bControllerEscapeKey_last` every poll.** Keep your own edge latches for new buttons.
- **SDL doesn't deliver the Shield pad's Back as a gamepad button.** It's handled in Java (`SDLActivity.handleKeyEvent`).
- **GUI slider track bitmaps are ~300 px wide.** A slider rect narrower than that cuts the track off.
- **The multiplayer character preview** (`jkGuiBuildMulti_bRendering`) needs scene alpha, so it keeps a non-HDR format. R11G11B10F has no alpha.
- **The 2D buffer height:** a 960-line buffer stretched to 1080 or 1200 lines made the HUD 2.25× with uneven pixels. With integer scaling the buffers are window-sized.

### Process

- Measure on the device before and after each optimization. The owner sends logs; compare like-for-like views (same level and spot, vsync off).
- Ship one experiment per build when possible, so a regression points at one change.
- When the owner reports a visual problem, first decide whether it's our regression or original engine behavior. Check `git log master..HEAD -- <file>`. Then explain which before changing the look.

## 7. NVidia Shield Tablet Hardware Optimization Guide

1. See `docs/ShieldOptimization.md`.

## 8. Open work (as of build 2u)

1. **Waiting on owner feedback:** HDR lights (2r–2t) and the per-pixel sky's scale on Sulon (2u). Possible follow-up: fade the sky texture near the zenith.
2. **Performance, in priority order:**
   1. UI/HUD pass (2.2 ms GPU + ~2 ms CPU): draw the HUD directly, or fold it into the combine.
   2. Scene shader (~9 ms): specialized variants, skip the unconditional `texEmiss` fetch and glow fetches when unused, avoid the glow MRT write for non-glowing draws. First measure fill-bound vs not, and overdraw.
   3. Bloom: fewer levels, ¼-resolution start, merged prefilter.
   4. CPU weapon draw (~1.9 ms) once the GPU is faster.
3. **Auto exposure** (optional, off by default): computed on the GPU from the smallest bloom level.
4. **SAO ambient occlusion** per the plan in the rendering doc. It replaces the old SSAO: off by default, Medium/Strong settings, half resolution, depth-only, works with MSAA.
5. **Controls polish:** auto-migrate old bindings, tune the wheel hold time, optional Dishonored-style layout.
6. **Defaults:** decide release defaults. Single-pass combine is off by default, so HDR and the new bloom are inactive on a fresh install.
7. **A "Classic" preset** that restores the original look (HDR off, original sky, etc.).
8. **Before release:** remove temporary diagnostics (input logging, glow diagnostic, pickup-map logging), do a docs pass, merge `k1-render-build2b` → `master`, and tag `v*` to publish.


