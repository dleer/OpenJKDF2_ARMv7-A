#include "Gui/jkGUIDisplay.h"

#include "General/stdBitmap.h"
#include "General/stdFont.h"
#include "General/stdString.h"
#include "Engine/rdMaterial.h" // TODO move tVBuffer
#include "stdPlatform.h"
#include "jk.h"
#include "Gui/jkGUIRend.h"
#include "Gui/jkGUI.h"
#include "Gui/jkGUISetup.h"
#include "World/jkPlayer.h"
#include "Win95/Window.h"
#include "Platform/std3D.h"
#include "Main/jkStrings.h"

#include "jk.h"

enum jkGuiDecisionButton_t
{
    GUI_GENERAL = 100,
    GUI_GAMEPLAY = 101,
    GUI_DISPLAY = 102,
    GUI_SOUND = 103,
    GUI_CONTROLS = 104,

    GUI_ADVANCED = 105,
};

static char16_t render_level[256] = {0};
static char16_t gamma_level[256] = {0};

static char16_t slider_val_text[5] = {0};
static char16_t slider_val_text_2[5] = {0};

static int slider_images[2] = {JKGUI_BM_SLIDER_BACK, JKGUI_BM_SLIDER_THUMB};

void jkGuiDisplay_FovDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw);
void jkGuiDisplay_FramelimitDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw);
void jkGuiDisplay_AnisotropyDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw);
void jkGuiDisplay_MsaaDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw);

void jkGuiDisplay_HudScaleDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw);
void jkGuiDisplay_BloomDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw);

// Added (K1): value labels for the anisotropy / MSAA / HUD scale sliders
static char16_t hud_text[64] = {0};
static char16_t aniso_text[64] = {0};
static char16_t msaa_text[64] = {0};

