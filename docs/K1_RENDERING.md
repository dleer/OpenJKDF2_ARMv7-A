# Rendering on the NVIDIA Shield Tablet K1

This fork targets one device: the NVIDIA Shield Tablet K1 (Tegra K1, Android 7.0, 32-bit ARMv7), often played on a TV in console mode at full 1920×1080. This document describes how the renderer works, what was changed for the K1, and why each change suits that hardware. Timings are from the in-game profiler (*Setup → Display → Advanced → Show performance timings*) in the first area of Nar Shaddaa with vsync off.

## The hardware, and what it means for rendering

| Tegra K1 (T124) | Consequence |
|---|---|
| 4× Cortex-A15 @ 2.2 GHz, 32-bit ARMv7 (VFPv4, NEON, hardware divide) | The engine runs on one core; per-frame CPU work must stay well under 16.7 ms. Code is compiled for the A15 (`-march=armv7ve -mfpu=neon-vfpv4 -mtune=cortex-a15`). |
| GK20A GPU: 1 Kepler SMX, 192 CUDA cores, ~850 MHz | Plenty of shader ALU for a 1998 game. |
| 4 color ROPs (4 pixels/clock), 8 bilinear texture fetches/clock | Full-screen passes at 1920×1080 cost ~0.6 ms each in fill alone; every extra full-screen layer counts. |
| 64-bit LPDDR3, ~14.9 GB/s shared by CPU and GPU | Memory traffic is the scarce resource; copies, uploads and extra render targets all compete with the GPU. |
| 128 KB GPU L2 | Too small to hold a 1080p render target; every pass goes to DRAM. |
| Immediate-mode renderer with color and depth compression (not a tiler) | Full clears and fully overwritten targets stay compressed and cheap; `glInvalidateFramebuffer` avoids writing back data that is no longer needed. |
| OpenGL ES 3.2, driver 361.00 | GLSL ES 3.20 (texture gather, sample masks), MSAA, anisotropic filtering, timer queries. |

Two lessons came out of profiling. First, the game itself (logic, visibility, geometry) costs only 4–5 ms of CPU per frame. Most of the original slowness came from how this port handled the 2D HUD layer and the palette, not from the 1997 engine. Second, once that was fixed, the GPU and CPU each take about 13–15 ms per frame, so both matter.

## How a frame is drawn

1. **Game logic** (`sithUpdate`): physics, AI, COG scripts, sound. CPU only.
2. **3D scene** (`sithDrawScene`): JK's renderer does visibility, transforms, clipping and lighting on the CPU (the original 1997 design), then hands triangles to `std3D_DrawRenderList`, which issues GL draw calls into the **scene framebuffer**:
   - color (RGBA8, or RGB10_A2 with *10-bit scene color*),
   - glow (FP16, or RGBA8 with *8-bit glow buffer*): the parts of textures that glow in the dark (lamps, screens, lights),
   - depth/stencil,
   - plus position and normal targets when SSAO is on.

   With MSAA on, the scene renders into multisampled versions of these buffers instead.
3. **First-person weapon** (`jkPlayer_DrawPov`): drawn into the same scene buffers after a depth clear.
4. **HUD and text**: the original game draws its 2D HUD, inventory and messages in software into an 8-bit, screen-sized **menu buffer**. On this port some HUD pieces are drawn by the GPU instead (`jkHud_DrawGPU`). The automap and target circles go into a separate 8-bit **overlay buffer**.
5. **Composite** (`std3D_DrawSceneFbo`): the scene color and glow are combined onto the screen with gamma, plus bloom and SSAO if enabled.
6. **Presentation** (`std3D_DrawMenu`): the menu buffer is uploaded as a texture and drawn over the scene through the palette, then the GPU-drawn HUD and the overlay buffer (if in use).
7. **Swap.**

## What was changed for the K1, and why

### Palette textures converted to true color (biggest GPU win)

JK's textures are 8-bit indices into a 256-color palette, with a light table that maps each color to 64 darker versions. With *Texture filtering* on, the original port filtered these in the fragment shader: per pixel it fetched 4 texel indices, looked each up in the palette, looked each up in the light table and the palette again for the glow, then blended. That is about 13 dependent texture fetches per pixel, and on GLSL ES 3.00 the 4-index gather was emulated with 4 separate fetches.

