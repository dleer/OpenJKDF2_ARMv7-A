#include "jkGUIEsc.h"

#include "General/Darray.h"
#include "General/stdBitmap.h"
#include "General/stdString.h"
#include "General/stdFont.h"
#include "Engine/rdMaterial.h" // TODO move tVBuffer
#include "stdPlatform.h"
#include "jk.h"
#include "Gui/jkGUIRend.h"
#include "Gui/jkGUI.h"
#include "Gui/jkGUIDialog.h"
#include "Gui/jkGUIObjectives.h"
#include "Gui/jkGUIMap.h"
#include "Gui/jkGUISaveLoad.h"
#include "Gui/jkGUISetup.h"
#include "Gui/jkGUIForce.h"
#include "World/jkPlayer.h"
#include "Main/jk.h"
#include "Main/jkStrings.h"
#include "Main/jkMain.h"
#include "Dss/sithMulti.h"
#include "Devices/sithControl.h"
#include "Devices/sithConsole.h"
#include "Engine/sithRender.h"
#include "General/stdFnames.h"
#include "Main/jkDev.h"
#include "Main/sithCommand.h"
#include "Main/Main.h"
#include "World/sithWorld.h"

enum jkGuiEscButton_t
{
    JKGUIESC_RETURNTOGAME = 1,
    JKGUIESC_OBJECTIVES   = 10,
    JKGUIESC_MAP          = 11,
    JKGUIESC_JEDIPOWERS   = 12,
    JKGUIESC_LOAD         = 13,
    JKGUIESC_RESTART      = 14,
    JKGUIESC_SAVE         = 15,
    JKGUIESC_SETUP        = 16,
    JKGUIESC_ABORT        = 17,
    JKGUIESC_CHEATS       = 18, // Added (K1)
};

enum jkGuiEscElement_t
{
    JKGUIESC_ELMT_OBJECTIVES   = 0,
    JKGUIESC_ELMT_MAP          = 1,
    JKGUIESC_ELMT_JEDIPOWERS   = 2,
    JKGUIESC_ELMT_RETURNTOGAME = 3,
    JKGUIESC_ELMT_LOAD         = 4,
    JKGUIESC_ELMT_SAVE         = 5,
    JKGUIESC_ELMT_RESTART      = 6,
    JKGUIESC_ELMT_SETUP        = 7,
    JKGUIESC_ELMT_ABORT        = 8,
    JKGUIESC_ELMT_CHEATS       = 9, // Added (K1)
};

