#include "jkHudWheel.h"

// Added (K1): weapon / Force power / item selection wheels for gamepads.
// See jkHudWheel.h and docs/K1_RENDERING.md ("Controls").

#if defined(SDL2_RENDER) && defined(QOL_IMPROVEMENTS)

#include <math.h>

#include "General/stdFont.h"
#include "General/stdBitmap.h"
#include "General/stdString.h"
#include "Gameplay/sithInventory.h"
#include "Gameplay/sithTime.h"
#include "Gameplay/sithPlayer.h"
#include "Devices/sithControl.h"
#include "World/sithWeapon.h"
#include "World/sithWorld.h"
#include "World/jkPlayer.h"
#include "Gui/jkGUIRend.h"
#include "Main/jkCutscene.h"
#include "Main/jkQuakeConsole.h"
#include "Main/Main.h"
#include "Platform/std3D.h"
#include "Win95/Video.h"
#include "Dss/sithMulti.h"
#include "stdPlatform.h"
#include "jk.h"

#define JKHUDWHEEL_HOLD_MS      (250)    // hold this long to open a wheel instead of tapping
#define JKHUDWHEEL_TIME_SCALE   (0.25f)  // game speed while a wheel is open (single player)
#define JKHUDWHEEL_STICK_PICK   (0.5f)   // stick deflection that picks a slot
#define JKHUDWHEEL_MAX_ENTRIES  (16)
#define JKHUDWHEEL_PI           (3.14159265f)

typedef struct jkHudWheelButton
{
    int bHeld;
    uint32_t downMs;
    int bConsumed;  // the press opened a wheel (or was blocked); no tap action
    int pulse;      // stdControl polls left to report a tap as pressed
} jkHudWheelButton;

static jkHudWheelButton jkHudWheel_aButtons[JKHUDWHEEL_COUNT];
static int jkHudWheel_openWheel = -1;
static int jkHudWheel_aEntries[JKHUDWHEEL_MAX_ENTRIES];
static int jkHudWheel_numEntries = 0;
static int jkHudWheel_selected = -1;

static SithThing* jkHudWheel_Player(void)
{
    SithThing* pPlayer = sithPlayer_g_pLocalPlayerThing;
    if (!pPlayer || pPlayer->type != SITH_THING_PLAYER || !pPlayer->actorParams.pPlayer)
        return NULL;
    if (pPlayer->flags & SITH_TF_DEAD)
        return NULL;
    return pPlayer;
}

static int jkHudWheel_GameActive(void)
{
    if (jkGuiRend_menuNestDepth || jkCutscene_isRendering || jkQuakeConsole_bOpen)
        return 0;
    if (!sithWorld_g_pCurrentWorld)
        return 0;
    return jkHudWheel_Player() != NULL;
}

static int jkHudWheel_Matches(int wheel, int bin)
{
    uint32_t flags = sithInventory_g_aTypes[bin].flags;
    if (!(flags & SITHINVENTORY_TYPE_REGISTERED))
        return 0;
    switch (wheel)
    {
        case JKHUDWHEEL_WEAPONS: return !!(flags & ITEMINFO_WEAPON);
        case JKHUDWHEEL_FORCE:   return !!(flags & SITHINVENTORY_TYPE_AUTOAIM); // the engine's "Force power" flag
        case JKHUDWHEEL_ITEMS:   return !!(flags & ITEMINFO_ITEM);
    }
    return 0;
}

static int jkHudWheel_Current(int wheel, SithThing* pPlayer)
{
    switch (wheel)
    {
        case JKHUDWHEEL_WEAPONS: return sithInventory_GetCurrentWeapon(pPlayer);
        case JKHUDWHEEL_FORCE:   return sithInventory_GetCurPower(pPlayer);
        case JKHUDWHEEL_ITEMS:   return sithInventory_GetCurrentItem(pPlayer);
    }
    return -1;
}

static void jkHudWheel_Open(int wheel)
{
    SithThing* pPlayer = jkHudWheel_Player();
    if (!pPlayer)
        return;

    int cur = jkHudWheel_Current(wheel, pPlayer);
    jkHudWheel_numEntries = 0;
    jkHudWheel_selected = -1;
    for (int bin = 0; bin < SITHBIN_NUMBINS && jkHudWheel_numEntries < JKHUDWHEEL_MAX_ENTRIES; bin++)
    {
        if (!jkHudWheel_Matches(wheel, bin))
            continue;
        if (!sithInventory_IsInventoryAvailable(pPlayer, bin))
            continue;
        if (sithInventory_GetInventory(pPlayer, bin) <= 0.0)
            continue;
        if (bin == cur)
            jkHudWheel_selected = jkHudWheel_numEntries;
        jkHudWheel_aEntries[jkHudWheel_numEntries++] = bin;
    }

    jkHudWheel_openWheel = wheel;
    if (!sithNet_isMulti)
        sithTime_k1Scale = JKHUDWHEEL_TIME_SCALE;
}