Now each paletted texture is converted once, when it is first used:
- an RGBA8 copy of the texture (alpha 0 for palette index 0, used only by see-through materials);
- glow maps holding the light-table color at the darkest light rows the shader uses (rows 0 and 10), created only when a texture has colors that can actually glow;
- full mipmap chains, and optional anisotropic filtering.

The shader then does one hardware-filtered fetch for the color and two for the glow. The result matches the old filtered path up close, and mipmaps remove distant shimmer.

- **K1 relevance:** it trades per-pixel ALU and dependent fetches for memory. Texture fetches are cheap when they hit the texture cache, and mipmapped textures do. Anisotropic filtering measured as free in testing (8.0 ms scene at off, 4× and 16×).
- **Measured:** GPU scene time fell from 13.2 ms to 8.0 ms.
- **Unchanged:** with *Texture filtering* off, the original crisp palette path is used.

### GLSL ES version follows the context

Shaders compile as GLSL ES 3.20 on the K1 (3.10 or 3.00 on older drivers). Version 3.10 makes `textureGather` available, which speeds up the remaining palette-filtered cases. Version 3.20 adds `gl_SampleMask`, used for MSAA alpha to coverage. CI validates every shader at all three versions.

### The 2D layers (the biggest CPU wins)

The menu and overlay buffers are screen-sized: 1920×1080 bytes, about 2 MB each. The original port treated them as if they were 640×480:

- **Fill and copy routines walked the buffers column by column**, touching a new cache line for every byte. Clearing one buffer took ~6–7 ms on the A15, and this happened twice per frame. Both routines now work row by row (`memset`/`memcpy` for plain copies). The copy routine (used for every font glyph and HUD sprite) also stopped rebuilding two SDL palettes with a memory allocation on every call; those palettes are never used for raw 8-bit copies.
- **The overlay buffer** only holds the automap and target circles, yet it was cleared, uploaded and drawn every frame. Now that happens only when something was drawn into it.
- **The menu buffer upload** sent all 2 MB to the GPU every frame. Now:
  - the buffer is split into 16-row bands, and only bands with content now, or that had it last time, are uploaded;
  - every fill, copy and line drawn into the buffer marks the bands it touches, so the game knows what changed without scanning 2 MB per frame (menus still scan, because their GUI code writes pixels directly);
  - the per-frame clear only touches bands that had content;
  - uploads rotate through three textures, so the driver never waits for the GPU to finish reading last frame's copy.
- **K1 relevance:** CPU and GPU share 14.9 GB/s. Writing, scanning and uploading 2 MB buffers several times a frame wasted CPU time and also took memory bandwidth from the GPU.
- **Measured:** frame prep + HUD went from 14.3 ms to ~0.7 ms of CPU, presentation from 5.2 ms to ~2.4 ms, and GPU UI time from 4.0 ms to 1.2 ms.

### Integer scaling of menus and HUD

The 2D art is drawn for 640×480. At 1080p the natural scale is 2.25×, which makes every fourth source pixel one screen pixel wider or taller than its neighbours: text and HUD edges look uneven and shimmer as things move. With *Integer menu and HUD scaling* on (default):

- menus are drawn at the largest whole-number scale that fits (`Window_GetMenuRect`: 2× = 1280×960 at 1080p, centred), and touch/mouse coordinates use the same rectangle;
- the in-game 2D buffer (HUD, messages, overlay) is created at the window size instead of 960 lines tall (`stdDisplay_SetMode`, `jkMain_FixRes`). At 1080p the 960-line buffer was stretched by 1.125×, so a 2× HUD actually landed at 2.25× with uneven pixels;
- the GPU HUD scale (`jkPlayer_hudScale`) is rounded to a whole number when settings are loaded or saved (`jkPlayer_K1_SnapHudScale`), and the full-screen classic HUD path in `std3D_DrawMenu` floors its 2.25× to 2×, including the message text scale.

Each source pixel becomes an exact 2×2 block. Sampling is nearest-neighbour, so this costs nothing extra; the smaller menu quad actually touches ~20% fewer pixels than the full-height one.

### Scene buffer formats and the composite