static jkGuiElement jkGuiDisplay_aElements[31] = { 
    { ELEMENT_TEXT,        0,            0, NULL,                   3, {0, 410, 640, 20},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXT,        0,            6, "GUI_SETUP",            3, {20, 20, 600, 40},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_GENERAL,  2, "GUI_GENERAL",          3, {20, 80, 120, 40},   1, 0, "GUI_GENERAL_HINT",          0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_GAMEPLAY, 2, "GUI_GAMEPLAY",         3, {140, 80, 120, 40},  1, 0, "GUI_GAMEPLAY_HINT",         0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_DISPLAY,  2, "GUI_DISPLAY",          3, {260, 80, 120, 40},  1, 0, "GUI_DISPLAY_HINT",          0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_SOUND,    2, "GUI_SOUND",            3, {380, 80, 120, 40},  1, 0, "GUI_SOUND_HINT",            0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_CONTROLS, 2, "GUI_CONTROLS",         3, {500, 80, 120, 40},  1, 0, "GUI_CONTROLS_HINT",         0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  1,            2, "GUI_OK",               3, {440, 430, 200, 40}, 1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, -1,            2, "GUI_CANCEL",           3, {0, 430, 200, 40},   1, 0, NULL,                        0, 0, 0, {0}, 0},

    // 9
    {ELEMENT_TEXT,         0,            0, "GUIEXT_FOV",                 3, {20, 128, 300, 25}, 1,  0, 0, 0, 0, 0, {0}, 0},
    {ELEMENT_SLIDER,       0,            0, (const char*)(FOV_MAX - FOV_MIN),                    0, {10, 153, 320, 30}, 1, 0, "GUIEXT_FOV_HINT", jkGuiDisplay_FovDraw, 0, slider_images, {0}, 0},
    {ELEMENT_TEXT,         0,            0, slider_val_text,        3, {20, 183, 300, 20}, 1,  0, 0, 0, 0, 0, {0}, 0},
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_FOV_VERTICAL",    0, {20, 203, 300, 34}, 1,  0, NULL, 0, 0, 0, {0}, 0},
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_EN_FULLSCREEN",    0, {400, 140, 230, 30}, 1,  0, NULL, 0, 0, 0, {0}, 0},
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_EN_HIDPI",    0, {400, 170, 230, 30}, 1,  0, NULL, 0, 0, 0, {0}, 0},
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_EN_TEXTURE_FILTERING",    0, {400, 200, 230, 30}, 1,  0, NULL, 0, 0, 0, {0}, 0},
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_EN_SQUARE_ASPECT",    0, {20, 237, 300, 34}, 1,  0, NULL, 0, 0, 0, {0}, 0},

    // 17
    {ELEMENT_TEXT,         0,            0, "GUIEXT_FPS_LIMIT",                 3, {20, 275, 300, 25}, 1,  0, 0, 0, 0, 0, {0}, 0},
    {ELEMENT_SLIDER,       0,            0, (const char*)(FPS_LIMIT_MAX - FPS_LIMIT_MIN),                    0, {10, 300, 320, 30}, 1, 0, "GUIEXT_FPS_LIMIT_HINT", jkGuiDisplay_FramelimitDraw, 0, slider_images, {0}, 0},
    {ELEMENT_TEXT,         0,            0, slider_val_text_2,        3, {20, 330, 300, 20}, 1,  0, 0, 0, 0, 0, {0}, 0},
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_EN_VSYNC",    0, {20, 352, 300, 34}, 1,  0, NULL, 0, 0, 0, {0}, 0},
    
    // 21
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_EN_BLOOM",    0, {400, 230, 230, 30}, 1,  0, NULL, 0, 0, 0, {0}, 0},

    // 22
    {ELEMENT_CHECKBOX,     0,            0, "GUIEXT_EN_SSAO",    0, {400, 260, 230, 30}, 1,  0, NULL, 0, 0, 0, {0}, 0},
    
    // 23
    { ELEMENT_TEXT,        0,            0, "GUIEXT_SSAA_MULT",            2, {400, 305, 125, 20},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBOX,      0,            0, NULL,    100, {530, 305, 80, 20}, 1,  0, NULL, 0, 0, 0, {0}, 0},
    
    // 25
    { ELEMENT_TEXT,        0,            0, "GUIEXT_GAMMA_VAL",            2, {400, 335, 125, 20},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBOX,      0,            0, NULL,    100, {530, 335, 80, 20}, 1,  0, NULL, 0, 0, 0, {0}, 0},

    // 27
    // Added (K1): HUD scale is a 1x..4x slider (gamepad friendly, whole numbers)
    // The slider track bitmap is ~300 px wide whatever the rect, so the rect must be at least that wide
    { ELEMENT_TEXT,        0,            0, NULL,                       3, {330, 360, 300, 20},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_SLIDER,      0,            0, (const char*)3,             0, {320, 380, 320, 30}, 1, 0, NULL, jkGuiDisplay_HudScaleDraw, 0, slider_images, {0}, 0},

    { ELEMENT_TEXTBUTTON,  GUI_ADVANCED, 2, "GUI_ADVANCED",               3, {220, 430, 200, 40}, 1, 0, NULL,                        0, 0, 0, {0}, 0},

    { ELEMENT_END,         0,            0, NULL,                   0, {0},                 0, 0, NULL,                        0, 0, 0, {0}, 0},
};

static jkGuiMenu jkGuiDisplay_menu = { jkGuiDisplay_aElements, 0, 0xFF, 0xE1, 0x0F, 0, 0, jkGui_stdBitmaps, jkGui_stdFonts, 0, 0, "thermloop01.wav", "thrmlpu2.wav", 0, 0, 0, 0, 0, 0 };

