// Added (K1 port): built-in CPU frame profiler. See Platform/k1Prof.h.

#include "Platform/k1Prof.h"
#include "World/jkPlayer.h"
#include "Main/jkDev.h"
#include "stdPlatform.h"
#include "jk.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define K1PROF_MAX_DEPTH 16

int K1Prof_bActive = 0;
uint32_t K1Prof_aCounters[K1PC_COUNT];

static uint64_t K1Prof_aSelfNs[K1P_COUNT];
static uint32_t K1Prof_aCalls[K1P_COUNT];
static uint64_t K1Prof_aCounterSums[K1PC_COUNT];
static int K1Prof_aStack[K1PROF_MAX_DEPTH];
static int K1Prof_depth = 0;   // K1Prof_aStack[0] is always K1P_OTHER
static int K1Prof_overflow = 0; // pushes beyond K1PROF_MAX_DEPTH, still to be popped
static uint64_t K1Prof_lastNs = 0;
static uint64_t K1Prof_periodStartNs = 0;
static uint64_t K1Prof_frameStartNs = 0;
static uint64_t K1Prof_frameMaxNs = 0;
static uint32_t K1Prof_periodFrames = 0;
static uint32_t K1Prof_unbalanced = 0;

static inline uint64_t K1Prof_NowNs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void K1Prof_ResetPeriod(uint64_t nowNs)
{
    memset(K1Prof_aSelfNs, 0, sizeof(K1Prof_aSelfNs));
    memset(K1Prof_aCalls, 0, sizeof(K1Prof_aCalls));
    memset(K1Prof_aCounterSums, 0, sizeof(K1Prof_aCounterSums));
    K1Prof_periodStartNs = nowNs;
    K1Prof_frameMaxNs = 0;
    K1Prof_periodFrames = 0;
    K1Prof_unbalanced = 0;
}

void K1Prof_PushImpl(int zone)
{
    uint64_t nowNs = K1Prof_NowNs();
    K1Prof_aSelfNs[K1Prof_aStack[K1Prof_depth]] += nowNs - K1Prof_lastNs;
    K1Prof_lastNs = nowNs;
    if (K1Prof_depth + 1 >= K1PROF_MAX_DEPTH) {
        K1Prof_overflow++; // keep charging the current zone
        return;
    }
    K1Prof_aStack[++K1Prof_depth] = zone;
    K1Prof_aCalls[zone]++;
}

void K1Prof_PopImpl(void)
{
    if (K1Prof_overflow) {
        K1Prof_overflow--;
        return;
    }
    if (K1Prof_depth <= 0) {
        // A zone opened before profiling was switched on; ignore its end.
        K1Prof_unbalanced++;
        return;
    }
    uint64_t nowNs = K1Prof_NowNs();
    K1Prof_aSelfNs[K1Prof_aStack[K1Prof_depth]] += nowNs - K1Prof_lastNs;
    K1Prof_lastNs = nowNs;
    K1Prof_depth--;
}

static double K1Prof_Ms(int zone)
{
    return (double)K1Prof_aSelfNs[zone] / 1000000.0 / (double)K1Prof_periodFrames;
}