static void jkHudWheel_Close(int bApply)
{
    int wheel = jkHudWheel_openWheel;
    jkHudWheel_openWheel = -1;
    sithTime_k1Scale = 1.0f;

    if (!bApply || jkHudWheel_selected < 0 || jkHudWheel_selected >= jkHudWheel_numEntries)
        return;
    SithThing* pPlayer = jkHudWheel_Player();
    if (!pPlayer)
        return;

    int bin = jkHudWheel_aEntries[jkHudWheel_selected];
    if (bin == jkHudWheel_Current(wheel, pPlayer))
        return;

    switch (wheel)
    {
        case JKHUDWHEEL_WEAPONS:
            sithWeapon_SelectWeapon(pPlayer, bin, 0);
            break;
        case JKHUDWHEEL_FORCE:
            sithInventory_SelectPower(pPlayer, bin);
            sithControl_SetLastSelected(LAST_SELECTED_SKILL);
            break;
        case JKHUDWHEEL_ITEMS:
            sithInventory_SelectItem(pPlayer, bin);
            sithControl_SetLastSelected(LAST_SELECTED_ITEM);
            break;
    }
}

int jkHudWheel_IsOpen(void)
{
    return jkHudWheel_openWheel >= 0;
}

int jkHudWheel_FilterButton(int wheel, int bRawDown)
{
    if (wheel < 0 || wheel >= JKHUDWHEEL_COUNT)
        return bRawDown;
    jkHudWheelButton* b = &jkHudWheel_aButtons[wheel];

    // Menus, cutscenes, death: plain button, and any open wheel is dropped
    if (!jkHudWheel_GameActive()) {
        if (jkHudWheel_openWheel >= 0)
            jkHudWheel_Close(0);
        b->bHeld = bRawDown;
        b->bConsumed = 1; // a press that started in a menu never becomes a tap in game
        b->pulse = 0;
        return bRawDown;
    }

    uint32_t now = stdPlatform_GetTimeMsec();
    if (bRawDown && !b->bHeld) {
        b->bHeld = 1;
        b->downMs = now;
        b->bConsumed = (jkHudWheel_openWheel >= 0); // another wheel is open: ignore
    }
    else if (bRawDown && b->bHeld) {
        if (!b->bConsumed && jkHudWheel_openWheel < 0 && (now - b->downMs) >= JKHUDWHEEL_HOLD_MS) {
            jkHudWheel_Open(wheel);
            b->bConsumed = 1;
        }
    }
    else if (!bRawDown && b->bHeld) {
        b->bHeld = 0;
        if (jkHudWheel_openWheel == wheel)
            jkHudWheel_Close(1);
        else if (!b->bConsumed)
            b->pulse = 2; // quick tap: the button's own binding fires now
    }

    if (b->pulse > 0) {
        b->pulse--;
        return 1;
    }
    return 0;
}

void jkHudWheel_FilterStick(int* pStickX, int* pStickY)
{
    if (jkHudWheel_openWheel < 0)
        return;

    float x = (float)*pStickX / 32767.0f;
    float y = (float)*pStickY / 32767.0f;
    *pStickX = 0;
    *pStickY = 0;

    int n = jkHudWheel_numEntries;
    if (n <= 0)
        return;
    if (x * x + y * y < JKHUDWHEEL_STICK_PICK * JKHUDWHEEL_STICK_PICK)
        return; // centred: keep the last pick

    // Slot 0 is at the top, then clockwise (stick Y is positive downwards)
    float a = atan2f(x, -y);
    if (a < 0.0f)
        a += 2.0f * JKHUDWHEEL_PI;
    float step = 2.0f * JKHUDWHEEL_PI / (float)n;
    int idx = (int)((a + step * 0.5f) / step) % n;
    jkHudWheel_selected = idx;
}