static jkGuiElement jkGuiDisplay_aElementsAdvanced[27] = { 
    { ELEMENT_TEXT,        0,            0, NULL,                   3, {0, 410, 640, 20},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXT,        0,            6, "GUI_SETUP",            3, {20, 20, 600, 40},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_GENERAL,  2, "GUI_GENERAL",          3, {20, 80, 120, 40},   1, 0, "GUI_GENERAL_HINT",          0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_GAMEPLAY, 2, "GUI_GAMEPLAY",         3, {140, 80, 120, 40},  1, 0, "GUI_GAMEPLAY_HINT",         0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_DISPLAY,  2, "GUI_DISPLAY",          3, {260, 80, 120, 40},  1, 0, "GUI_DISPLAY_HINT",          0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_SOUND,    2, "GUI_SOUND",            3, {380, 80, 120, 40},  1, 0, "GUI_SOUND_HINT",            0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON,  GUI_CONTROLS, 2, "GUI_CONTROLS",         3, {500, 80, 120, 40},  1, 0, "GUI_CONTROLS_HINT",         0, 0, 0, {0}, 0},
    
    { ELEMENT_TEXTBUTTON,  1,            2, "GUI_OK",               3, {440, 430, 200, 40}, 1, 0, NULL,                        0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, -1,            2, "GUI_CANCEL",           3, {0, 430, 200, 40},   1, 0, NULL,                        0, 0, 0, {0}, 0},
    
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_JKGFXMOD",            0, {20, 140, 300, 34},  1, 0, "GUIEXT_EN_JKGFXMOD_HINT",          0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_TEXTURE_PRECACHE",   0, {20, 171, 300, 34},  1, 0, "GUIEXT_EN_TEXTURE_PRECACHE_HINT",          0, 0, 0, {0}, 0},

    // 11: Added: Tegra K1 render options (A/B testing)
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_1PASS_COMBINE",      0, {20, 202, 300, 34},  1, 0, "GUIEXT_EN_1PASS_COMBINE_HINT",     0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_SCENE_10BIT",        0, {20, 233, 300, 34},  1, 0, "GUIEXT_EN_SCENE_10BIT_HINT",       0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_DITHER",             0, {20, 264, 300, 34},  1, 0, "GUIEXT_EN_DITHER_HINT",            0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_GPU_TIMINGS",        0, {20, 295, 300, 34},  1, 0, "GUIEXT_EN_GPU_TIMINGS_HINT",       0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_GLOW8",              0, {330, 140, 300, 34}, 1, 0, "GUIEXT_EN_GLOW8_HINT",             0, 0, 0, {0}, 0},
    // 16: Added (K1): MSAA alpha to coverage, anisotropic filtering, MSAA
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_ALPHA_TO_COVERAGE",  0, {330, 175, 300, 34}, 1, 0, "GUIEXT_EN_ALPHA_TO_COVERAGE_HINT", 0, 0, 0, {0}, 0},
    { ELEMENT_TEXT,        0,            0, NULL,                           2, {340, 212, 290, 20}, 1, 0, NULL,                               0, 0, 0, {0}, 0},
    { ELEMENT_SLIDER,      0,            0, (const char*)4,                 0, {330, 232, 290, 30}, 1, 0, "GUIEXT_ANISOTROPY_HINT", jkGuiDisplay_AnisotropyDraw, 0, slider_images, {0}, 0},
    { ELEMENT_TEXT,        0,            0, NULL,                           2, {340, 265, 290, 20}, 1, 0, NULL,                               0, 0, 0, {0}, 0},
    { ELEMENT_SLIDER,      0,            0, (const char*)2,                 0, {330, 285, 290, 30}, 1, 0, "GUIEXT_MSAA_HINT",       jkGuiDisplay_MsaaDraw,       0, slider_images, {0}, 0},
    // 21
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_GL_NO_ERROR",        0, {330, 320, 300, 34}, 1, 0, "GUIEXT_EN_GL_NO_ERROR_HINT",       0, 0, 0, {0}, 0},
    // 22
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_MENU_INTSCALE",      0, {20, 326, 300, 34},  1, 0, "GUIEXT_EN_MENU_INTSCALE_HINT",     0, 0, 0, {0}, 0},
    // 23: Added (K1): HDR scene + highlight tone curve
    { ELEMENT_CHECKBOX,    0,            0, "GUIEXT_EN_K1_HDR",             0, {330, 355, 300, 34}, 1, 0, "GUIEXT_EN_K1_HDR_HINT",            0, 0, 0, {0}, 0},
    // 24, 25: Added (K1): bloom strength
    { ELEMENT_TEXT,        0,            0, NULL,                           2, {20, 362, 300, 20},  1, 0, NULL,                               0, 0, 0, {0}, 0},
    { ELEMENT_SLIDER,      0,            0, (const char*)4,                 0, {10, 380, 320, 30},  1, 0, "GUIEXT_K1_BLOOM_HINT",   jkGuiDisplay_BloomDraw,      0, slider_images, {0}, 0},

    { ELEMENT_END,         0,            0, NULL,                   0, {0},                 0, 0, NULL,                        0, 0, 0, {0}, 0},
};

static jkGuiMenu jkGuiDisplay_menuAdvanced = { jkGuiDisplay_aElementsAdvanced, 0, 0xFF, 0xE1, 0x0F, 0, 0, jkGui_stdBitmaps, jkGui_stdFonts, 0, 0, "thermloop01.wav", "thrmlpu2.wav", 0, 0, 0, 0, 0, 0 };


