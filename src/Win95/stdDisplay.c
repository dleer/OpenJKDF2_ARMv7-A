#include "stdDisplay.h"

#include "stdPlatform.h"
#include "jk.h"
#include "Win95/Video.h"
#include "Main/jkGame.h" // Added (K1): jkGame_isDDraw
#include "Win95/Window.h"
#include "General/stdColor.h"
#include "Gui/jkGUIRend.h"   // Added: PNG menu background support

void stdDisplay_SetGammaTable(int len, flex_d_t *table)
{
    stdDisplay_gammaTableLen = len;
    stdDisplay_paGammaTable = table;
}

uint8_t* stdDisplay_GetPalette()
{
    return (uint8_t*)stdDisplay_gammaPalette;
}

#ifndef SDL2_RENDER

#else
#include "SDL2_helper.h"
#include <assert.h>
#include <string.h>

// SDL3: indexed surfaces have no palette by default, and CreateSurfacePalette()
// replaces any existing palette rather than being idempotent -- reuse the
// existing one (created once at surface-creation time) on hot paths like blits.
static SDL_Palette* stdDisplay_GetOrCreateSurfacePalette(SDL_Surface* surface)
{
    SDL_Palette* palette = SDL_GetSurfacePalette(surface);
    if (!palette)
        palette = SDL_CreateSurfacePalette(surface);
    return palette;
}

uint32_t Video_menuTexId = 0;
// Added (K1 port): ring of menu/HUD textures, uploaded round-robin each frame
#define STDDISPLAY_MENU_TEX_RING 3
static uint32_t stdDisplay_aMenuTexRing[STDDISPLAY_MENU_TEX_RING];
static int stdDisplay_menuTexRingIdx = 0;

uint32_t stdDisplay_NextMenuTexture(void)
{
    if (!stdDisplay_aMenuTexRing[0])
        return Video_menuTexId;
    stdDisplay_menuTexRingIdx = (stdDisplay_menuTexRingIdx + 1) % STDDISPLAY_MENU_TEX_RING;
    return stdDisplay_aMenuTexRing[stdDisplay_menuTexRingIdx];
}

// Added (K1 port): upload only the parts of the menu/HUD buffer that matter.
// The buffer is split into bands of rows. Index 0 is transparent (the menu
// shader discards it), so a band that is all 0 now, and was all 0 the last
// time this ring texture was filled, needs no upload. In-game that leaves just
// the HUD strips and message lines instead of the whole 2 MB screen.
#define STDDISPLAY_BAND_ROWS 16
#define STDDISPLAY_MAX_BANDS 512
static uint8_t stdDisplay_aBandHasContent[STDDISPLAY_MENU_TEX_RING][STDDISPLAY_MAX_BANDS];
// Which bands of the menu buffer itself hold anything. In-game, every write
// marks its rows (stdDisplay_MarkMenuRows), so the per-frame scan isn't needed;
// the marks are "trusted" from a clear done in-game until a menu (whose GUI
// code writes pixels directly) draws again.
static uint8_t stdDisplay_aBufBandHasContent[STDDISPLAY_MAX_BANDS];
static int stdDisplay_bBufBandsValid = 0; // marks trusted
static uint32_t stdDisplay_bufBandsW = 0, stdDisplay_bufBandsH = 0;

void stdDisplay_MarkMenuRows(tVBuffer* vbuf, int32_t y, int32_t h)
{
    if (vbuf != &Video_menuBuffer || h <= 0) return;
    if (y < 0) { h += y; y = 0; }
    if (h <= 0) return;
    int32_t b0 = y / STDDISPLAY_BAND_ROWS;
    int32_t b1 = (y + h - 1) / STDDISPLAY_BAND_ROWS;
    if (b1 >= STDDISPLAY_MAX_BANDS) b1 = STDDISPLAY_MAX_BANDS - 1;
    for (int32_t b = b0; b <= b1; b++)
        stdDisplay_aBufBandHasContent[b] = 1;
}

static int stdDisplay_RowsHaveContent(const uint8_t* pRow, uint32_t pitch, uint32_t width, uint32_t rows)
{
    for (uint32_t y = 0; y < rows; y++, pRow += pitch) {
        const uint32_t* p32 = (const uint32_t*)pRow;
        uint32_t words = width / 4, acc = 0;
        for (uint32_t i = 0; i < words; i++) {
            acc |= p32[i];
            if ((i & 63) == 63 && acc) return 1;
        }
        for (uint32_t i = words * 4; i < width; i++) acc |= pRow[i];
        if (acc) return 1;
    }
    return 0;
}