- ***Single-pass combine***: the original composite drew the scene color and the glow as two blended full-screen passes. The single-pass version reads both in one shader and writes the screen once. This saves one full-screen read-modify-write: ~0.6 ms of GPU post time.
- ***10-bit scene color*** (RGB10_A2) keeps 32 bits per pixel, so it costs the same bandwidth as RGBA8 and stays compression-friendly, but has 4× finer steps for less banding when gamma is raised. Lower color depths (16-bit) were deliberately avoided: the K1 does not dither them, which causes the banding seen in many Unity games on this tablet.
- ***Dither final image***: a cheap arithmetic ordered dither after gamma.
- ***8-bit glow buffer***: with bloom off the glow is clamped to 0–1 anyway, so RGBA8 is enough and saves 4 bytes per pixel. It is used automatically under MSAA.
- **Discarding unneeded data:** after compositing, the scene's depth/stencil is discarded with `glInvalidateFramebuffer`, so the driver doesn't write it back to memory. This is cheap on an immediate-mode GPU with compression and saves bandwidth.

### MSAA and alpha to coverage

- **How it works:** with MSAA on, the scene renders into a shared multisampled color + glow + depth set (one set, since it is consumed within the frame). Before the composite, a hardware blit resolves it into the normal scene textures, so bloom, the combine and everything after work unchanged. Then the multisampled data is discarded (`glInvalidateFramebuffer`).
- **K1 relevance:** Kepler's color and depth compression works best with MSAA, because most pixels have identical samples. Shading still runs once per pixel.
- **Measured:** 2× costs about +1.2 ms of scene and +1.3 ms of resolve; 4× costs about +2.2 ms and +1.4 ms.
- **The blit resolve is kept on purpose:** resolving inside the combine shader would need 8 sample fetches per pixel, which is likely slower on the K1's texture units than the compression-aware blit.
- **SSAO** reads per-pixel depth and normals, which don't resolve meaningfully, so MSAA and SSAO are mutually exclusive.
- ***MSAA alpha to coverage*** gives see-through textures (grates, fences, railings) smooth edges. The texture's alpha, sharpened to about one pixel, picks how many samples a fragment covers (`gl_SampleMask`), and the covered samples are drawn opaque with the edge color un-mixed from palette color 0. Translucent surfaces (water, glass) are not affected.

### Driver overhead

- **GL debug output** (`KHR_debug`) is off by default, because it makes the driver do extra work on every call. Set the global setting `Window_bGlDebug` to 1 to turn it on while hunting GL errors.
- ***Skip GL error checking*** requests a `KHR_no_error` context, so the driver can skip per-call validation. The engine runs without GL errors, so this is safe, but it is optional.

### CPU code generation

- **A15 instructions:** native code is compiled for the Cortex-A15 generation: VFPv4 with fused multiply-add, NEON, and hardware integer divide. These are common in transform and lighting code. The code still runs on any newer ARM core that can run 32-bit apps. CI checks the instructions are actually present in the binary.
- **ARM vs Thumb-2:** ARM and Thumb-2 builds measured the same, so the build uses ARM.

## What remains (latest measurements)

Baseline with filtering on, no MSAA: about 14.3 ms per frame (70 fps, vsync off).

- **GPU:** scene 8.5, post 3.3, UI 1.2 ms.
- **CPU:** logic 1.4–3, 3D 3.5–4 (of which render-list submission 2–2.7), weapon 1.4–1.8, presentation ~2.4, composite 1–2 ms. Part of the composite and swap time is waiting on the GPU or display, not work.

Next targets are render-list submission, the weapon draw, and presentation. Bloom and SSAO are still the original, expensive implementations; cheaper K1-oriented versions are planned (below).

## HDR lighting and bloom (build 2o, first stage)

*Implemented:* with *HDR lighting* on (Advanced, needs the single-pass combine, default on), the scene color buffer is R11G11B10F instead of RGBA8/RGB10_A2, so additive effects (saber, bolts, explosions, glows) add up past 1.0 instead of clipping. The combine sums scene and glow in linear light, adds bloom, then applies a highlight-only shoulder (identity below 0.8 of full brightness, applied to the brightest channel so hue and saturation are kept) before gamma and dither. If the driver can't render to R11G11B10F, the buffer falls back to RGBA8 and HDR switches itself off (logged). The multiplayer character preview keeps the old format because it needs scene alpha.