void jkGuiDisplay_Startup()
{
    flex32_t ftmp;
    jkGui_InitMenu(&jkGuiDisplay_menu, jkGui_stdBitmaps[JKGUI_BM_BK_SETUP]);
    jkGui_InitMenu(&jkGuiDisplay_menuAdvanced, jkGui_stdBitmaps[JKGUI_BM_BK_SETUP]);
    jkGuiDisplay_aElements[24].wstr = render_level;

    jkGuiDisplay_aElements[26].wstr = gamma_level;


    ftmp = jkPlayer_ssaaMultiple;
    jk_snwprintf(render_level, 255, u"%.2f", ftmp);
    ftmp = jkPlayer_gamma;
    jk_snwprintf(gamma_level, 255, u"%.2f", ftmp);
}

void jkGuiDisplay_Shutdown()
{
    ;
}

void jkGuiDisplay_FovDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw)
{
    uint32_t tmp = FOV_MIN + jkGuiDisplay_aElements[10].selectedTextEntry;
    
    jk_snwprintf(slider_val_text, 5, u"%u", tmp);
    jkGuiDisplay_aElements[11].wstr = slider_val_text;
    
    jkGuiRend_SliderDraw(element, menu, vbuf, redraw);
    
    jkGuiRend_UpdateAndDrawClickable(&jkGuiDisplay_aElements[11], menu, 1);
}

void jkGuiDisplay_FramelimitDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw)
{
    uint32_t tmp = FPS_LIMIT_MIN + jkGuiDisplay_aElements[18].selectedTextEntry;
    
    if (tmp)
        jk_snwprintf(slider_val_text_2, 5, u"%u", tmp);
    else
        jk_snwprintf(slider_val_text_2, 5, u"None");

    jkGuiDisplay_aElements[19].wstr = slider_val_text_2;
    
    jkGuiRend_SliderDraw(element, menu, vbuf, redraw);
    
    jkGuiRend_UpdateAndDrawClickable(&jkGuiDisplay_aElements[19], menu, 1);
}

// Added (K1): "<label>: <value>" text above a slider
static void jkGuiDisplay_SetOptionLabel(char16_t* pOut, const char* pKey, const char* pValue)
{
    char16_t* pLabel = jkStrings_GetUniStringWithFallback(pKey);
    char16_t value16[16];
    stdString_CharToWchar(value16, pValue, 15);
    value16[15] = 0;
    jk_snwprintf(pOut, 63, u"%ls: %ls", pLabel, value16);
}

void jkGuiDisplay_HudScaleDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw)
{
    int idx = jkGuiDisplay_aElements[28].selectedTextEntry;
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    jk_snwprintf(hud_text, 63, u"HUD scale: %dx", idx + 1);
    jkGuiDisplay_aElements[27].wstr = hud_text;

    jkGuiRend_SliderDraw(element, menu, vbuf, redraw);
    jkGuiRend_UpdateAndDrawClickable(&jkGuiDisplay_aElements[27], menu, 1);
}

void jkGuiDisplay_BloomDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw)
{
    static const char16_t* aNames[5] = { u"Bloom strength: Subtle", u"Bloom strength: Soft", u"Bloom strength: Medium",
                                         u"Bloom strength: Strong", u"Bloom strength: Intense" };
    int idx = jkGuiDisplay_aElementsAdvanced[25].selectedTextEntry;
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    jkGuiDisplay_aElementsAdvanced[24].wstr = (char16_t*)aNames[idx];

    jkGuiRend_SliderDraw(element, menu, vbuf, redraw);
    jkGuiRend_UpdateAndDrawClickable(&jkGuiDisplay_aElementsAdvanced[24], menu, 1);
}

void jkGuiDisplay_AnisotropyDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw)
{
    static const char* aValues[5] = {"Off", "2x", "4x", "8x", "16x"};
    int idx = jkGuiDisplay_aElementsAdvanced[18].selectedTextEntry;
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    jkGuiDisplay_SetOptionLabel(aniso_text, "GUIEXT_ANISOTROPY", aValues[idx]);
    jkGuiDisplay_aElementsAdvanced[17].wstr = aniso_text;

    jkGuiRend_SliderDraw(element, menu, vbuf, redraw);
    jkGuiRend_UpdateAndDrawClickable(&jkGuiDisplay_aElementsAdvanced[17], menu, 1);
}