static jkGuiElement jkGuiEsc_aElements[11] = {
    { ELEMENT_TEXTBUTTON, JKGUIESC_OBJECTIVES,   5, "GUI_OBJECTIVES",     3, {  0, 50,  400, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_MAP,          5, "GUI_MAP",            3, {  0, 100, 400, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_JEDIPOWERS,   5, "GUI_JEDIPOWERS",     3, {  0, 150, 400, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_RETURNTOGAME, 5, "GUI_RETURN_TO_GAME", 3, {  0, 240, 400, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_LOAD,         5, "GUI_LOAD",           3, {400, 270, 240, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_SAVE,         5, "GUI_SAVE",           3, {400, 320, 240, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_RESTART,      5, "GUI_RESTART",        3, {400, 220, 240, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_SETUP,        5, "GUI_SETUP",          3, {400, 370, 240, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_ABORT,        5, "GUI_ABORT",          3, {400, 420, 240, 40},  1,  0,  0,  0,  0,  0, {0}, 0},
    { ELEMENT_TEXTBUTTON, JKGUIESC_CHEATS,       5, u"Cheats",            3, {  0, 300, 400, 40},  1,  0,  0,  0,  0,  0, {0}, 0}, // Added (K1)
    { ELEMENT_END,        0,                     0,  NULL,                0, {0},                  0,  0,  0,  0,  0,  0, {0}, 0}
};

static jkGuiMenu jkGuiEsc_menu = { jkGuiEsc_aElements, -1, 0x0FFFF, 0x0FFFF, 0x0F, 0, 0, jkGui_stdBitmaps, jkGui_stdFonts, 0, 0, "thermloop01.wav", "thrmlpu2.wav", 0, 0, 0, 0, 0, 0 };

static void jkGuiEsc_K1_CheatsInit(void);
static int jkGuiEsc_K1_ShowCheats(void);

void jkGuiEsc_Startup()
{
    jkGui_InitMenu(&jkGuiEsc_menu, jkGui_stdBitmaps[JKGUI_BM_BK_ESC]);
    jkGuiEsc_K1_CheatsInit(); // Added (K1)
    jkGuiEsc_bInitialized = 1;
}

void jkGuiEsc_Shutdown()
{
    stdPlatform_Printf("OpenJKDF2: %s\n", __func__); // Added
    
    jkGuiEsc_bInitialized = 0;
}

void jkGuiEsc_Show()
{
    int32_t v3; // eax

    if ( sithNet_isMulti )
    {
        jkGuiEsc_aElements[JKGUIESC_ELMT_LOAD].bIsVisible = 0;
        jkGuiEsc_aElements[JKGUIESC_ELMT_SAVE].bIsVisible = 0;
        jkGuiEsc_aElements[JKGUIESC_ELMT_OBJECTIVES].bIsVisible = !!(sithMulti_multiModeFlags & MULTIMODEFLAG_COOP); // Added: co-op
        jkGuiEsc_aElements[JKGUIESC_ELMT_RESTART].bIsVisible = 0;
        jkGuiEsc_aElements[JKGUIESC_ELMT_CHEATS].bIsVisible = 0; // Added (K1)
    }
    else
    {
        jkGuiEsc_aElements[JKGUIESC_ELMT_LOAD].bIsVisible = 1;
        jkGuiEsc_aElements[JKGUIESC_ELMT_SAVE].bIsVisible = 1;
        jkGuiEsc_aElements[JKGUIESC_ELMT_OBJECTIVES].bIsVisible = 1;
        jkGuiEsc_aElements[JKGUIESC_ELMT_RESTART].bIsVisible = 1;
        jkGuiEsc_aElements[JKGUIESC_ELMT_CHEATS].bIsVisible = 1; // Added (K1)

        // MOTS added
        if (Main_bMotsCompat) {
            if (sithPlayer_g_pLocalPlayerThing->flags & SITH_TF_DEAD || sithPlayer_g_pLocalPlayerThing->actorParams.flags & SITH_AF_CONTROLSDISABLED)
                jkGuiEsc_aElements[JKGUIESC_ELMT_SAVE].bIsVisible = 0;
            if (sithPlayer_g_pLocalPlayerThing->actorParams.flags & SITH_AF_CONTROLSDISABLED) {
                jkGuiEsc_aElements[JKGUIESC_ELMT_LOAD].bIsVisible = 0;
                jkGuiEsc_aElements[JKGUIESC_ELMT_SAVE].bIsVisible = 0;
                jkGuiEsc_aElements[JKGUIESC_ELMT_RESTART].bIsVisible = 0;
            }
        }
        else {
            if (sithPlayer_g_pLocalPlayerThing->flags & SITH_TF_DEAD)
                jkGuiEsc_aElements[JKGUIESC_ELMT_SAVE].bIsVisible = 0;
        }
    }

    while ( 1 )
    {
        jkGuiRend_MenuSetEscapeKeyShortcutElement(&jkGuiEsc_menu, &jkGuiEsc_aElements[JKGUIESC_ELMT_RETURNTOGAME]);
        switch (jkGuiRend_DisplayAndReturnClicked(&jkGuiEsc_menu))
        {
            case -1:
                return;

            case JKGUIESC_OBJECTIVES:
                jkGuiObjectives_Show();
                continue;

            case JKGUIESC_MAP:
                jkGuiMap_Show();
                continue;

            case JKGUIESC_JEDIPOWERS:
                jkGuiForce_Show(0, 0.0, 0.0, 0, 0, 0);
                continue;

            case JKGUIESC_LOAD:
                v3 = jkGuiSaveLoad_Show(0);
                if ( v3 == 1 )
                {
                    jkMain_MissionReload();
                    jkGuiRend_UpdateSurface();
                    return;
                }
                if ( v3 != 34 )
                    continue;
                jkGuiRend_UpdateSurface();
                return;

            case JKGUIESC_RESTART:
                if ( !jkGuiDialog_YesNoDialog(jkStrings_GetUniStringWithFallback("GUI_RESTART_MISSION"), jkStrings_GetUniStringWithFallback("GUI_CONFIRM_RESTART")) )
                    continue;
                jkPlayer_LoadAutosave();
                sithControl_ResetCrouchToggle(); // Added: Toggle crouch state
                jkMain_MissionReload();
                jkGuiRend_UpdateSurface();
                return;

            case JKGUIESC_SAVE:
                if ( jkGuiSaveLoad_Show(1) != 1 )
                    continue;

            case JKGUIESC_RETURNTOGAME:
                jkMain_MissionReload();
                jkGuiRend_UpdateSurface();
                return;

            case JKGUIESC_SETUP:
                jkGuiSetup_Show();
                continue;

            case JKGUIESC_CHEATS: // Added (K1)
                if (jkGuiEsc_K1_ShowCheats()) {
                    // A level change was queued: resume, and the gameplay tick performs it
                    jkMain_MissionReload();
                    jkGuiRend_UpdateSurface();
                    return;
                }
                continue;

            case JKGUIESC_ABORT:
                if ( !jkGuiDialog_YesNoDialog(jkStrings_GetUniStringWithFallback("GUI_ABORT_GAME"), jkStrings_GetUniStringWithFallback("GUI_CONFIRM_ABORT")) )
                    continue;
                jkMain_MenuReturn();
                jkGuiRend_UpdateSurface();
                return;

            default:
                continue;
        }
    }
}

// ---------------------------------------------------------------------------
// Added (K1): Cheats + level select, reached from the pause menu (single player).
//
// Toggles are checkboxes showing the live state and are applied when the page
// closes; one-shot cheats run immediately. Everything goes through the same
// functions the typed cheat codes use, so DF2 and MotS both work. A level jump
// can't happen from inside the pause menu (leaving it only resumes the current
// level), so it is queued and run by the next gameplay tick.
// ---------------------------------------------------------------------------

enum jkGuiEscCheatsButton_t
{
    K1CHEAT_BTN_DONE = 1,
    K1CHEAT_BTN_LEVELLIST = 2,
    K1CHEAT_BTN_PLAYLEVEL = 3,
    K1CHEAT_BTN_SKIPLEVEL = 4,
    K1CHEAT_BTN_WEAPONS = 10,
    K1CHEAT_BTN_ITEMS,
    K1CHEAT_BTN_HEAL,
    K1CHEAT_BTN_MANA,
    K1CHEAT_BTN_MAP,
    K1CHEAT_BTN_LEVELUP,
    K1CHEAT_BTN_LIGHT,
    K1CHEAT_BTN_DARK,
};

enum jkGuiEscCheatsElement_t
{
    K1CHEAT_E_TITLE = 0,
    K1CHEAT_E_INVINCIBLE,
    K1CHEAT_E_NOAI,
    K1CHEAT_E_FLY,
    K1CHEAT_E_NOCLIP,
    K1CHEAT_E_UNLIMITED,
    K1CHEAT_E_INSTAKILL,
    K1CHEAT_E_SLOWMO,
    K1CHEAT_E_FULLBRIGHT,
    K1CHEAT_E_WEAPONS,
    K1CHEAT_E_ITEMS,
    K1CHEAT_E_HEAL,
    K1CHEAT_E_MANA,
    K1CHEAT_E_MAP,
    K1CHEAT_E_LEVELUP,
    K1CHEAT_E_LIGHT,
    K1CHEAT_E_DARK,
    K1CHEAT_E_LEVELTITLE,
    K1CHEAT_E_LEVELLIST,
    K1CHEAT_E_PLAYLEVEL,
    K1CHEAT_E_SKIPLEVEL,
    K1CHEAT_E_STATUS,
    K1CHEAT_E_DONE,
    K1CHEAT_E_END,
};

static int32_t jkGuiEsc_k1ListboxBitmapIndices[2] = {14, 15};

static jkGuiElement jkGuiEsc_aK1CheatElements[K1CHEAT_E_END + 1] = {
    { ELEMENT_TEXT,       0,                     5, u"Cheats",               3, {  0,  12, 640, 40},  1, 0, 0, 0, 0, 0, {0}, 0},

    { ELEMENT_CHECKBOX,   0,                     0, u"Invincible",           0, { 20,  60, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,   0,                     0, u"Disable enemy AI",     0, { 20,  88, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,   0,                     0, u"Fly",                  0, { 20, 116, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,   0,                     0, u"No clipping",          0, { 20, 144, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,   0,                     0, u"Unlimited ammo & Force",0, { 20, 172, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,   0,                     0, u"One-hit kills",        0, { 20, 200, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,   0,                     0, u"Slow motion",          0, { 20, 228, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_CHECKBOX,   0,                     0, u"Fullbright",           0, { 20, 256, 300, 28},  1, 0, 0, 0, 0, 0, {0}, 0},

    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_WEAPONS,   2, u"All weapons",          3, { 10, 296, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_ITEMS,     2, u"All items",            3, {165, 296, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_HEAL,      2, u"Full health",          3, { 10, 326, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_MANA,      2, u"Full Force",           3, {165, 326, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_MAP,       2, u"Reveal map",           3, { 10, 356, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_LEVELUP,   2, u"Force level up",       3, {165, 356, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_LIGHT,     2, u"Light side master",    3, { 10, 386, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_DARK,      2, u"Dark side master",     3, {165, 386, 155, 30},  1, 0, 0, 0, 0, 0, {0}, 0},

    { ELEMENT_TEXT,       0,                     2, u"Level select",         3, {340,  60, 280, 24},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_LISTBOX,    K1CHEAT_BTN_LEVELLIST, 2, 0,                       0, {340,  88, 280, 232}, 1, 0, 0, 0, 0, jkGuiEsc_k1ListboxBitmapIndices, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_PLAYLEVEL, 2, u"Play selected level",  3, {340, 326, 280, 30},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_SKIPLEVEL, 2, u"Skip to next level",   3, {340, 356, 280, 30},  1, 0, 0, 0, 0, 0, {0}, 0},

    { ELEMENT_TEXT,       0,                     0, u"",                     3, { 10, 430, 440, 24},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_TEXTBUTTON, K1CHEAT_BTN_DONE,      2, "GUI_OK",                3, {460, 420, 160, 40},  1, 0, 0, 0, 0, 0, {0}, 0},
    { ELEMENT_END,        0,                     0, NULL,                    0, {0},                  0, 0, 0, 0, 0, 0, {0}, 0}
};

static jkGuiMenu jkGuiEsc_k1CheatsMenu = { jkGuiEsc_aK1CheatElements, -1, 0x0FFFF, 0x0FFFF, 0x0F, 0, 0, jkGui_stdBitmaps, jkGui_stdFonts, 0, 0, "thermloop01.wav", "thrmlpu2.wav", 0, 0, 0, 0, 0, 0 };

static int jkGuiEsc_k1PendingLevel = -1;   // episode "level" number to jump to
static int jkGuiEsc_k1PendingSkip = 0;     // end the current level

static void jkGuiEsc_K1_CheatsInit(void)
{
    jkGui_InitMenu(&jkGuiEsc_k1CheatsMenu, jkGui_stdBitmaps[JKGUI_BM_BK_ESC]);
}

static SithThing* jkGuiEsc_K1_Player(void)
{
    if (!sithWorld_g_pCurrentWorld)
        return NULL;
    return sithWorld_g_pCurrentWorld->pLocalPlayer;
}

static void jkGuiEsc_K1_Run(DebugConsoleCmd_t fn, const char* pName, uint32_t extra, const char* pArg)
{
    stdDebugConsoleCmd cmd;
    memset(&cmd, 0, sizeof(cmd));
    stdString_SafeStrCopy(cmd.cmdStr, pName, sizeof(cmd.cmdStr));
    cmd.cmdFunc = fn;
    cmd.extra = extra;
    fn(&cmd, pArg);
}

static int jkGuiEsc_K1_IsFlying(void)
{
    SithThing* pPlayer = jkGuiEsc_K1_Player();
    if (!pPlayer || (g_debugmodeFlags & DEBUGFLAG_NOCLIP))
        return 0;
    return !!(pPlayer->physicsParams.flags & SITH_PF_FLY);
}

static void jkGuiEsc_K1_ReadToggles(void)
{
    extern int jkDev_bInvincible;
    extern int jkDev_bInstakill;
    jkGuiElement* e = jkGuiEsc_aK1CheatElements;
    e[K1CHEAT_E_INVINCIBLE].selectedTextEntry = !!jkDev_bInvincible;
    e[K1CHEAT_E_NOAI].selectedTextEntry       = !!(g_debugmodeFlags & 1);
    e[K1CHEAT_E_FLY].selectedTextEntry        = jkGuiEsc_K1_IsFlying();
    e[K1CHEAT_E_NOCLIP].selectedTextEntry     = !!(g_debugmodeFlags & DEBUGFLAG_NOCLIP);
    e[K1CHEAT_E_UNLIMITED].selectedTextEntry  = !!jkDev_bUnlimitedResources;
    e[K1CHEAT_E_INSTAKILL].selectedTextEntry  = !!jkDev_bInstakill;
    e[K1CHEAT_E_SLOWMO].selectedTextEntry     = !!(g_debugmodeFlags & 0x400);
    e[K1CHEAT_E_FULLBRIGHT].selectedTextEntry = !!sithRender_bFullbright;
}

static void jkGuiEsc_K1_ApplyToggles(void)
{
    extern int jkDev_bInvincible;
    extern int jkDev_bInstakill;
    jkGuiElement* e = jkGuiEsc_aK1CheatElements;
    int want;

    want = !!e[K1CHEAT_E_INVINCIBLE].selectedTextEntry;
    if (want != !!jkDev_bInvincible)
        jkGuiEsc_K1_Run(jkDev_CmdInvincible, "Invincible", 0, want ? "on" : "off");

    want = !!e[K1CHEAT_E_NOAI].selectedTextEntry;
    if (want != !!(g_debugmodeFlags & 1))
        jkGuiEsc_K1_Run(sithCommand_DebugMode, "Disable AI", 0, want ? "on" : "off");

    // No clipping first: it owns the fly flag while it is on
#ifdef QOL_IMPROVEMENTS
    want = !!e[K1CHEAT_E_NOCLIP].selectedTextEntry;
    if (want != !!(g_debugmodeFlags & DEBUGFLAG_NOCLIP))
        jkGuiEsc_K1_Run(jkDev_CmdNoclip, "Noclip", 0, NULL);
#endif

    want = !!e[K1CHEAT_E_FLY].selectedTextEntry;
    if (!(g_debugmodeFlags & DEBUGFLAG_NOCLIP) && want != jkGuiEsc_K1_IsFlying())
        jkGuiEsc_K1_Run(sithCommand_Fly, "Fly", 0, NULL);

    want = !!e[K1CHEAT_E_UNLIMITED].selectedTextEntry;
    if (want != !!jkDev_bUnlimitedResources)
        jkGuiEsc_K1_Run(jkDev_CmdUnlimited, "Unlimited", 0, NULL);

    want = !!e[K1CHEAT_E_INSTAKILL].selectedTextEntry;
    if (want != !!jkDev_bInstakill)
        jkGuiEsc_K1_Run(jkDev_CmdInstakill, "Instakill", 0, want ? "on" : "off");

    want = !!e[K1CHEAT_E_SLOWMO].selectedTextEntry;
    if (want != !!(g_debugmodeFlags & 0x400))
        jkGuiEsc_K1_Run(sithCommand_DebugMode, "Slowmo", 7, want ? "on" : "off");

    want = !!e[K1CHEAT_E_FULLBRIGHT].selectedTextEntry;
    if (want != !!sithRender_bFullbright)
        jkGuiEsc_K1_Run(jkDev_CmdFullbright, "Fullbright", 0, NULL);
}

static void jkGuiEsc_K1_SetStatus(const char16_t* pText)
{
    jkGuiEsc_aK1CheatElements[K1CHEAT_E_STATUS].wstr = (char16_t*)pText;
}

static void jkGuiEsc_K1_PopulateLevels(Darray* pList, int* pOutCurrentRow)
{
    char tmp[64];
    char name[40];
    int row = 0;

    *pOutCurrentRow = 0;
    if (jkEpisode_mLoad.paEntries) {
        for (int i = 0; i < jkEpisode_mLoad.numSeq; i++) {
            jkEpisodeEntry* pEnt = &jkEpisode_mLoad.paEntries[i];
            if (pEnt->type != 0) // levels only (skip cutscenes and the light/dark choice)
                continue;
            stdString_SafeStrCopy(name, pEnt->fileName, sizeof(name));
            stdFnames_StripExtAndDot(name);
            stdString_snprintf(tmp, sizeof(tmp), "%s%2d  %s",
                               (i == jkEpisode_mLoad.currentEpisodeEntryIdx) ? "> " : "  ",
                               pEnt->level, name);
            jkGuiRend_AddStringEntry(pList, tmp, pEnt->level);
            if (i == jkEpisode_mLoad.currentEpisodeEntryIdx)
                *pOutCurrentRow = row;
            row++;
        }
    }
    jkGuiRend_AddStringEntry(pList, 0, 0);
    jkGuiRend_SetClickableString(&jkGuiEsc_aK1CheatElements[K1CHEAT_E_LEVELLIST], pList);
    jkGuiEsc_aK1CheatElements[K1CHEAT_E_PLAYLEVEL].bIsVisible = (row > 0);
}

// Returns 1 when a level change has been queued (the pause menu should resume).
static int jkGuiEsc_K1_ShowCheats(void)
{
    Darray levels;
    int curRow = 0;
    int bQueued = 0;
    jkGuiElement* e = jkGuiEsc_aK1CheatElements;

    jkGuiEsc_K1_ReadToggles();
    jkGuiEsc_K1_SetStatus(u"");

    // MotS has no light/dark master cheats
    e[K1CHEAT_E_LIGHT].bIsVisible = !Main_bMotsCompat;
    e[K1CHEAT_E_DARK].bIsVisible = !Main_bMotsCompat;

    jkGuiRend_DarrayNewStr(&levels, 32, 1);
    jkGuiEsc_K1_PopulateLevels(&levels, &curRow);
    e[K1CHEAT_E_LEVELLIST].selectedTextEntry = curRow;

    while (!bQueued)
    {
        jkGuiRend_MenuSetEscapeKeyShortcutElement(&jkGuiEsc_k1CheatsMenu, &e[K1CHEAT_E_DONE]);
        int clicked = jkGuiRend_DisplayAndReturnClicked(&jkGuiEsc_k1CheatsMenu);
        if (clicked == K1CHEAT_BTN_DONE || clicked == -1)
            break;

        switch (clicked)
        {
            case K1CHEAT_BTN_WEAPONS: jkGuiEsc_K1_Run(jkDev_CmdAllWeapons, "", 0, NULL); jkGuiEsc_K1_SetStatus(u"All weapons and ammo given."); break;
            case K1CHEAT_BTN_ITEMS:   jkGuiEsc_K1_Run(jkDev_CmdAllItems, "", 0, NULL);   jkGuiEsc_K1_SetStatus(u"All items given."); break;
            case K1CHEAT_BTN_HEAL:    jkGuiEsc_K1_Run(jkDev_CmdHeal, "", 0, NULL);       jkGuiEsc_K1_SetStatus(u"Health and shields restored."); break;
            case K1CHEAT_BTN_MANA:    jkGuiEsc_K1_Run(jkDev_CmdMana, "", 0, NULL);       jkGuiEsc_K1_SetStatus(u"Force restored."); break;
            case K1CHEAT_BTN_MAP:     jkGuiEsc_K1_Run(jkDev_CmdAllMap, "", 0, NULL);     jkGuiEsc_K1_SetStatus(u"Map revealed."); break;
            case K1CHEAT_BTN_LEVELUP: jkGuiEsc_K1_Run(jkDev_CmdLevelUp, "", 0, NULL);    jkGuiEsc_K1_SetStatus(u"Force powers levelled up."); break;
            case K1CHEAT_BTN_LIGHT:   jkGuiEsc_K1_Run(jkDev_CmdLightMaster, "", 0, NULL); jkGuiEsc_K1_SetStatus(u"Light side mastered."); break;
            case K1CHEAT_BTN_DARK:    jkGuiEsc_K1_Run(jkDev_CmdDarkMaster, "", 0, NULL);  jkGuiEsc_K1_SetStatus(u"Dark side mastered."); break;

            case K1CHEAT_BTN_LEVELLIST:
            case K1CHEAT_BTN_PLAYLEVEL:
            {
                int levelNum = (int)jkGuiRend_GetId(&levels, e[K1CHEAT_E_LEVELLIST].selectedTextEntry);
                if (!jkEpisode_mLoad.paEntries || e[K1CHEAT_E_LEVELLIST].selectedTextEntry < 0)
                    break;
                if (!jkGuiDialog_YesNoDialog(u"Level select", u"Leave this level and start the selected one?"))
                    break;
                jkGuiEsc_k1PendingLevel = levelNum;
                bQueued = 1;
                break;
            }

            case K1CHEAT_BTN_SKIPLEVEL:
                if (!jkGuiDialog_YesNoDialog(u"Skip level", u"End this level and go on to the next one?"))
                    break;
                jkGuiEsc_k1PendingSkip = 1;
                bQueued = 1;
                break;

            default:
                break;
        }
    }

    jkGuiEsc_K1_ApplyToggles();
    jkGuiRend_DarrayFree(&levels);
    return bQueued;
}

// Called from the gameplay tick: performs a level jump/skip queued from the menu.
void jkGuiEsc_K1_GameplayTick(void)
{
    if (sithNet_isMulti) {
        jkGuiEsc_k1PendingLevel = -1;
        jkGuiEsc_k1PendingSkip = 0;
        return;
    }
    if (jkGuiEsc_k1PendingLevel >= 0) {
        int levelNum = jkGuiEsc_k1PendingLevel;
        jkGuiEsc_k1PendingLevel = -1;
        if (jkEpisode_mLoad.paEntries)
            jkMain_SetMap(levelNum);
    }
    else if (jkGuiEsc_k1PendingSkip) {
        jkGuiEsc_k1PendingSkip = 0;
        jkMain_EndLevel(1);
    }
}