static void stdDisplay_MarkAllBands(void)
{
    memset(stdDisplay_aBandHasContent, 1, sizeof(stdDisplay_aBandHasContent));
}

void stdDisplay_UploadMenuTexture(void)
{
    Video_menuTexId = stdDisplay_NextMenuTexture();
    glBindTexture(GL_TEXTURE_2D, Video_menuTexId);

    const uint8_t* pPixels = (const uint8_t*)Video_menuBuffer.sdlSurface->pixels;
    uint32_t pitch = (uint32_t)Video_menuBuffer.sdlSurface->pitch;
    uint32_t width = Video_menuBuffer.format.width;
    uint32_t height = Video_menuBuffer.format.height;
    uint32_t numBands = (height + STDDISPLAY_BAND_ROWS - 1) / STDDISPLAY_BAND_ROWS;

    // In-game with trusted marks, the marks say which bands hold content and no
    // scan is needed. Anywhere else (menus), scan, and stop trusting the marks.
    int bUseMarks = stdDisplay_bBufBandsValid && jkGame_isDDraw
                    && width == stdDisplay_bufBandsW && height == stdDisplay_bufBandsH;
    if (!jkGame_isDDraw)
        stdDisplay_bBufBandsValid = 0;

    // Unusual sizes, or no ring: upload everything (the original behaviour)
    if (!stdDisplay_aMenuTexRing[0] || numBands > STDDISPLAY_MAX_BANDS || (pitch & 3) || ((uintptr_t)pPixels & 3)) {
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RED, GL_UNSIGNED_BYTE, pPixels);
        return;
    }

    uint8_t* pHad = stdDisplay_aBandHasContent[stdDisplay_menuTexRingIdx];
    glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)pitch);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    uint32_t runStart = 0, runLen = 0;
    for (uint32_t b = 0; b <= numBands; b++) {
        int bUpload = 0;
        if (b < numBands) {
            uint32_t y0 = b * STDDISPLAY_BAND_ROWS;
            uint32_t rows = (y0 + STDDISPLAY_BAND_ROWS > height) ? (height - y0) : STDDISPLAY_BAND_ROWS;
            int bHas = bUseMarks ? stdDisplay_aBufBandHasContent[b]
                                 : stdDisplay_RowsHaveContent(pPixels + (size_t)y0 * pitch, pitch, width, rows);
            bUpload = bHas || pHad[b];
            pHad[b] = (uint8_t)bHas;
            if (!bUseMarks) stdDisplay_aBufBandHasContent[b] = (uint8_t)bHas;
        }
        if (bUpload) {
            if (!runLen) runStart = b;
            runLen++;
            continue;
        }
        if (runLen) {
            uint32_t y0 = runStart * STDDISPLAY_BAND_ROWS;
            uint32_t y1 = (runStart + runLen) * STDDISPLAY_BAND_ROWS;
            if (y1 > height) y1 = height;
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, (GLint)y0, width, (GLsizei)(y1 - y0), GL_RED, GL_UNSIGNED_BYTE,
                            pPixels + (size_t)y0 * pitch);
            runLen = 0;
        }
    }

    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

}