void jkGuiDisplay_MsaaDraw(jkGuiElement *element, jkGuiMenu *menu, tVBuffer *vbuf, int redraw)
{
    static const char* aValues[3] = {"Off", "2x", "4x"};
    int idx = jkGuiDisplay_aElementsAdvanced[20].selectedTextEntry;
    if (idx < 0) idx = 0;
    if (idx > 2) idx = 2;
    jkGuiDisplay_SetOptionLabel(msaa_text, "GUIEXT_MSAA", aValues[idx]);
    jkGuiDisplay_aElementsAdvanced[19].wstr = msaa_text;

    jkGuiRend_SliderDraw(element, menu, vbuf, redraw);
    jkGuiRend_UpdateAndDrawClickable(&jkGuiDisplay_aElementsAdvanced[19], menu, 1);
}

// Added (K1): grey out options that currently have no effect, so it is clear
// which settings depend on others. Runs every menu frame (idle callback) so
// changing one control updates the others immediately.
static void jkGuiDisplay_K1_SetEnabled(jkGuiMenu* pMenu, jkGuiElement* pEl, int bEnabled)
{
    int bDisabled = !bEnabled;
    if (pEl->enableHover != bDisabled) {
        pEl->enableHover = bDisabled;
        if (bDisabled && pMenu->lastMouseOverClickable == pEl)
            pMenu->lastMouseOverClickable = NULL;
        jkGuiRend_UpdateAndDrawClickable(pEl, pMenu, 1);
    }
}

static void jkGuiDisplay_K1_AdvancedDeps(jkGuiMenu* pMenu)
{
    jkGuiElement* el = jkGuiDisplay_aElementsAdvanced;
    int bMsaa = el[20].selectedTextEntry > 0;
    int bSsao = jkPlayer_enableSSAO && !bMsaa;         // MSAA turns SSAO off
    int bSinglePassUsable = !bSsao;                     // bloom now runs inside the single-pass combine
    int bSinglePass = bSinglePassUsable && el[11].selectedTextEntry;
    int bHdr = bSinglePass && el[23].selectedTextEntry;
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[11], bSinglePassUsable);                               // single-pass combine
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[13], bSinglePass);                                     // dither
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[23], bSinglePass);                                     // HDR
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[12], !bHdr);                                           // 10-bit (HDR replaces it)
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[25], jkPlayer_enableBloom && bSinglePass);             // bloom strength (new bloom only)
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[15], !jkPlayer_enableBloom && !bMsaa);                 // 8-bit glow (automatic with MSAA)
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[16], bMsaa);                                           // alpha to coverage
    jkGuiDisplay_K1_SetEnabled(pMenu, &el[18], jkPlayer_enableTextureFilter);                    // anisotropic filtering
}