*Bloom* (*Enable Bloom* on the Display page) now runs inside the single-pass combine whenever SSAO is off: a prefilter to half resolution (all of the glow, plus the part of the scene above 0.9 with a soft knee), a dual-filter downsample chain to 1/32 resolution and an additive upsample back, all in R11G11B10F (RGBA16F fallback). About 13 bilinear fetches per output pixel at half resolution and below, replacing the original full-resolution 48-tap blurs and five full-screen blends. With SSAO on, the original composite and bloom are still used.

*Measured (build 2o, 1920×1200, first area):* R11G11B10F scene cost the same as RGB10_A2 (GPU scene 7.8 vs 7.8 ms, and 10.3 vs 10.5 in a heavier view), so HDR range is free on the K1. The first bloom version cost ~5.4 ms of post (7.8–8.4 vs 2.4–3.3 ms without), and the FP16 glow buffer it needs added ~0.9 ms of scene time. Build 2p cuts both: glow in R11G11B10F when HDR is on (half the bytes of FP16), the prefilter reads the full-resolution scene once per output pixel instead of four times, and the upsample writes separate textures instead of float-blending in place. The profiler now shows bloom separately (`post X(bl Y)`).

*HDR lights (build 2r):* with the HDR buffer active, the lighting code keeps intensities up to 2.0 instead of clamping at 1.0 (`rdroid_k1LightCeiling`, set per frame in `std3D_StartScene`): dynamic lights summed per world vertex (`sithRender`), static + dynamic light in clipping (`rdPrimit3`), model vertex lighting (`rdLight`) and the final scaling in `rdCache`. In 2r the 8-bit vertex color still saturated at 1.0 and the shader multiplied by the float light level above 1.0. That broke interpolation: a corner at 1.6 next to one at 0.6 blended wrong, and differently in each triangle, so quads showed a darker triangle along their diagonal. Since build 2t, under HDR `rdCache` stores the vertex color at half scale (0..510 to 0..255) and the shader doubles it, so light interpolates linearly up to 2.0. The cost is one bit of vertex color precision, invisible because the color is interpolated in float across the triangle. `std3D_K1_DrawSceneRect` (wheel backgrounds) halves its colors to match. Areas lit by several lights, or a static light plus a saber, blaster bolt or explosion, now get brighter than the texture's own color and are rolled off by the highlight curve. With HDR off the ceiling stays 1.0 and nothing changes.

*HDR lights, consistency fix (build 2s):* in 2r some faces still stopped at 1.0 and looked darker than their neighbors. These were faces lit flat rather than per vertex. The world renderer turns a face whose vertices all have the same light into a flat-lit face (an old software-renderer shortcut), and a face in a sector with full ambient light into a fully lit one. `rdCache` still clamped flat light to 1.0. Now:

- Flat light (`RD_LIGHTMODE_NOTLIT`/`DIFFUSE` in `rdCache`) uses the same ceiling as per-vertex light.
- Under HDR, `sithRender` keeps per-vertex faces in fully lit sectors per-vertex, in both surface paths, so lights add above 1.0 there too.
- `rdLight_CalcFaceIntensity` stops adding lights at the ceiling, not at 1.0.
- Sector tint colormaps clamp before the 8-bit cast. Before this, light above 1.0 in a tinted sector wrapped around to dark.

*Bloom strength* (Advanced): Subtle / Soft / Medium / Strong / Intense = 0.5× to 2× (default Medium). Measured cost of the bloom chain: ~3.8 ms at 1920×1200 even after moving it to a static quad, so the cost isn't buffer uploads; build 2r also tells the driver each target's old contents can be discarded. If it stays at ~3.8 ms the next test is fewer levels (cost may be per pass rather than per pixel).

*Not yet:* auto exposure.

*To measure on the device:* `GPU scene` with HDR on vs off (R11G11B10F vs RGB10_A2), `GPU post` with bloom on vs off, and banding in bright gradients (R11G11B10F has fewer bits than RGB10_A2 above half brightness).


## Horizon sky per pixel (build 2u)