// Added (K1 port): per-frame clear of the menu/HUD buffer. Bands that the last
// in-game scan found empty are still empty, so only the others are cleared.
void stdDisplay_ClearMenuBuffer(tVBuffer* vbuf, int fillColor)
{
    uint32_t height = vbuf ? vbuf->format.height : 0;
    uint32_t numBands = (height + STDDISPLAY_BAND_ROWS - 1) / STDDISPLAY_BAND_ROWS;
    if (vbuf != &Video_menuBuffer || fillColor != 0 || !vbuf->sdlSurface || numBands > STDDISPLAY_MAX_BANDS)
    {
        stdDisplay_VBufferFill(vbuf, fillColor, 0);
        stdDisplay_bBufBandsValid = 0;
        return;
    }
    uint8_t* pPixels = (uint8_t*)vbuf->sdlSurface->pixels;
    uint32_t pitch = (uint32_t)vbuf->sdlSurface->pitch;

    // First in-game frame (or size change): clear everything, then trust the marks
    if (!stdDisplay_bBufBandsValid || vbuf->format.width != stdDisplay_bufBandsW || height != stdDisplay_bufBandsH)
    {
        memset(pPixels, 0, (size_t)pitch * height);
        memset(stdDisplay_aBufBandHasContent, 0, sizeof(stdDisplay_aBufBandHasContent));
        stdDisplay_bBufBandsValid = 1;
        stdDisplay_bufBandsW = vbuf->format.width;
        stdDisplay_bufBandsH = height;
        return;
    }
    for (uint32_t b = 0; b < numBands; b++) {
        if (!stdDisplay_aBufBandHasContent[b]) continue;
        uint32_t y0 = b * STDDISPLAY_BAND_ROWS;
        uint32_t rows = (y0 + STDDISPLAY_BAND_ROWS > height) ? (height - y0) : STDDISPLAY_BAND_ROWS;
        memset(pPixels + (size_t)y0 * pitch, 0, (size_t)rows * pitch);
        stdDisplay_aBufBandHasContent[b] = 0;
    }
}
uint32_t Video_overlayTexId = 0;
rdColor24 stdDisplay_masterPalette[256];
int Video_bModeSet = 0;

int stdDisplay_Startup()
{
    stdDisplay_bStartup = 1;
    return 1;
}

int stdDisplay_FindClosestDevice(void* a)
{
    Video_dword_866D78 = 0;
    return 0;
}

int stdDisplay_Open(int a)
{
    stdDisplay_pCurDevice = &stdDisplay_aDisplayDevices[0];
    stdDisplay_bOpen = 1;
    return 1;
}

void stdDisplay_Close()
{
    stdDisplay_bOpen = 0;
}

int stdDisplay_FindClosestMode(render_pair *a1, struct StdVideoMode *render_surface, unsigned int numModes)
{
    Video_curMode = 0;
    stdDisplay_bPaged = 1;
    stdDisplay_bModeSet = 1;
    return 0;
}