int jkGuiDisplay_ShowAdvanced()
{
    int v0; // esi

    jkGui_sub_412E20(&jkGuiDisplay_menuAdvanced, 100, 104, 100);
    jkGuiDisplay_aElementsAdvanced[9].selectedTextEntry = jkPlayer_bEnableJkgm;
    jkGuiDisplay_aElementsAdvanced[10].selectedTextEntry = jkPlayer_bEnableTexturePrecache;
    jkGuiDisplay_aElementsAdvanced[11].selectedTextEntry = jkPlayer_bSinglePassCombine;
    jkGuiDisplay_aElementsAdvanced[12].selectedTextEntry = jkPlayer_bSceneColor10;
    jkGuiDisplay_aElementsAdvanced[13].selectedTextEntry = jkPlayer_bDither;
    jkGuiDisplay_aElementsAdvanced[14].selectedTextEntry = jkPlayer_bShowGpuTimings;
    jkGuiDisplay_aElementsAdvanced[15].selectedTextEntry = jkPlayer_bGlow8;
    jkGuiDisplay_aElementsAdvanced[16].selectedTextEntry = jkPlayer_bK1AlphaToCoverage;
    jkGuiDisplay_aElementsAdvanced[17].wstr = aniso_text;
    jkGuiDisplay_aElementsAdvanced[18].selectedTextEntry = jkPlayer_k1Anisotropy;
    jkGuiDisplay_aElementsAdvanced[19].wstr = msaa_text;
    jkGuiDisplay_aElementsAdvanced[20].selectedTextEntry = jkPlayer_k1Msaa;
    jkGuiDisplay_aElementsAdvanced[21].selectedTextEntry = Window_bGlNoError;
    jkGuiDisplay_aElementsAdvanced[22].selectedTextEntry = Window_bMenuIntegerScale;
    jkGuiDisplay_aElementsAdvanced[23].selectedTextEntry = jkPlayer_bK1Hdr;
    jkGuiDisplay_aElementsAdvanced[24].wstr = (char16_t*)u"Bloom strength";
    jkGuiDisplay_aElementsAdvanced[25].selectedTextEntry = jkPlayer_k1BloomStrength;
    jkGuiDisplay_menuAdvanced.idkFunc = jkGuiDisplay_K1_AdvancedDeps;
    for (int i = 11; i <= 25; i++) jkGuiDisplay_aElementsAdvanced[i].enableHover = 0;
    jkGuiDisplay_K1_AdvancedDeps(&jkGuiDisplay_menuAdvanced);
    
    jkGuiRend_MenuSetReturnKeyShortcutElement(&jkGuiDisplay_menuAdvanced, &jkGuiDisplay_aElementsAdvanced[7]);
    jkGuiRend_MenuSetEscapeKeyShortcutElement(&jkGuiDisplay_menuAdvanced, &jkGuiDisplay_aElementsAdvanced[8]);
    jkGuiSetup_sub_412EF0(&jkGuiDisplay_menuAdvanced, 0);

    while (1)
    {
        v0 = jkGuiRend_DisplayAndReturnClicked(&jkGuiDisplay_menuAdvanced);

        if ( v0 != -1 )
        {
            jkPlayer_bEnableJkgm = jkGuiDisplay_aElementsAdvanced[9].selectedTextEntry;
            jkPlayer_bEnableTexturePrecache = jkGuiDisplay_aElementsAdvanced[10].selectedTextEntry;
            jkPlayer_bSinglePassCombine = jkGuiDisplay_aElementsAdvanced[11].selectedTextEntry;
            jkPlayer_bSceneColor10 = jkGuiDisplay_aElementsAdvanced[12].selectedTextEntry;
            jkPlayer_bDither = jkGuiDisplay_aElementsAdvanced[13].selectedTextEntry;
            jkPlayer_bShowGpuTimings = jkGuiDisplay_aElementsAdvanced[14].selectedTextEntry;
            jkPlayer_bGlow8 = jkGuiDisplay_aElementsAdvanced[15].selectedTextEntry;
            jkPlayer_bK1AlphaToCoverage = jkGuiDisplay_aElementsAdvanced[16].selectedTextEntry;
            jkPlayer_k1Anisotropy = jkGuiDisplay_aElementsAdvanced[18].selectedTextEntry;
            jkPlayer_k1Msaa = jkGuiDisplay_aElementsAdvanced[20].selectedTextEntry;
            Window_SetGlNoError(jkGuiDisplay_aElementsAdvanced[21].selectedTextEntry); // recreates the GL context if changed
            Window_SetMenuIntegerScale(jkGuiDisplay_aElementsAdvanced[22].selectedTextEntry);
            jkPlayer_bK1Hdr = jkGuiDisplay_aElementsAdvanced[23].selectedTextEntry;
            jkPlayer_k1BloomStrength = jkGuiDisplay_aElementsAdvanced[25].selectedTextEntry;
            jkPlayer_K1_SnapHudScale(); // Added (K1)
            // MSAA and the current SSAO can't run together; the setting just chosen wins.
            if (jkPlayer_k1Msaa)
                jkPlayer_enableSSAO = 0;

            std3D_PurgeEntireTextureCache();

            jkPlayer_WriteConf(jkPlayer_playerShortName);
        }
        break;
    }
    return v0;
}