Levels such as *Return Home to Sulon* use a "horizon sky". The original renderer painted the sky texture flat across the screen. It scrolled the texture with the camera's yaw and pitch (`sithRenderSky_HorizonFaceToPlane`) and mapped it linearly in screen space. That is a 2.5D trick: the sky slid against the level geometry as you turned. At wide fields of view the flat mapping ran out and the texture repeated in visible stripes. The port's default 90° vertical field of view is about 116° horizontal at 16:10 and 121° at 16:9, against 90° at 4:3 originally.

With the GL renderer the sky is now computed per pixel:

- `sithRenderSky` stores only the texture offsets in the vertices. It sets `rdProcEntry.k1SkyScale` = pixels per revolution / 2π, in texels per radian.
- `rdCache` marks sky vertices with a negative light level carrying that scale divided by the texture width.
- The scene shader rebuilds each sky pixel's view direction from its canvas position, the camera's focal length and the camera rotation (`k1SkyCam`, `k1SkyRot`).
- Yaw and elevation of that direction scroll the texture at the level's own rate, so the sky is fixed to the world like a skybox. Turning at the screen center scrolls exactly as before.
- Yaw is measured relative to the camera's heading, so the 360° wrap falls behind the camera and never causes a mip seam.

**What changes in the look:** the sky's on-screen scale now follows pixels per revolution in both directions. The original drew it at the horizon distance per pixel instead. Where a level's two values disagree, the sky looks somewhat larger or smaller than before. Looking almost straight up, the texture converges toward a point, as any cylinder-style sky does. Ceiling skies (for example *Canyon Oasis*) were already projected in 3D and are unchanged. The cost is a handful of math instructions on sky pixels only.

## Planned: HDR lighting and bloom (design notes)

The current bloom blurs the 16-bit float glow buffer at full resolution with 48 taps per pixel, then blurs three smaller levels the same way and adds all five layers back with five blended full-screen passes. That is roughly 100 million texture reads and well over 100 MB of memory traffic per 1080p frame, which the K1's shared 14.9 GB/s bus can't afford. It will be replaced by HDR lighting with a cheap bloom.

**Scene format: R11G11B10F (chosen).** A packed 32-bit float format, the desktop equivalent of the Xbox 360's FP10: real HDR range at the same bandwidth as RGBA8/RGB10A2, renderable and blendable since G80, and on NVIDIA hardware 32-bit formats normally render and blend at full rate (64-bit FP16 at half rate). The scene doesn't need alpha (the composite already ignores it). Overlapping additive effects (saber, bolts, explosions, Force lightning) blend exactly, with no clipping. To confirm on the device first: the scene pass timed with RGB10A2 vs R11G11B10F, with and without MSAA.

**Fallback if R11G11B10F turns out slow on the K1: Half-Life 2 style "integer HDR".** Each surface shader applies exposure and the tone curve before writing to the existing 10-bit buffer: no extra bandwidth, MSAA unchanged; only stacked additive glows clip a little. The shader, bloom and exposure code is the same either way, so the choice is just the buffer format plus where the curve is applied.

**Design:**

- **Unclipped lighting:** the scene shader sums sector light, dynamic lights and glow without clamping at 1.0.
- **Tone curve on highlights only:** identity up to about 80% brightness, so normal scenes keep the original look; above that a smooth shoulder that keeps hue. Applied in the single-pass combine (R11G11B10F) or in the scene shader (fallback).
- **Bloom from what is actually bright:** a bright-pass while downsampling to half resolution, then a dual-filter (Kawase) ladder: about 4–5 taps per pixel down, 8 up, using `textureGather` where it saves fetches; stored in R11G11B10F; added inside the single-pass combine (no separate full-screen passes).
- **Auto exposure (optional, off by default):** a small compute pass (ES 3.1) averages luminance from the smallest bloom level into a 1×1 texture that the combine reads, so the CPU never waits on the GPU. It adapts over about a second (faster toward brighter), and its range is clamped so it can't override the game's intended lighting.
- **Settings:** HDR lighting on/off (off = the original clipped look), Bloom off/low/medium/high, Auto exposure on/off.
- **Expected cost:** about 1.5–2.5 ms at 1080p with everything on, against well over 10 ms for the current bloom.
- **Checks:** profiler zones for bloom and exposure; the same screenshots (dark corridor, bright exterior, saber close-up, explosion) with HDR on and off, to confirm normal-brightness scenes are unchanged; log whether the driver exposes framebuffer fetch (it would allow blending in HDR into a compact format).