int stdDisplay_SetMode(unsigned int modeIdx, const void *palette, int paged)
{
    uint32_t newW = Window_xSize;
    uint32_t newH = Window_ySize;

    //if (jkGame_isDDraw)
    {
        newW = (uint32_t)((flex_t)Window_xSize * ((480.0*2.0)/Window_ySize));
        newH = 480*2;
    }

    // Added (K1): integer scaling keeps the 2D buffers at the window size (see jkMain_FixRes)
    if (Window_bMenuIntegerScale) {
        newW = Window_xSize;
        newH = Window_ySize;
    }

    if (newW > Window_xSize)
    {
        newW = Window_xSize;
        newH = Window_ySize;
    }

    if (newW < 640)
        newW = 640;
    if (newH < 480)
        newH = 480;

    stdDisplay_pCurVideoMode = &Video_renderSurface[modeIdx];
    
    stdDisplay_pCurVideoMode->format.format.bpp = 8;
    stdDisplay_pCurVideoMode->format.rowWidth = newW;
    stdDisplay_pCurVideoMode->format.width = newW;
    stdDisplay_pCurVideoMode->format.height = newH;
    
    _memcpy(&Video_otherBuf.format, &stdDisplay_pCurVideoMode->format, sizeof(Video_otherBuf.format));
    _memcpy(&Video_menuBuffer.format, &stdDisplay_pCurVideoMode->format, sizeof(Video_menuBuffer.format));
    
    _memcpy(&Video_overlayMapBuffer.format, &stdDisplay_pCurVideoMode->format, sizeof(Video_overlayMapBuffer.format));
    

    if (Video_bModeSet)
    {
        glDeleteTextures(STDDISPLAY_MENU_TEX_RING, stdDisplay_aMenuTexRing);
        memset(stdDisplay_aMenuTexRing, 0, sizeof(stdDisplay_aMenuTexRing));
        Video_menuTexId = 0;
        glDeleteTextures(1, &Video_overlayTexId);
        if (Video_otherBuf.sdlSurface)
            SDL_DestroySurface(Video_otherBuf.sdlSurface);
        if (Video_menuBuffer.sdlSurface)
            SDL_DestroySurface(Video_menuBuffer.sdlSurface);
        if (Video_overlayMapBuffer.sdlSurface)
            SDL_DestroySurface(Video_overlayMapBuffer.sdlSurface);

        Video_otherBuf.sdlSurface = 0;
        Video_menuBuffer.sdlSurface = 0;
        Video_overlayMapBuffer.sdlSurface = 0;
    }

    SDL_Surface* otherSurface = SDL_CreateSurface(newW, newH, SDL_GetPixelFormatForMasks(8, 0, 0, 0, 0));
    SDL_Surface* menuSurface = SDL_CreateSurface(newW, newH, SDL_GetPixelFormatForMasks(8, 0, 0, 0, 0));
    SDL_Surface* overlaySurface = SDL_CreateSurface(newW, newH, SDL_GetPixelFormatForMasks(8, 0, 0, 0, 0));

    if (palette)
    {
        memcpy(stdDisplay_gammaPalette, palette, 0x300);
        const rdColor24* pal24 = (const rdColor24*)palette;
        SDL_Color* tmp = (SDL_Color*)malloc(sizeof(SDL_Color) * 256);
        for (int i = 0; i < 256; i++)
        {
            tmp[i].r = pal24[i].r;
            tmp[i].g = pal24[i].g;
            tmp[i].b = pal24[i].b;
            tmp[i].a = 0xFF;
        }

        SDL_SetPaletteColors(stdDisplay_GetOrCreateSurfacePalette(otherSurface), tmp, 0, 256);
        SDL_SetPaletteColors(stdDisplay_GetOrCreateSurfacePalette(menuSurface), tmp, 0, 256);
        SDL_SetPaletteColors(stdDisplay_GetOrCreateSurfacePalette(overlaySurface), tmp, 0, 256);
        free(tmp);
    }
    
    //SDL_SetSurfacePalette(otherSurface, palette);
    //SDL_SetSurfacePalette(menuSurface, palette);
    
    Video_otherBuf.sdlSurface = otherSurface;
    Video_menuBuffer.sdlSurface = menuSurface;
    Video_overlayMapBuffer.sdlSurface = overlaySurface;
    
    Video_menuBuffer.format.rowSize = menuSurface->pitch;
    Video_otherBuf.format.rowSize = otherSurface->pitch;
    Video_overlayMapBuffer.format.rowSize = overlaySurface->pitch;
    
    Video_menuBuffer.format.rowWidth = menuSurface->pitch;
    Video_otherBuf.format.rowWidth = otherSurface->pitch;
    Video_overlayMapBuffer.format.rowWidth = overlaySurface->pitch;
    Video_menuBuffer.format.width = newW;
    Video_otherBuf.format.width = newW;
    Video_overlayMapBuffer.format.width = newW;
    Video_menuBuffer.format.height = newH;
    Video_otherBuf.format.height = newH;
    Video_overlayMapBuffer.format.height = newH;
    
    Video_menuBuffer.format.format.bpp = 8;
    Video_otherBuf.format.format.bpp = 8;
    Video_overlayMapBuffer.format.format.bpp = 8;
    
    glGenTextures(STDDISPLAY_MENU_TEX_RING, stdDisplay_aMenuTexRing);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    for (int i = 0; i < STDDISPLAY_MENU_TEX_RING; i++)
    {
        glBindTexture(GL_TEXTURE_2D, stdDisplay_aMenuTexRing[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        // Immutable storage: lets the driver skip per-upload validation/reallocation.
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_R8, newW, newH);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, newW, newH, GL_RED, GL_UNSIGNED_BYTE, Video_menuBuffer.sdlSurface->pixels);
    }
    stdDisplay_menuTexRingIdx = 0;
    Video_menuTexId = stdDisplay_aMenuTexRing[0];
    stdDisplay_MarkAllBands(); // the new textures hold whatever the buffer had
    
    glGenTextures(1, &Video_overlayTexId);
    glBindTexture(GL_TEXTURE_2D, Video_overlayTexId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, newW, newH, 0, GL_RED, GL_UNSIGNED_BYTE, Video_overlayMapBuffer.sdlSurface->pixels);
    

    Video_bModeSet = 1;
    
    return 1;
}

int stdDisplay_ClearRect(tVBuffer *buf, int fillColor, rdRect *rect)
{
    return stdDisplay_VBufferFill(buf, fillColor, rect);
}