static const char* jkHudWheel_Name(int bin, int bShort)
{
    if (!Main_bMotsCompat) {
        switch (bin)
        {
            case SITHBIN_FISTS:              return bShort ? "Fists" : "Fists";
            case SITHBIN_BRYARPISTOL:        return bShort ? "Bryar" : "Bryar pistol";
            case SITHBIN_STORMTROOPER_RIFLE: return bShort ? "Rifle" : "Stormtrooper rifle";
            case SITHBIN_THERMAL_DETONATOR:  return bShort ? "Therm" : "Thermal detonators";
            case SITHBIN_TUSKEN_PROD:        return bShort ? "Bowcst" : "Bowcaster";
            case SITHBIN_REPEATER:           return bShort ? "Repeat" : "Imperial repeater";
            case SITHBIN_RAIL_DETONATOR:     return bShort ? "Rail" : "Rail detonator";
            case SITHBIN_SEQUENCER_CHARGE:   return bShort ? "Seq" : "Sequencer charges";
            case SITHBIN_CONCUSSION_RIFLE:   return bShort ? "Concus" : "Concussion rifle";
            case SITHBIN_LIGHTSABER:         return bShort ? "Saber" : "Lightsaber";
        }
    }
    else {
        switch (bin)
        {
            case SITHBIN_MOTS_FISTS:              return bShort ? "Fists" : "Fists";
            case SITHBIN_MOTS_BRYARPISTOL:        return bShort ? "Bryar" : "Bryar pistol";
            case SITHBIN_MOTS_STORMTROOPER_RIFLE: return bShort ? "Rifle" : "Stormtrooper rifle";
            case SITHBIN_MOTS_THERMAL_DETONATOR:  return bShort ? "Therm" : "Thermal detonators";
            case SITHBIN_MOTS_PARA_EWEB:          return bShort ? "E-Web" : "Portable E-Web";
            case SITHBIN_MOTS_REPEATER:           return bShort ? "Repeat" : "Imperial repeater";
            case SITHBIN_MOTS_RAIL_DETONATOR:     return bShort ? "Rail" : "Rail detonator";
            case SITHBIN_MOTS_SEQUENCER_CHARGE:   return bShort ? "Seq" : "Sequencer charges";
            case SITHBIN_MOTS_CONCUSSION_RIFLE:   return bShort ? "Concus" : "Concussion rifle";
            case SITHBIN_MOTS_EWEB:               return bShort ? "E-Web" : "E-Web";
            case SITHBIN_MOTS_LIGHTSABER:         return bShort ? "Saber" : "Lightsaber";
            case SITHBIN_MOTS_BLASTECH:           return bShort ? "Blstch" : "BlasTech";
            case SITHBIN_MOTS_STORMTROOPER_SCOPE: return bShort ? "Scope" : "Scoped rifle";
            case SITHBIN_MOTS_FLASH_BOMB:         return bShort ? "Flash" : "Flash bombs";
            case SITHBIN_MOTS_TUSKEN_PROD:        return bShort ? "Prod" : "Tusken prod";
            case SITHBIN_MOTS_PARA_REPEATER:      return bShort ? "Repeat" : "Repeater (alt)";
            case SITHBIN_MOTS_RAIL_SEEKER:        return bShort ? "Seeker" : "Rail seeker";
            case SITHBIN_MOTS_MANUAL_SEQUENCER:   return bShort ? "Seq" : "Manual sequencer";
            case SITHBIN_MOTS_PARA_CONCUSSION:    return bShort ? "Concus" : "Concussion (alt)";
        }
    }

    switch (bin)
    {
        case SITHBIN_F_DEFENSE:     return "Defense";
        case SITHBIN_F_JUMP:        return "Force jump";
        case SITHBIN_F_SPEED:       return "Force speed";
        case SITHBIN_F_SEEING:      return "Force seeing";
        case SITHBIN_F_PULL:        return "Force pull";
        case SITHBIN_F_HEALING:     return "Force healing";
        case SITHBIN_F_PERSUASION:  return "Persuasion";
        case SITHBIN_F_BLINDING:    return "Blinding";
        case SITHBIN_F_ABSORB:      return "Absorb";
        case SITHBIN_F_PROTECTION:  return "Protection";
        case SITHBIN_F_THROW:       return "Force throw";
        case SITHBIN_F_GRIP:        return "Force grip";
        case SITHBIN_F_LIGHTNING:   return "Force lightning";
        case SITHBIN_F_DESTRUCTION: return "Destruction";
        case SITHBIN_F_DEADLYSIGHT: return "Deadly sight";
        case SITHBIN_F_FARSIGHT:    return "Far sight";
        case SITHBIN_F_PROJECT:     return "Projection";
        case SITHBIN_F_SABERTHROW:  return "Saber throw";
        case SITHBIN_F_PUSH:        return "Force push";
        case SITHBIN_F_CHAINLIGHT:  return "Chain lightning";
        case SITHBIN_BACTATANK:     return "Bacta tank";
        case SITHBIN_IRGOGGLES:     return "IR goggles";
        case SITHBIN_FIELDLIGHT:    return "Field light";
        case SITHBIN_KEYIMPERIAL:   return "Imperial key";
        case SITHBIN_WRENCH:        return "Wrench";
        case SITHBIN_DATADISK:      return "Data disk";
        case SITHBIN_KEYRED:        return "Red key";
        case SITHBIN_KEYBLUE:       return "Blue key";
        case SITHBIN_KEYYELLOW:     return "Yellow key";
        case SITHBIN_WRCHBLUE:      return "Blue wrench";
        case SITHBIN_WRCHYELLOW:    return "Yellow wrench";
        case SITHBIN_KEYGREEN:      return "Green key";
    }
    return NULL;
}

