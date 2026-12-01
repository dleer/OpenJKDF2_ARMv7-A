#ifndef _K1PROF_H
#define _K1PROF_H

// Added (K1 port): a tiny built-in CPU profiler. Zones are nested; each zone
// records its *self* time (time spent in a child zone is charged to the child),
// so the zones of a frame add up to the whole frame. Results are averaged over
// one second and shown on screen and in the log when "Show GPU timings" is on.
// When that option is off every call is a single branch.

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum K1ProfZone
{
    K1P_OTHER = 0,  // anything not inside a zone (main loop, menu logic, ...)
    K1P_LOGIC,      // sithUpdate, minus the sub-zones below
    K1P_SOUND,      // sithSoundMixer_Update
    K1P_AI,         // sithAI_Process
    K1P_PHYS,       // sithSurface_Tick + sithThing_Update (+ MOTS tick)
    K1P_COG,        // sithEvent_Process + sithCog_ProcessCogs
    K1P_PREP,       // jkGame_Update up to the 3D scene (buffer clears, palette)
    K1P_WORLD,      // sithDrawScene, minus the sub-zones below
    K1P_VIS,        // visible-sector traversal
    K1P_LIGHTS,     // thing list + dynamic lights
    K1P_SECTORS,    // level geometry: transform, clip, light
    K1P_THINGS,     // models and sprites: transform, clip, light
    K1P_GL,         // std3D_DrawRenderList: the GL calls for the 3D scene
    K1P_POV,        // first-person weapon
    K1P_HUD,        // HUD, inventory, console, touch controls
    K1P_COMPOSITE,  // scene FBO -> window (composite / bloom / SSAO)
    K1P_PRESENT,    // menu/HUD overlay upload and draw, frame finish
    K1P_EVENTS,     // SDL event polling and input dispatch
    K1P_SWAP,       // SDL_GL_SwapWindow (waiting on GPU / vsync)
    K1P_HUDUP,      // menu/HUD buffer scan + upload (inside PRESENT)
    K1P_UILIST,     // GPU-drawn HUD/UI bitmaps (inside PRESENT)
    K1P_GLDRAW,     // std3D_DrawRenderList: the GL calls themselves (inside GL)
    K1P_COUNT
};

enum K1ProfCounter
{
    K1PC_FLUSHES = 0, // render-list flushes (each is one or more draw calls)
    K1PC_VERTS,       // vertices submitted
    K1PC_COUNT
};

extern int K1Prof_bActive;

void K1Prof_PushImpl(int zone);
void K1Prof_PopImpl(void);
void K1Prof_FrameEnd(void);

static inline void K1Prof_Push(int zone)
{
    if (K1Prof_bActive) K1Prof_PushImpl(zone);
}

static inline void K1Prof_Pop(void)
{
    if (K1Prof_bActive) K1Prof_PopImpl();
}

extern uint32_t K1Prof_aCounters[K1PC_COUNT];
static inline void K1Prof_Count(int counter, uint32_t n)
{
    if (K1Prof_bActive) K1Prof_aCounters[counter] += n;
}

#ifdef __cplusplus
}
#endif

#endif // _K1PROF_H