int stdDisplay_DDrawGdiSurfaceFlip()
{
    Window_SdlUpdate();
    return 1;
}

int stdDisplay_ddraw_waitforvblank()
{
    Window_SdlVblank();
    return 1;
}

int stdDisplay_SetMasterPalette(uint8_t* pal)
{
    rdColor24* pal24 = (rdColor24*)pal;
    
    memcpy(stdDisplay_masterPalette, pal24, sizeof(stdDisplay_masterPalette));
    
    return 1;
}

tVBuffer* stdDisplay_VBufferNew(tRasterInfo *fmt, int create_ddraw_surface, int gpu_mem, const void* palette)
{
    STD_ASSERTREL((fmt->format.bpp % 8) == 0); // Added
    tVBuffer* out = (tVBuffer*)STD_ALLOC(sizeof(tVBuffer));
    
    _memset(out, 0, sizeof(*out));
    
    _memcpy(&out->format, fmt, sizeof(out->format));
    
    // force 0 reads
    //out->format.width = 0;
    //out->format.rowSize = 0;
    //out->surface_lock_alloc = STD_ALLOC(size);
    
    //if (fmt->format.g_bits == 6) // RGB565
    {
        fmt->format.r_bits = 0;
        fmt->format.g_bits = 0;
        fmt->format.b_bits = 0;
        fmt->format.r_shift = 0;
        fmt->format.g_shift = 0;
        fmt->format.b_shift = 0;
    }

    uint32_t rbitmask = ((1 << fmt->format.r_bits) - 1) << fmt->format.r_shift;
    uint32_t gbitmask = ((1 << fmt->format.g_bits) - 1) << fmt->format.g_shift;
    uint32_t bbitmask = ((1 << fmt->format.b_bits) - 1) << fmt->format.b_shift;
    uint32_t abitmask = 0;//((1 << fmt->format.a_bits) - 1) << fmt->format.a_shift;
    if (fmt->format.bpp == 8)
    {
        rbitmask = 0;
        gbitmask = 0;
        bbitmask = 0;
        abitmask = 0;
    }

    SDL_Surface* surface = SDL_CreateSurface(fmt->width, fmt->height, SDL_GetPixelFormatForMasks(fmt->format.bpp, rbitmask, gbitmask, bbitmask, abitmask));
    
    if (surface)
    {
        static int num = 0;
        //printf("Allocated VBuffer %u, w %u h %u bpp %u %x %x %x\n", num++, fmt->width, fmt->height, fmt->format.bpp, rbitmask, gbitmask, bbitmask);
        out->format.rowSize = surface->pitch;
        out->format.rowWidth = fmt->width;
        out->format.size = surface->pitch * fmt->height;
    }
    else
    {
        //printf("asdf\n");
        stdPlatform_Printf("Failed to allocate VBuffer! %s, w %u h %u bpp %u, rmask %x gmask %x bmask %x amask %x, %x %x %x, %x %x %x\n", SDL_GetError(), fmt->width, fmt->height, fmt->format.bpp, rbitmask, gbitmask, bbitmask, abitmask, fmt->format.r_bits, fmt->format.g_bits, fmt->format.b_bits, fmt->format.r_shift, fmt->format.g_shift, fmt->format.b_shift);
        assert(0);
    }
    //printf("Failed to allocate VBuffer! %s, w %u h %u bpp %u, rmask %x gmask %x bmask %x amask %x, %x %x %x, %x %x %x\n", SDL_GetError(), fmt->width, fmt->height, fmt->format.bpp, rbitmask, gbitmask, bbitmask, abitmask, fmt->format.r_bits, fmt->format.g_bits, fmt->format.b_bits, fmt->format.r_shift, fmt->format.g_shift, fmt->format.b_shift);
    
    out->sdlSurface = surface;
    
    return out;
}

int stdDisplay_VBufferLock(tVBuffer *buf)
{
    if (!buf) return 0;

    SDL_LockSurface(buf->sdlSurface);
    buf->surface_lock_alloc = (char*)buf->sdlSurface->pixels;
    return 1;
}

void stdDisplay_VBufferUnlock(tVBuffer *buf)
{
    if (!buf) return;
    
    buf->surface_lock_alloc = NULL;
    SDL_UnlockSurface(buf->sdlSurface);
}