static void K1Prof_Report(uint64_t periodNs)
{
    double frameMs = (double)periodNs / 1000000.0 / (double)K1Prof_periodFrames;
    double logicMs = K1Prof_Ms(K1P_LOGIC) + K1Prof_Ms(K1P_SOUND) + K1Prof_Ms(K1P_AI) + K1Prof_Ms(K1P_PHYS) + K1Prof_Ms(K1P_COG);
    double worldMs = K1Prof_Ms(K1P_WORLD) + K1Prof_Ms(K1P_VIS) + K1Prof_Ms(K1P_LIGHTS) + K1Prof_Ms(K1P_SECTORS) + K1Prof_Ms(K1P_THINGS) + K1Prof_Ms(K1P_GL) + K1Prof_Ms(K1P_GLDRAW);
    double flushes = (double)K1Prof_aCounterSums[K1PC_FLUSHES] / (double)K1Prof_periodFrames;
    double verts = (double)K1Prof_aCounterSums[K1PC_VERTS] / (double)K1Prof_periodFrames;

    // The on-screen log holds 127 characters per line, so split it in three.
    char line1[128], line2[128], line3[128];
    snprintf(line1, sizeof(line1),
             "CPU logic %.1f (snd %.1f ai %.1f phys %.1f cog %.1f misc %.1f) prep %.1f",
             logicMs, K1Prof_Ms(K1P_SOUND), K1Prof_Ms(K1P_AI), K1Prof_Ms(K1P_PHYS), K1Prof_Ms(K1P_COG), K1Prof_Ms(K1P_LOGIC),
             K1Prof_Ms(K1P_PREP));
    snprintf(line2, sizeof(line2),
             "CPU 3D %.1f (vis %.1f lit %.1f sect %.1f thing %.1f sub %.1f(gl %.1f) misc %.1f) pov %.1f",
             worldMs, K1Prof_Ms(K1P_VIS), K1Prof_Ms(K1P_LIGHTS), K1Prof_Ms(K1P_SECTORS), K1Prof_Ms(K1P_THINGS),
             K1Prof_Ms(K1P_GL) + K1Prof_Ms(K1P_GLDRAW), K1Prof_Ms(K1P_GLDRAW), K1Prof_Ms(K1P_WORLD),
             K1Prof_Ms(K1P_POV));
    snprintf(line3, sizeof(line3),
             "CPU hud %.1f comp %.1f pres %.1f(up %.1f ui %.1f) ev %.1f swap %.1f oth %.1f | %.1f ms (max %.1f) | %.0f fl %.0f vtx",
             K1Prof_Ms(K1P_HUD), K1Prof_Ms(K1P_COMPOSITE),
             K1Prof_Ms(K1P_PRESENT) + K1Prof_Ms(K1P_HUDUP) + K1Prof_Ms(K1P_UILIST), K1Prof_Ms(K1P_HUDUP), K1Prof_Ms(K1P_UILIST),
             K1Prof_Ms(K1P_EVENTS), K1Prof_Ms(K1P_SWAP), K1Prof_Ms(K1P_OTHER),
             frameMs, (double)K1Prof_frameMaxNs / 1000000.0, flushes, verts);

    stdPlatform_Printf("k1prof: %s | %s | %s | frames %u unbalanced %u\n", line1, line2, line3,
                       (unsigned)K1Prof_periodFrames, (unsigned)K1Prof_unbalanced);
    jkDev_sub_41FC40(102, line1);
    jkDev_sub_41FC40(103, line2);
    jkDev_sub_41FC40(104, line3);
}

// Called once per presented frame, right after the buffer swap.
void K1Prof_FrameEnd(void)
{
#ifdef QOL_IMPROVEMENTS
    int bWanted = jkPlayer_bShowGpuTimings;
#else
    int bWanted = 0;
#endif

    if (!bWanted) {
        K1Prof_bActive = 0;
        return;
    }

    uint64_t nowNs = K1Prof_NowNs();
    if (!K1Prof_bActive) {
        // Start fresh: whatever zones are open now were opened while off.
        K1Prof_bActive = 1;
        K1Prof_depth = 0;
        K1Prof_overflow = 0;
        K1Prof_aStack[0] = K1P_OTHER;
        K1Prof_lastNs = nowNs;
        K1Prof_frameStartNs = nowNs;
        memset(K1Prof_aCounters, 0, sizeof(K1Prof_aCounters));
        K1Prof_ResetPeriod(nowNs);
        return;
    }

    K1Prof_aSelfNs[K1Prof_aStack[K1Prof_depth]] += nowNs - K1Prof_lastNs;
    K1Prof_lastNs = nowNs;

    uint64_t frameNs = nowNs - K1Prof_frameStartNs;
    if (frameNs > K1Prof_frameMaxNs) K1Prof_frameMaxNs = frameNs;
    K1Prof_frameStartNs = nowNs;
    K1Prof_periodFrames++;
    for (int i = 0; i < K1PC_COUNT; i++) {
        K1Prof_aCounterSums[i] += K1Prof_aCounters[i];
        K1Prof_aCounters[i] = 0;
    }

    uint64_t periodNs = nowNs - K1Prof_periodStartNs;
    if (periodNs >= 1000000000ull && K1Prof_periodFrames) {
        K1Prof_Report(periodNs);
        K1Prof_ResetPeriod(nowNs);
    }
}