static void jkHudWheel_Rect(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    rdRect rect;
    rect.x = x;
    rect.y = y;
    rect.width = w;
    rect.height = h;
    std3D_DrawUIClearedRectRGBA(r, g, b, a, &rect);
}

static void jkHudWheel_Text(stdFont* pFont, int cx, int y, const char* pStr, int scale)
{
    if (!pFont || !pStr || !pStr[0])
        return;
    int w = (int)stdFont_DrawAsciiWidth(pFont, 0, 0, 9999, pStr, 1, 1.0) * scale;
    stdFont_DrawAsciiGPU(pFont, cx - w / 2, y, 9999, pStr, 1, (flex_t)scale);
}

void jkHudWheel_Draw(stdFont* pFont)
{
    if (jkHudWheel_openWheel < 0)
        return;
    if (!jkHudWheel_GameActive()) {
        jkHudWheel_Close(0);
        return;
    }

    int W = Video_menuBuffer.format.width;
    int H = Video_menuBuffer.format.height;
    int s = (int)(jkPlayer_hudScale + 0.5f);
    if (s < 1) s = 1;
    int fontH = pFont ? stdFont_GetHeight(pFont) * s : 10 * s;

    int cx = W / 2;
    int cy = H / 2;
    int box = 36 * s;
    int border = 2 * s;
    int n = jkHudWheel_numEntries;
    int radius = (n <= 4) ? 56 * s : (n <= 8 ? 72 * s : 92 * s);

    // Dim the view a little so the wheel reads clearly
    jkHudWheel_Rect(0, 0, W, H, 0, 0, 0, 96);

    for (int i = 0; i < n; i++)
    {
        float a = 2.0f * JKHUDWHEEL_PI * (float)i / (float)n;
        int x = cx + (int)lroundf(sinf(a) * (float)radius);
        int y = cy - (int)lroundf(cosf(a) * (float)radius);
        int bin = jkHudWheel_aEntries[i];
        int bSel = (i == jkHudWheel_selected);

        if (bSel)
            jkHudWheel_Rect(x - box / 2 - border, y - box / 2 - border, box + border * 2, box + border * 2, 0xFF, 0xC8, 0x3C, 0xE6);
        else
            jkHudWheel_Rect(x - box / 2 - border, y - box / 2 - border, box + border * 2, box + border * 2, 0x78, 0x78, 0x82, 0x90);
        jkHudWheel_Rect(x - box / 2, y - box / 2, box, box, 0x10, 0x10, 0x18, bSel ? 0xE6 : 0xB4);

        stdBitmap* pIcon = sithInventory_g_aTypes[bin].hudBitmap;
        if (pIcon && pIcon->mipSurfaces && pIcon->mipSurfaces[0]) {
            int iw = pIcon->mipSurfaces[0]->format.width;
            int ih = pIcon->mipSurfaces[0]->format.height;
            int k = s;
            while (k > 1 && (iw * k > box || ih * k > box))
                k--;
            std3D_DrawUIBitmap(pIcon, 0, (flex_t)(x - iw * k / 2), (flex_t)(y - ih * k / 2), NULL, (flex_t)k, 1);
        }
        else {
            const char* pShort = jkHudWheel_Name(bin, 1);
            char tmp[8];
            if (!pShort) {
                stdString_snprintf(tmp, sizeof(tmp), "%d", bin);
                pShort = tmp;
            }
            jkHudWheel_Text(pFont, x, y - fontH / 2, pShort, s);
        }
    }

    static const char* aTitles[JKHUDWHEEL_COUNT] = { "Weapons", "Force powers", "Items" };
    jkHudWheel_Text(pFont, cx, cy - fontH - s, aTitles[jkHudWheel_openWheel], s);
    if (n <= 0) {
        jkHudWheel_Text(pFont, cx, cy + s, "None", s);
    }
    else if (jkHudWheel_selected >= 0) {
        const char* pName = jkHudWheel_Name(jkHudWheel_aEntries[jkHudWheel_selected], 0);
        jkHudWheel_Text(pFont, cx, cy + s, pName ? pName : "", s);
    }
}

#else // !(SDL2_RENDER && QOL_IMPROVEMENTS)

int jkHudWheel_FilterButton(int wheel, int bRawDown) { return bRawDown; }
void jkHudWheel_FilterStick(int* pStickX, int* pStickY) {}
int jkHudWheel_IsOpen(void) { return 0; }
void jkHudWheel_Draw(stdFont* pFont) {}

#endif