int stdDisplay_VBufferCopy(tVBuffer *vbuf, tVBuffer *vbuf2, unsigned int blit_x, int blit_y, rdRect *rect, int alpha_maybe)
{
    if (!vbuf || !vbuf2) return 1;
    if (!vbuf->sdlSurface || !vbuf2->sdlSurface) return 1;

    rdRect fallback = {0,0,vbuf2->format.width, vbuf2->format.height};
    if (!rect)
    {
        rect = &fallback;
    }

    // Rewritten (K1 port): the original walked the rectangle column by column
    // (one cache line per byte), allocated and re-uploaded both SDL palettes on
    // every call (every font glyph), and tested the PNG-menu mask per pixel.
    // The SDL palettes are never used for these raw 8-bit copies, so they are
    // not touched; the copy is now clipped once and done row by row.
    // Behaviour is the same: pixels outside either buffer are skipped, and with
    // the transparency flag (and a width other than 640) index 0 isn't copied.
    const uint8_t* srcPixels = (const uint8_t*)vbuf2->sdlSurface->pixels;
    uint8_t* dstPixels = (uint8_t*)vbuf->sdlSurface->pixels;
    int32_t srcStride = (int32_t)vbuf2->format.rowSize;
    int32_t dstStride = (int32_t)vbuf->format.rowSize;
    int32_t srcW = (int32_t)vbuf2->format.width, srcH = (int32_t)vbuf2->format.height;
    int32_t dstW = (int32_t)vbuf->format.width, dstH = (int32_t)vbuf->format.height;
    int32_t sx = rect->x, sy = rect->y, dx = (int32_t)blit_x, dy = blit_y;

    // Clip the copy so source and destination are both inside their buffers
    int32_t i0 = 0, i1 = rect->width, j0 = 0, j1 = rect->height;
    if (i0 < -sx) i0 = -sx;
    if (i0 < -dx) i0 = -dx;
    if (j0 < -sy) j0 = -sy;
    if (j0 < -dy) j0 = -dy;
    if (i1 > srcW - sx) i1 = srcW - sx;
    if (i1 > dstW - dx) i1 = dstW - dx;
    if (j1 > srcH - sy) j1 = srcH - sy;
    if (j1 > dstH - dy) j1 = dstH - dy;
    if (i1 <= i0 || j1 <= j0)
        return 1;
    int32_t w = i1 - i0, h = j1 - j0;

    // Copying a buffer onto itself: take the source region first
    uint8_t* pTmp = NULL;
    if (dstPixels == (uint8_t*)srcPixels)
    {
        pTmp = (uint8_t*)malloc((size_t)w * h);
        if (!pTmp) return 1;
        for (int32_t j = 0; j < h; j++)
            memcpy(pTmp + (size_t)j * w, srcPixels + (size_t)(sy + j0 + j) * srcStride + sx + i0, (size_t)w);
        srcPixels = pTmp;
        srcStride = w;
        sx = -i0;
        sy = -j0;
    }

    int has_alpha = !(rect->width == 640) && (alpha_maybe & 1);
    int bPngMask = (alpha_maybe & 1) && jkGuiRend_PngIsMenuBuffer(vbuf); // Added: PNG menu background support

    for (int32_t j = j0; j < j1; j++)
    {
        const uint8_t* pSrc = srcPixels + (size_t)(sy + j) * srcStride + sx + i0;
        uint8_t* pDst = dstPixels + (size_t)(dy + j) * dstStride + dx + i0;
        if (!has_alpha && !bPngMask)
        {
            memcpy(pDst, pSrc, (size_t)w);
            continue;
        }
        for (int32_t i = 0; i < w; i++)
        {
            uint8_t pixel = pSrc[i];
            if (!pixel && has_alpha) continue;
            pDst[i] = pixel;
            if (bPngMask)
                jkGuiRend_PngMaskSetPixel(dx + i0 + i, dy + j);
        }
    }

    if (pTmp)
        free(pTmp);

    stdDisplay_MarkMenuRows(vbuf, dy + j0, h); // Added (K1): HUD change tracking
    return 1;
}