**Not useful on the K1:** HDR output to the TV (the K1's HDMI and Android 7 have no HDR10 path; output stays SDR); FP16 scene buffers (double the bandwidth); `mediump` for speed (Kepler has no double-rate FP16 arithmetic; that arrived with the Tegra X1).

## Planned: ambient occlusion (SAO)

The current SSAO makes the scene pass write two extra full-resolution 16-bit float buffers (normals and positions), computes occlusion at full resolution, blurs it with 42 taps and mixes it in a separate full-screen pass. The extra scene outputs are its biggest cost and the reason it can't run with MSAA. It will be replaced even if the new version is left off.

**Method: Scalable Ambient Occlusion (McGuire et al. 2012).** Chosen over the alternatives (depth-only hemisphere SSAO, volumetric obscurance, HBAO/HBAO+, GTAO, baked per-vertex AO) because it needs only depth, reads a small depth mip pyramid so wide-radius samples stay in the K1's 128 KB L2, and gives a large radius for few samples. GTAO-class quality needs temporal accumulation; baked vertex AO looks blotchy on JK's large faces.

**Design:**

- **Input:** the world's depth before the first-person weapon is drawn (the weapon pass clears depth), so the gun never receives or casts occlusion. With MSAA, one sample of the multisampled depth.
- **Depth pyramid:** linearised depth at half resolution plus a few mip levels.
- **Occlusion:** half resolution (960×540 at 1080p), about 8–11 samples on a spiral, normals reconstructed from depth, a world-space radius of about a metre so it is clearly visible in JK's architecture.
- **Artifact control:** a depth-range cutoff and fade with distance (no dark halos), a small bias (no greying of flat surfaces at grazing angles), a fixed per-pixel rotation pattern plus blur (no crawling, no temporal ghosting).
- **Blur and upsample:** a two-pass depth-aware blur at half resolution; depth-aware upsample inside the single-pass combine (no separate mix pass).
- **Applied to ambient light only:** occlusion scales the non-emissive part of the image, so light sources, glow, sabers and HDR highlights stay bright; it doesn't make bright areas muddy.
- **Settings:** Ambient occlusion Off (default) / Medium / Strong, with Strong clearly visible.
- **Expected cost:** about 1.5–2.5 ms at 1080p; the scene pass returns to writing only color (and glow), which also speeds up frames with occlusion off.
- **Order:** after HDR and bloom. Measured on the device before choosing defaults.
- **Optional later:** temporal reuse (camera reprojection of the static world) to cut samples, at the cost of faint trails behind moving objects; analytic contact shading under characters (a few spheres per actor evaluated in the scene shader).


## Reading the profiler

With *Show performance timings* on, five lines appear on screen and in `adb logcat` every second:

- `GPU scene / post / ui`: GPU time for the 3D scene, the composite (and MSAA resolve, bloom, SSAO), and everything drawn after it, measured with timer queries.
- `CPU logic (snd ai phys cog misc) prep`: game logic, then frame preparation.
- `CPU 3D (vis lit sect thing sub(gl) misc) pov`:
  - `vis`: visible-sector search;
  - `lit`: lights;
  - `sect`: level geometry;
  - `thing`: models and sprites;
  - `sub`: render-list submission, with `gl` the GL calls themselves;
  - `pov`: the first-person weapon.
- `CPU hud comp pres(up ui) ev swap oth`:
  - `hud`: software HUD;
  - `comp`: composite;
  - `pres`: presentation, with `up` the HUD texture upload and `ui` the GPU-drawn HUD;
  - `ev`: input events;
  - `swap`: buffer swap;
  - `oth`: anything else.

  The line ends with frame time and draw statistics.
- The tag list shows the active options, e.g. `1pass 10bit dither glow8 filt msaa4 a2c af16`.

Each value is the average milliseconds per frame over the last second. The zones are nested, and each reports its own time excluding nested zones, so the CPU numbers add up to the frame time.