int jkGuiDisplay_Show()
{
    flex32_t ftmp;
    int v0; // esi

    jkGui_sub_412E20(&jkGuiDisplay_menu, 102, 104, 102);
    jkGuiRend_MenuSetReturnKeyShortcutElement(&jkGuiDisplay_menu, &jkGuiDisplay_aElements[7]);
    jkGuiRend_MenuSetEscapeKeyShortcutElement(&jkGuiDisplay_menu, &jkGuiDisplay_aElements[8]);
    jkGuiSetup_sub_412EF0(&jkGuiDisplay_menu, 0);

    jkGuiDisplay_aElements[10].selectedTextEntry = jkPlayer_fov - FOV_MIN;
    jkGuiDisplay_aElements[12].selectedTextEntry = jkPlayer_fovIsVertical;
    jkGuiDisplay_aElements[13].selectedTextEntry = Window_isFullscreen;
    jkGuiDisplay_aElements[14].selectedTextEntry = Window_isHiDpi;
    jkGuiDisplay_aElements[15].selectedTextEntry = jkPlayer_enableTextureFilter;
    jkGuiDisplay_aElements[16].selectedTextEntry = jkPlayer_enableOrigAspect;

    jkGuiDisplay_aElements[18].selectedTextEntry = jkPlayer_fpslimit - FPS_LIMIT_MIN;
    jkGuiDisplay_aElements[20].selectedTextEntry = jkPlayer_enableVsync;
    jkGuiDisplay_aElements[21].selectedTextEntry = jkPlayer_enableBloom;
    jkGuiDisplay_aElements[22].selectedTextEntry = jkPlayer_enableSSAO;

    ftmp = jkPlayer_ssaaMultiple;
    jk_snwprintf(render_level, 255, u"%.2f", ftmp);
    ftmp = jkPlayer_gamma;
    jk_snwprintf(gamma_level, 255, u"%.2f", ftmp);
    {
        int hudIdx = (int)(jkPlayer_hudScale + 0.5f) - 1;
        if (hudIdx < 0) hudIdx = 0;
        if (hudIdx > 3) hudIdx = 3;
        jkGuiDisplay_aElements[28].selectedTextEntry = hudIdx;
    }

continue_menu:
    v0 = jkGuiRend_DisplayAndReturnClicked(&jkGuiDisplay_menu);
    if (v0 == GUI_ADVANCED)
    {
        jkGuiDisplay_ShowAdvanced();
        goto continue_menu;
    }
    else if ( v0 != -1 )
    {
        jkPlayer_fov = FOV_MIN + jkGuiDisplay_aElements[10].selectedTextEntry;
        jkPlayer_fovIsVertical = jkGuiDisplay_aElements[12].selectedTextEntry;
        Window_SetFullscreen(jkGuiDisplay_aElements[13].selectedTextEntry);
        Window_SetHiDpi(jkGuiDisplay_aElements[14].selectedTextEntry);
        jkPlayer_enableTextureFilter = jkGuiDisplay_aElements[15].selectedTextEntry;
        // Added (K1): SSAO just turned on wins over MSAA (they can't run together)
        if (jkGuiDisplay_aElements[22].selectedTextEntry && !jkPlayer_enableSSAO)
            jkPlayer_k1Msaa = 0;
        jkPlayer_enableOrigAspect = jkGuiDisplay_aElements[16].selectedTextEntry;
        jkPlayer_fpslimit = FPS_LIMIT_MIN + jkGuiDisplay_aElements[18].selectedTextEntry;
        jkPlayer_enableVsync = jkGuiDisplay_aElements[20].selectedTextEntry;
        jkPlayer_enableBloom = jkGuiDisplay_aElements[21].selectedTextEntry;
        jkPlayer_enableSSAO = jkGuiDisplay_aElements[22].selectedTextEntry;

        char tmp[256];
        stdString_WcharToChar(tmp, render_level, 255);

        if(_sscanf(tmp, "%f", &ftmp) != 1) {
            jkPlayer_ssaaMultiple = 1.0;
        }
        else {
            jkPlayer_ssaaMultiple = ftmp;
        }

        stdString_WcharToChar(tmp, gamma_level, 255);
        if(_sscanf(tmp, "%f", &ftmp) != 1) {
            jkPlayer_gamma = 1.0;
        }
        else {
            jkPlayer_gamma = ftmp;
        }

        jkPlayer_hudScale = (flex_t)(jkGuiDisplay_aElements[28].selectedTextEntry + 1);
        jkPlayer_K1_SnapHudScale(); // Added (K1)

        jkPlayer_WriteConf(jkPlayer_playerShortName);

        // Make sure filter settings get applied
        std3D_UpdateSettings();
    }
    return v0;
}

void jkGuiDisplay_sub_4149C0(){}