int stdDisplay_VBufferFill(tVBuffer *vbuf, int fillColor, rdRect *rect)
{
    STD_ASSERTREL(vbuf != NULL); // Added
    rdRect fallback = {0,0,vbuf->format.width, vbuf->format.height};
    if (!rect)
    {
        rect = &fallback;
    }
    
    //if (vbuf == &Video_menuBuffer)
    //    stdPlatform_Printf("Vbuffer fill to menu %u,%u %ux%u\n", rect->x, rect->y, rect->width, rect->height);

    SDL_Rect dstRect = {rect->x, rect->y, rect->width, rect->height};
    
    //printf("%x; %u %u %u %u\n", fillColor, rect->x, rect->y, rect->width, rect->height);
    
    // Fixed (K1 port): the original loop walked the buffer column by column, one byte
    // per cache line, which took several ms per full-screen fill on the Tegra K1.
    // Fill row by row with memset instead, clipped to the buffer.
    (void)dstRect;
    uint8_t* dstPixels = (uint8_t*)vbuf->sdlSurface->pixels;
    int32_t dstStride = (int32_t)vbuf->format.rowSize;
    int32_t x0 = rect->x, y0 = rect->y;
    int32_t x1 = rect->x + rect->width, y1 = rect->y + rect->height;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > dstStride) x1 = dstStride;
    if (y1 > (int32_t)vbuf->format.height) y1 = (int32_t)vbuf->format.height;
    if (x1 <= x0 || y1 <= y0)
        return 1;
    stdDisplay_MarkMenuRows(vbuf, y0, y1 - y0); // Added (K1): HUD change tracking
    if (x0 == 0 && x1 == dstStride)
    {
        memset(dstPixels + (size_t)y0 * dstStride, (uint8_t)fillColor, (size_t)(y1 - y0) * dstStride);
    }
    else
    {
        for (int32_t y = y0; y < y1; y++)
            memset(dstPixels + (size_t)y * dstStride + x0, (uint8_t)fillColor, (size_t)(x1 - x0));
    }
    
    //SDL_FillRect(vbuf, &dstRect, fillColor); //TODO error check

    return 1;
}

int stdDisplay_VBufferSetColorKey(tVBuffer *vbuf, int color)
{
    //DDCOLORKEY v3; // [esp+0h] [ebp-8h] BYREF

    if ( vbuf->lockRefCount )
    {
        /*if ( vbuf->lockRefCount == 1 )
        {
            v3.dwColorSpaceLowValue = color;
            v3.dwColorSpaceHighValue = color;
            vbuf->ddraw_surface->lpVtbl->SetColorKey(vbuf->ddraw_surface, 8, &v3);
            return 1;
        }*/
        vbuf->transparent_color = color;
    }
    else
    {
        vbuf->transparent_color = color;
    }
    return 1;
}

void stdDisplay_VBufferFree(tVBuffer *vbuf)
{
    // Added: Safety fallbacks
    if (!vbuf) {
        return;
    }
    stdDisplay_VBufferUnlock(vbuf);
    SDL_DestroySurface(vbuf->sdlSurface);
    STD_FREE(vbuf);
}

void stdDisplay_ddraw_surface_flip2()
{
}

void stdDisplay_RestoreDisplayMode()
{

}

tVBuffer* stdDisplay_VBufferConvertColorFormat(void* a, tVBuffer* b)
{
    return b;
}

// TODO: actually correct gamma
int stdDisplay_GammaCorrect3(int a1)
{
    (void)a1;
    _memcpy(stdDisplay_gammaPalette, stdDisplay_masterPalette, sizeof(stdDisplay_gammaPalette));
    return 1;
}

int stdDisplay_SetCooperativeLevel(uint32_t a){return 0;}
int stdDisplay_DrawAndFlipGdi(uint32_t a){return 0;}
void stdDisplay_422A50(){}
#endif

void stdDisplay_GammaCorrect(const void *pPal)
{
    _memcpy(stdDisplay_tmpGammaPal, pPal, sizeof(stdDisplay_tmpGammaPal));
    if ( stdDisplay_paGammaTable && stdDisplay_gammaIdx )
        stdColor_GammaCorrect((uint8_t *)stdDisplay_gammaPalette, (uint8_t *)stdDisplay_tmpGammaPal, 256, stdDisplay_paGammaTable[stdDisplay_gammaIdx - 1]);
    else
        _memcpy(stdDisplay_gammaPalette, pPal, sizeof(stdDisplay_gammaPalette));
}