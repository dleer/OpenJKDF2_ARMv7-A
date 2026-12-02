#include "jkHudWheel.h"

// Added (K1): weapon / Force power / item selection wheels for gamepads.
// See jkHudWheel.h and docs/K1_RENDERING.md ("Controls").

#if defined(SDL2_RENDER) && defined(QOL_IMPROVEMENTS)

#include <math.h>
#include <stdlib.h>
#include <string.h>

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
#include "Engine/rdThing.h"
#include "Engine/rdCamera.h"
#include "Engine/sithCamera.h"
#include "Primitives/rdMatrix.h"
#include "Primitives/rdVector.h"
#include "Primitives/rdModel3.h"
#include "Cog/sithCogParse.h"
#include "Raster/rdCache.h"
#include "Engine/rdroid.h"
#include "General/stdHashtbl.h"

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
static void jkHudWheel_SetupModels(void);
static void jkHudWheel_FreeModels(void);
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
    jkHudWheel_SetupModels();
    if (!sithNet_isMulti)
        sithTime_k1Scale = JKHUDWHEEL_TIME_SCALE;
}

static void jkHudWheel_Close(int bApply)
{
    int wheel = jkHudWheel_openWheel;
    jkHudWheel_openWheel = -1;
    sithTime_k1Scale = 1.0f;
    jkHudWheel_FreeModels();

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

// ---------------------------------------------------------------------------
// Layout, shared by the 2D pass and the 3D weapon models
// ---------------------------------------------------------------------------

typedef struct jkHudWheelLayout
{
    int W, H;       // 2D buffer size (same pixels as the 3D canvas)
    int s;          // whole-number HUD scale
    int cx, cy;     // wheel centre
    int box;        // slot size
    int border;
    int radius;
    int fontH;
} jkHudWheelLayout;

static void jkHudWheel_GetLayout(jkHudWheelLayout* L, stdFont* pFont)
{
    L->W = Video_menuBuffer.format.width;
    L->H = Video_menuBuffer.format.height;
    L->s = (int)(jkPlayer_hudScale + 0.5f);
    if (L->s < 1) L->s = 1;
    // Big enough to read from the sofa: slots ~1/10 of the screen height
    int u = L->s;
    if (u < L->H / 360) u = L->H / 360;   // 3 at 1080p even with a 2x HUD
    L->s = u;
    L->cx = L->W / 2;
    L->cy = L->H / 2;
    L->box = 40 * u;
    L->border = (u + 1) / 2 + 1;
    // The ring sits well outside the centre text, whatever the slot count
    L->radius = 96 * u;
    int maxR = L->H / 2 - L->box / 2 - L->border - 4;
    if (L->radius > maxR) {
        L->radius = maxR;
    }
    L->fontH = (pFont ? stdFont_GetHeight(pFont) : 10) * L->s;
}

static void jkHudWheel_SlotPos(const jkHudWheelLayout* L, int i, int n, int* pX, int* pY)
{
    float a = 2.0f * JKHUDWHEEL_PI * (float)i / (float)(n > 0 ? n : 1);
    *pX = L->cx + (int)lroundf(sinf(a) * (float)L->radius);
    *pY = L->cy - (int)lroundf(cosf(a) * (float)L->radius);
}

// ---------------------------------------------------------------------------
// 3D weapon models: each weapon cog names its models ("weaponMesh" = the gun
// as held in third person, "povModel" = first-person view). They are drawn
// live in the first-person (POV) pass, in front of the scene, at the depth
// where they fill their slot, slowly turning; the selected one spins.
// ---------------------------------------------------------------------------

static rdThing jkHudWheel_aThings[JKHUDWHEEL_MAX_ENTRIES];
static rdModel3* jkHudWheel_aModels[JKHUDWHEEL_MAX_ENTRIES];
static rdVector3 jkHudWheel_aCenters[JKHUDWHEEL_MAX_ENTRIES];
static flex_t jkHudWheel_aRadii[JKHUDWHEEL_MAX_ENTRIES];
static rdMatrix34 jkHudWheel_aOrient[JKHUDWHEEL_MAX_ENTRIES]; // model axes -> side view
static int jkHudWheel_bModelsDrawn = 0;

static rdModel3* jkHudWheel_SymbolModel(sithCog* pCog, const char* pName)
{
    char name[32];
    stdString_SafeStrCopy(name, pName, sizeof(name));

    // Only the script's table has a hash for lookups; each cog instance keeps a
    // plain copy (same order) holding its own resolved values.
    SithCogSymbolTable* pScriptTable = pCog->pScript ? pCog->pScript->pSymbolTable : NULL;
    if (!pScriptTable || !pScriptTable->pHashtbl)
        return NULL;
    SithCogSymbol* pScriptSym = (SithCogSymbol*)stdHashtbl_Find(pScriptTable->pHashtbl, name);
    if (!pScriptSym || pScriptSym < pScriptTable->aSymbols
        || pScriptSym >= pScriptTable->aSymbols + pScriptTable->numUsedSymbols)
        return NULL;
    size_t symIdx = (size_t)(pScriptSym - pScriptTable->aSymbols);
    SithCogSymbol* pSym = pScriptSym;
    if (pCog->pSymbolTable && symIdx < pCog->pSymbolTable->numUsedSymbols)
        pSym = &pCog->pSymbolTable->aSymbols[symIdx];

    int idx = -1;
    if (pSym->val.type == SITHCOG_VALUE_INT)
        idx = pSym->val.data[0];
    else if (pSym->val.type == SITHCOG_VALUE_FLOAT)
        idx = (int)pSym->val.dataAsFloat[0];
    if (idx < 0)
        return NULL;

    SithWorld* pWorld = sithWorld_g_pCurrentWorld;
    if (idx & 0x8000) {
        pWorld = sithWorld_g_pStaticWorld;
        idx &= ~0x8000;
    }
    if (!pWorld || idx >= (int)pWorld->numModels)
        return NULL;
    return &pWorld->aModels[idx];
}

// Search the loaded models (level, then the static/master templates) for the
// world model that goes with a first-person model: JK names them with a shared
// prefix, e.g. bryv.3do (view, with hands) and bry0.3do (the gun on its own, as
// held in third person and as the pickup), sabv.3do / sab0.3do, and so on.
static rdModel3* jkHudWheel_FindSibling(rdModel3* pPov)
{
    char prefix[32];
    stdString_SafeStrCopy(prefix, pPov->filename, sizeof(prefix));
    char* pDot = strrchr(prefix, '.');
    if (pDot) *pDot = 0;
    size_t len = strlen(prefix);
    if (len >= 2 && (prefix[len - 1] == 'v' || prefix[len - 1] == 'V'))
        prefix[--len] = 0;
    if (len < 2)
        return NULL;

    rdModel3* pBest = NULL;
    int bestRank = 99;
    SithWorld* aWorlds[2] = { sithWorld_g_pCurrentWorld, sithWorld_g_pStaticWorld };
    for (int w = 0; w < 2; w++) {
        SithWorld* pWorld = aWorlds[w];
        if (!pWorld || !pWorld->aModels)
            continue;
        for (uint32_t m = 0; m < pWorld->numModels; m++) {
            rdModel3* pModel = &pWorld->aModels[m];
            if (pModel == pPov || __strnicmp(pModel->filename, prefix, len))
                continue;
            const char* pRest = pModel->filename + len;
            if (!pRest[0] || !__strnicmp(pRest, "v.", 2) || !__strnicmp(pRest, "v", 1) && pRest[1] && pRest[1] != '.')
                continue; // another view model
            // Prefer <prefix>0 (the gun alone), then any other single-character variant
            int rank = (pRest[0] == '0' && pRest[1] == '.') ? 0 : (pRest[1] == '.' ? 1 : 2);
            if (rank < bestRank) {
                bestRank = rank;
                pBest = pModel;
            }
        }
    }
    return pBest;
}

// ---------------------------------------------------------------------------
// Pickup models. A pickup is an item template with a model and a script; what
// makes it "the Bryar pickup" is code in that script, e.g. ChangeInv(player, 2, 1)
// when it's touched. So the compiled script is scanned for calls to the
// inventory verbs with a constant bin (an int literal, or a local int symbol
// holding one) and each weapon bin is mapped to the template's model. Works for
// DF2, MotS and mods without any name lists.
// ---------------------------------------------------------------------------

typedef struct jkHudWheelScanVal
{
    int bKnown;
    int value;
    const SithCogSymbol* pVerb; // set when the pushed symbol is one of the inventory verbs
} jkHudWheelScanVal;

static rdModel3* jkHudWheel_aPickupModels[SITHBIN_NUMBINS];
static const char* jkHudWheel_aPickupNames[SITHBIN_NUMBINS];
static SithWorld* jkHudWheel_pPickupWorld = NULL;
static SithWorld* jkHudWheel_pPickupStatic = NULL;

static const SithCogSymbol* jkHudWheel_GlobalVerb(const char* pName)
{
    char name[32];
    if (!sithCog_g_pSymbolTable)
        return NULL;
    stdString_SafeStrCopy(name, pName, sizeof(name));
    return sithCogParse_GetSymbol(sithCog_g_pSymbolTable, name);
}

static void jkHudWheel_ScanScript(SithCogScript* pScript, rdModel3* pModel, const char* pTemplateName)
{
    if (!pScript || !pScript->pCode || !pScript->pSymbolTable)
        return;
    const SithCogSymbol* aVerbs[3] = {
        jkHudWheel_GlobalVerb("changeinv"),
        jkHudWheel_GlobalVerb("setinv"),
        jkHudWheel_GlobalVerb("setinvavailable"),
    };

    jkHudWheelScanVal stack[32];
    int sp = 0;
    #define K1_PUSH(k, v, verb) do { if (sp == 32) { memmove(stack, stack + 1, sizeof(stack[0]) * 31); sp = 31; } \
        stack[sp].bKnown = (k); stack[sp].value = (v); stack[sp].pVerb = (verb); sp++; } while (0)
    #define K1_POP(n) do { sp -= (n); if (sp < 0) sp = 0; } while (0)

    uint32_t pos = 0;
    uint32_t size = pScript->codeSize;
    while (pos < size)
    {
        int op = pScript->pCode[pos++];
        switch (op)
        {
            case COG_OPCODE_PUSHINT:
                if (pos >= size) return;
                K1_PUSH(1, pScript->pCode[pos], NULL);
                pos++;
                break;
            case COG_OPCODE_PUSHFLOAT: {
                if (pos >= size) return;
                cog_flex_t f;
                memcpy(&f, &pScript->pCode[pos], sizeof(f));
                pos++;
                int iv = (int)f;
                K1_PUSH((cog_flex_t)iv == f, iv, NULL);
                break;
            }
            case COG_OPCODE_PUSHSYMBOL: {
                if (pos >= size) return;
                SithCogSymbol* pSym = sithCogParse_GetSymbolByID(pScript->pSymbolTable, (unsigned int)pScript->pCode[pos]);
                pos++;
                const SithCogSymbol* pVerb = NULL;
                for (int v = 0; v < 3; v++)
                    if (pSym && pSym == aVerbs[v]) pVerb = pSym;
                // A local int with a value (e.g. "int bin=2 local") counts as a constant
                int bKnown = (!pVerb && pSym && pSym->val.type == SITHCOG_VALUE_INT);
                K1_PUSH(bKnown, bKnown ? pSym->val.data[0] : 0, pVerb);
                break;
            }
            case COG_OPCODE_PUSHVECTOR:
                pos += 3;
                K1_PUSH(0, 0, NULL);
                break;
            case COG_OPCODE_ARRAYINDEX:
            case COG_OPCODE_ADD: case COG_OPCODE_SUB: case COG_OPCODE_MUL: case COG_OPCODE_DIV: case COG_OPCODE_MOD:
            case COG_OPCODE_CMPGT: case COG_OPCODE_CMPLS: case COG_OPCODE_CMPEQ: case COG_OPCODE_CMPLE:
            case COG_OPCODE_CMPGE: case COG_OPCODE_CMPAND: case COG_OPCODE_CMPOR: case COG_OPCODE_CMPNE:
            case COG_OPCODE_ANDI: case COG_OPCODE_ORI: case COG_OPCODE_XORI:
                K1_POP(2);
                K1_PUSH(0, 0, NULL);
                break;
            case COG_OPCODE_NEG:
            case COG_OPCODE_CMPFALSE:
                K1_POP(1);
                K1_PUSH(0, 0, NULL);
                break;
            case COG_OPCODE_ASSIGN:
                K1_POP(2);
                break;
            case COG_OPCODE_CALLFUNC:
                // Stack: ..., thing, bin, amount, verb  (all three verbs take that shape)
                if (sp >= 4 && stack[sp - 1].pVerb && stack[sp - 3].bKnown) {
                    int bin = stack[sp - 3].value;
                    if (bin > 0 && bin < SITHBIN_NUMBINS
                        && (sithInventory_g_aTypes[bin].flags & ITEMINFO_WEAPON)
                        && !jkHudWheel_aPickupModels[bin]) {
                        jkHudWheel_aPickupModels[bin] = pModel;
                        jkHudWheel_aPickupNames[bin] = pTemplateName;
                    }
                }
                sp = 0;
                break;
            case COG_OPCODE_GOFALSE:
            case COG_OPCODE_GOTRUE:
            case COG_OPCODE_GO:
            case COG_OPCODE_CALL:
                pos++;
                sp = 0;
                break;
            case COG_OPCODE_RET:
            default:
                sp = 0;
                break;
        }
    }
    #undef K1_PUSH
    #undef K1_POP
}

static void jkHudWheel_ScanWorldPickups(SithWorld* pWorld)
{
    if (!pWorld || !pWorld->aThingTemplates)
        return;
    for (int i = 0; i < pWorld->numThingTemplates; i++) {
        SithThing* pTpl = &pWorld->aThingTemplates[i];
        if (pTpl->type != SITH_THING_ITEM || !pTpl->pCog || !pTpl->pCog->pScript)
            continue;
        if (pTpl->renderData.type != RD_THING_MODEL3 || !pTpl->renderData.model3)
            continue;
#ifdef SITH_DEBUG_STRUCT_NAMES
        const char* pName = pTpl->aName;
#else
        const char* pName = NULL;
#endif
        jkHudWheel_ScanScript(pTpl->pCog->pScript, pTpl->renderData.model3, pName);
    }
}

static void jkHudWheel_BuildPickupMap(void)
{
    if (jkHudWheel_pPickupWorld == sithWorld_g_pCurrentWorld && jkHudWheel_pPickupStatic == sithWorld_g_pStaticWorld)
        return;
    memset(jkHudWheel_aPickupModels, 0, sizeof(jkHudWheel_aPickupModels));
    memset(jkHudWheel_aPickupNames, 0, sizeof(jkHudWheel_aPickupNames));
    jkHudWheel_pPickupWorld = sithWorld_g_pCurrentWorld;
    jkHudWheel_pPickupStatic = sithWorld_g_pStaticWorld;
    jkHudWheel_ScanWorldPickups(sithWorld_g_pStaticWorld);
    jkHudWheel_ScanWorldPickups(sithWorld_g_pCurrentWorld);
    for (int bin = 0; bin < SITHBIN_NUMBINS; bin++) {
        if (jkHudWheel_aPickupModels[bin])
            stdPlatform_Printf("jkHudWheel: pickup for bin %d: %s (%s)\n", bin,
                               jkHudWheel_aPickupModels[bin]->filename,
                               jkHudWheel_aPickupNames[bin] ? jkHudWheel_aPickupNames[bin] : "?");
    }
}

static rdModel3* jkHudWheel_ViewModel(int bin)
{
    if (bin <= 0 || bin >= SITHBIN_NUMBINS)
        return NULL;
    sithCog* pCog = sithInventory_g_aTypes[bin].cog;
    if (!pCog || !pCog->pSymbolTable)
        return NULL;
    return jkHudWheel_SymbolModel(pCog, "povmodel");
}

static rdModel3* jkHudWheel_WeaponModel(int bin)
{
    jkHudWheel_BuildPickupMap();
    if (bin > 0 && bin < SITHBIN_NUMBINS && jkHudWheel_aPickupModels[bin])
        return jkHudWheel_aPickupModels[bin];

    sithCog* pCog = sithInventory_g_aTypes[bin].cog;
    if (!pCog || !pCog->pSymbolTable)
        return NULL;
    rdModel3* pModel = jkHudWheel_SymbolModel(pCog, "weaponmesh");
    if (pModel)
        return pModel;
    rdModel3* pPov = jkHudWheel_SymbolModel(pCog, "povmodel");
    if (!pPov)
        return NULL;
    pModel = jkHudWheel_FindSibling(pPov);
    stdPlatform_Printf("jkHudWheel: bin %d view model %s -> %s\n", bin, pPov->filename, pModel ? pModel->filename : "(none, using view model)");
    return pModel ? pModel : pPov; // fists have only the view model
}

// Per-slot list of hierarchy nodes whose mesh is hidden (hands on held-weapon models)
#define JKHUDWHEEL_MAX_NODES (64)
static uint8_t jkHudWheel_aSkip[JKHUDWHEEL_MAX_ENTRIES][JKHUDWHEEL_MAX_NODES];
static uint32_t jkHudWheel_aNumNodes[JKHUDWHEEL_MAX_ENTRIES];

static int jkHudWheel_IsHandName(const char* pName)
{
    static const char* aParts[] = { "hand", "fist", "fing", "thumb", "palm", "glove", "arm" };
    char low[40];
    stdString_SafeStrCopy(low, pName, sizeof(low));
    for (char* c = low; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 'a' - 'A';
    for (size_t i = 0; i < sizeof(aParts) / sizeof(aParts[0]); i++)
        if (strstr(low, aParts[i])) return 1;
    return 0;
}

// Fit the model to its slot and turn it to a side view: its longest extent
// left-right, the middle one up-down, the thinnest facing the camera, keeping
// the model's own "up" where it is one of the candidates.
static void jkHudWheel_PrepareModel(int slot, rdModel3* pModel, int bHideHands)
{
    uint8_t* pSkip = jkHudWheel_aSkip[slot];
    memset(pSkip, 0, JKHUDWHEEL_MAX_NODES);
    jkHudWheel_aNumNodes[slot] = pModel->numHNodes < JKHUDWHEEL_MAX_NODES ? pModel->numHNodes : JKHUDWHEEL_MAX_NODES;
    if (bHideHands) {
        for (uint32_t n = 0; n < jkHudWheel_aNumNodes[slot]; n++) {
            rdHierarchyNode* pNode = &pModel->aHierarchyNodes[n];
            const char* pMeshName = (pModel->numGeos > 0 && (int)pNode->meshIdx >= 0 && pNode->meshIdx < pModel->aGeos[0].numMeshes)
                                    ? pModel->aGeos[0].aMeshes[pNode->meshIdx].name : "";
            if (jkHudWheel_IsHandName(pNode->name) || jkHudWheel_IsHandName(pMeshName)) {
                pSkip[n] = 1;
                stdPlatform_Printf("jkHudWheel: %s: hiding node %s (mesh %s)\n", pModel->filename, pNode->name, pMeshName);
            }
        }
    }

    // Bounds of the visible meshes (mesh vertices plus their node's offset)
    rdVector3 mn = {1e9f, 1e9f, 1e9f}, mx = {-1e9f, -1e9f, -1e9f};
    int any = 0;
    if (pModel->numGeos > 0) {
        rdGeoset* pGeo = &pModel->aGeos[0];
        for (uint32_t m = 0; m < pGeo->numMeshes; m++) {
            rdVector3 ofs = {0, 0, 0};
            int bHidden = 0;
            for (uint32_t n = 0; n < pModel->numHNodes; n++) {
                if ((int)pModel->aHierarchyNodes[n].meshIdx == (int)m) {
                    ofs = pModel->aHierarchyNodes[n].pos;
                    if (n < JKHUDWHEEL_MAX_NODES && pSkip[n]) bHidden = 1;
                    break;
                }
            }
            if (bHidden) continue;
            rdMesh* pMesh = &pGeo->aMeshes[m];
            for (int v = 0; v < pMesh->numVertices; v++) {
                rdVector3 p = pMesh->aVertices[v];
                p.x += ofs.x; p.y += ofs.y; p.z += ofs.z;
                if (p.x < mn.x) mn.x = p.x;
                if (p.x > mx.x) mx.x = p.x;
                if (p.y < mn.y) mn.y = p.y;
                if (p.y > mx.y) mx.y = p.y;
                if (p.z < mn.z) mn.z = p.z;
                if (p.z > mx.z) mx.z = p.z;
                any = 1;
            }
        }
    }
    if (!any && bHideHands) {
        // Everything matched a hand name: show the whole model instead of nothing
        jkHudWheel_PrepareModel(slot, pModel, 0);
        return;
    }
    rdVector3* pCenter = &jkHudWheel_aCenters[slot];
    if (!any) {
        pCenter->x = pCenter->y = pCenter->z = 0.0f;
        jkHudWheel_aRadii[slot] = pModel->radius > 0.0f ? pModel->radius : 0.05f;
        rdMatrix_Identity34(&jkHudWheel_aOrient[slot]);
        return;
    }
    pCenter->x = (mn.x + mx.x) * 0.5f;
    pCenter->y = (mn.y + mx.y) * 0.5f;
    pCenter->z = (mn.z + mx.z) * 0.5f;
    flex_t ext[3] = { mx.x - mn.x, mx.y - mn.y, mx.z - mn.z };

    // Longest axis -> screen right, middle -> up, shortest -> toward the viewer
    int order[3] = {0, 1, 2};
    for (int i = 0; i < 2; i++)
        for (int j = i + 1; j < 3; j++)
            if (ext[order[j]] > ext[order[i]]) { int t = order[i]; order[i] = order[j]; order[j] = t; }
    int aLong = order[0], aMid = order[1], aShort = order[2];
    // A model that already stands up (z is not its thinnest axis and nearly as tall as
    // its middle extent) keeps z as up, so pickups don't end up on their sides.
    if (aShort != 2 && aMid != 2 && ext[2] > 0.7f * ext[aMid]) { int t = aMid; aMid = 2; if (aLong == 2) aLong = t; else aShort = t; }

    // Build the 3x3 map: column k = where model axis k goes (camera: x right, y forward, z up)
    rdVector3 img[3];
    memset(img, 0, sizeof(img));
    img[aLong].x = 1.0f;
    img[aMid].z = 1.0f;
    // Right-handed: shortest axis image = cross(img[a], img[b]) for the (a, b, c) cyclic order
    rdVector3 c;
    int a0 = aShort == 0 ? 1 : 0;           // the two axes other than aShort, in cyclic order
    int a1 = 3 - aShort - a0;
    if ((a0 + 1) % 3 != a1) { int t = a0; a0 = a1; a1 = t; }
    rdVector_Cross3(&c, &img[a0], &img[a1]);
    img[aShort] = c;

    rdMatrix34* pM = &jkHudWheel_aOrient[slot];
    pM->rvec = img[0];
    pM->lvec = img[1];
    pM->uvec = img[2];
    pM->scale.x = pM->scale.y = pM->scale.z = 0.0f;

    rdVector3 half = { ext[0] * 0.5f, ext[1] * 0.5f, ext[2] * 0.5f };
    jkHudWheel_aRadii[slot] = rdVector_Len3(&half);
    if (jkHudWheel_aRadii[slot] < 0.001f)
        jkHudWheel_aRadii[slot] = 0.001f;
}

static void jkHudWheel_FreeModels(void)
{
    for (int i = 0; i < JKHUDWHEEL_MAX_ENTRIES; i++) {
        if (jkHudWheel_aModels[i]) {
            rdThing_FreeEntry(&jkHudWheel_aThings[i]);
            jkHudWheel_aModels[i] = NULL;
        }
    }
}

static void jkHudWheel_SetupModels(void)
{
    jkHudWheel_FreeModels();
    if (jkHudWheel_openWheel != JKHUDWHEEL_WEAPONS)
        return;
    SithThing* pPlayer = jkHudWheel_Player();
    for (int i = 0; i < jkHudWheel_numEntries; i++) {
        int bin = jkHudWheel_aEntries[i];
        rdModel3* pModel = jkHudWheel_WeaponModel(bin);
        int bPickup = (bin > 0 && bin < SITHBIN_NUMBINS && pModel && pModel == jkHudWheel_aPickupModels[bin]);
        int bViewModel = (pModel && pModel == jkHudWheel_ViewModel(bin)); // fists: the hands ARE the weapon
        stdPlatform_Printf("jkHudWheel: weapon bin %d model %s%s\n", bin, pModel ? pModel->filename : "(none)", bPickup ? " (pickup)" : "");
        if (!pModel)
            continue;
        rdThing_NewEntry(&jkHudWheel_aThings[i], pPlayer);
        if (!rdThing_SetModel3(&jkHudWheel_aThings[i], pModel)) {
            rdThing_FreeEntry(&jkHudWheel_aThings[i]);
            continue;
        }
        jkHudWheel_aModels[i] = pModel;
        jkHudWheel_PrepareModel(i, pModel, !bPickup && !bViewModel);
    }
}

static void jkHudWheel_SlotColors(int bSel, uint8_t* r, uint8_t* g, uint8_t* b, uint8_t* a)
{
    if (bSel) { *r = 0x6E; *g = 0x52; *b = 0x18; *a = 0xD0; } // warm gold tint
    else      { *r = 0x10; *g = 0x12; *b = 0x1A; *a = 0xB0; } // dark slate
}

void jkHudWheel_DrawModels(void)
{
    if (jkHudWheel_openWheel != JKHUDWHEEL_WEAPONS || !jkHudWheel_GameActive())
        return;
    SithCamera* pCam = sithCamera_g_pCurCamera;
    if (!pCam || !pCam->rdCamera.pCanvas || pCam->rdCamera.focalLength <= 0.0f)
        return;

    jkHudWheelLayout L;
    jkHudWheel_GetLayout(&L, NULL);
    int n = jkHudWheel_numEntries;

    // Slot backgrounds go into the 3D scene first: the 2D layer is drawn after the
    // scene, so a background there would cover the models.
    for (int i = 0; i < n; i++) {
        if (!jkHudWheel_aModels[i])
            continue;
        int x, y;
        jkHudWheel_SlotPos(&L, i, n, &x, &y);
        uint8_t r, g, b, a;
        jkHudWheel_SlotColors(i == jkHudWheel_selected, &r, &g, &b, &a);
        std3D_K1_DrawSceneRect(x - L.box / 2, y - L.box / 2, L.box, L.box, r, g, b, a);
    }
    std3D_ClearZBuffer();

    flex_t focal = pCam->rdCamera.focalLength;
    flex_t halfW = pCam->rdCamera.pCanvas->half_screen_width;
    flex_t halfH = pCam->rdCamera.pCanvas->half_screen_height;
    flex_t toCanvasX = (halfW * 2.0f) / (flex_t)L.W;
    flex_t toCanvasY = (halfH * 2.0f) / (flex_t)L.H;

    rdCamera_SetAmbientLight(&pCam->rdCamera, 0.9f);

    flex_t t = (flex_t)stdPlatform_GetTimeMsec() * 0.001f;
    for (int i = 0; i < n; i++)
    {
        if (!jkHudWheel_aModels[i])
            continue;
        int sx, sy;
        jkHudWheel_SlotPos(&L, i, n, &sx, &sy);
        flex_t px = ((flex_t)sx * toCanvasX) - halfW;
        flex_t py = ((flex_t)sy * toCanvasY) - halfH;
        flex_t boxCanvas = (flex_t)L.box * toCanvasY * 0.9f;
        flex_t depth = focal * (2.0f * jkHudWheel_aRadii[i]) / boxCanvas;

        rdVector3 pos;
        pos.x = px * depth / focal;
        pos.y = depth;
        pos.z = -py * depth / focal;

        // Turn around the vertical axis (full spin when selected, a gentle sway
        // otherwise), then tilt a little toward the viewer
        rdVector3 pyrSpin = { 0.0f, (i == jkHudWheel_selected) ? fmodf(t * 90.0f, 360.0f) : 18.0f * sinf(t * 1.4f + (flex_t)i), 0.0f };
        rdVector3 pyrTilt = { 15.0f, 0.0f, 0.0f };
        rdMatrix34 spin, tilt;
        rdMatrix_BuildRotate34(&spin, &pyrSpin);
        rdMatrix_BuildRotate34(&tilt, &pyrTilt);

        rdVector3 negCenter = jkHudWheel_aCenters[i];
        rdVector_Neg3Acc(&negCenter);

        rdMatrix34 mat;
        rdMatrix_Copy34(&mat, &pCam->orient);
        rdMatrix_PreTranslate34(&mat, &pos);
        rdMatrix_PreMultiply34(&mat, &tilt);
        rdMatrix_PreMultiply34(&mat, &spin);
        rdMatrix_PreMultiply34(&mat, &jkHudWheel_aOrient[i]);
        rdMatrix_PreTranslate34(&mat, &negCenter);

        rdModel3_k1pSkipNodeMesh = jkHudWheel_aSkip[i];
        rdModel3_k1numSkipNodes = jkHudWheel_aNumNodes[i];
        rdThing_Draw(&jkHudWheel_aThings[i], &mat);
        rdCache_Flush(); // draw now, while this model's skip list is active
        rdModel3_k1pSkipNodeMesh = NULL;
        rdModel3_k1numSkipNodes = 0;
    }
    jkHudWheel_bModelsDrawn = 1;
}

void jkHudWheel_DrawModelsPass(void)
{
    if (jkHudWheel_openWheel != JKHUDWHEEL_WEAPONS || !jkHudWheel_GameActive())
        return;
    SithCamera* pCam = sithCamera_g_pCurCamera;
    if (!pCam)
        return;
    flex_t savedAmbient = pCam->rdCamera.ambientLight;
    std3D_ClearZBuffer();
    rdSetZBufferMethod(RD_ZBUFFER_READ_WRITE);
    jkHudWheel_DrawModels();
    rdCache_Flush();
    rdCamera_SetAmbientLight(&pCam->rdCamera, savedAmbient);
}

static void jkHudWheel_Rect(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t a);


void jkHudWheel_Draw(stdFont* pFont)
{
    int bModels = jkHudWheel_bModelsDrawn;
    jkHudWheel_bModelsDrawn = 0;

    if (jkHudWheel_openWheel < 0)
        return;
    if (!jkHudWheel_GameActive()) {
        jkHudWheel_Close(0);
        return;
    }

    jkHudWheelLayout L;
    jkHudWheel_GetLayout(&L, pFont);
    int n = jkHudWheel_numEntries;
    int s = L.s;

    // The 3D models are already in the frame, under this 2D pass: don't cover them
    if (!bModels)
        jkHudWheel_Rect(0, 0, L.W, L.H, 0, 0, 0, 96);

    for (int i = 0; i < n; i++)
    {
        int x, y;
        jkHudWheel_SlotPos(&L, i, n, &x, &y);
        int bin = jkHudWheel_aEntries[i];
        int bSel = (i == jkHudWheel_selected);
        int bModel = bModels && jkHudWheel_aModels[i];

        // Borderless slots: a background, warm and brighter for the selected one.
        // Weapon models have theirs drawn in the 3D pass, under the model.
        if (!bModel) {
            uint8_t r, g, b, a;
            jkHudWheel_SlotColors(bSel, &r, &g, &b, &a);
            jkHudWheel_Rect(x - L.box / 2, y - L.box / 2, L.box, L.box, r, g, b, a);
        }

        if (bModel)
            continue;

        stdBitmap* pIcon = sithInventory_g_aTypes[bin].hudBitmap;
        if (pIcon && pIcon->mipSurfaces && pIcon->mipSurfaces[0]) {
            int iw = pIcon->mipSurfaces[0]->format.width;
            int ih = pIcon->mipSurfaces[0]->format.height;
            int k = L.box / (iw > ih ? iw : ih);
            if (k < 1) k = 1;
            std3D_DrawUIBitmap(pIcon, 0, (flex_t)(x - iw * k / 2), (flex_t)(y - ih * k / 2), NULL, (flex_t)k, 1);
        }
        else {
            const char* pShort = jkHudWheel_Name(bin, 1);
            char tmp[8];
            if (!pShort) {
                stdString_snprintf(tmp, sizeof(tmp), "%d", bin);
                pShort = tmp;
            }
            int ts = s;
            while (ts > 1 && pFont && (int)stdFont_DrawAsciiWidth(pFont, 0, 0, 9999, pShort, 1, 1.0) * ts > L.box - 2)
                ts--;
            jkHudWheel_Text(pFont, x, y - (L.fontH / s) * ts / 2, pShort, ts);
        }
    }

    // Centre: wheel title and the picked entry's name on a dark plate that never
    // reaches under a slot. The plate is as wide as the text needs, limited by the
    // slots whose boxes overlap its rows; the text shrinks if it still doesn't fit.
    static const char* aTitles[JKHUDWHEEL_COUNT] = { "Weapons", "Force powers", "Items" };
    const char* pTitle = aTitles[jkHudWheel_openWheel];
    const char* pName = (n <= 0) ? "None" : ((jkHudWheel_selected >= 0) ? jkHudWheel_Name(jkHudWheel_aEntries[jkHudWheel_selected], 0) : "");
    if (!pName) pName = "";

    int ts = s;
    for (;;)
    {
        int lineH = (L.fontH / s) * ts;
        int pad = 3 * ts;
        int plateTop = L.cy - lineH - pad;
        int plateBot = L.cy + lineH + pad;

        // Free half-width between the slots that share the plate's rows
        int freeHalf = L.W / 2;
        for (int i = 0; i < n; i++) {
            int x, y;
            jkHudWheel_SlotPos(&L, i, n, &x, &y);
            int half = L.box / 2 + L.border * 2;
            if (y + half < plateTop || y - half > plateBot)
                continue;
            int gap = abs(x - L.cx) - half - 2 * ts;
            if (gap < freeHalf) freeHalf = gap;
        }

        int wTitle = pFont ? (int)stdFont_DrawAsciiWidth(pFont, 0, 0, 9999, pTitle, 1, 1.0) * ts : 0;
        int wName = pFont ? (int)stdFont_DrawAsciiWidth(pFont, 0, 0, 9999, pName, 1, 1.0) * ts : 0;
        int needHalf = ((wTitle > wName ? wTitle : wName) / 2) + pad * 2;

        if (needHalf <= freeHalf || ts <= 1) {
            int half = needHalf < freeHalf ? needHalf : freeHalf;
            if (half < 0) half = needHalf;
            jkHudWheel_Rect(L.cx - half, plateTop, half * 2, plateBot - plateTop, 0, 0, 0, 0xA0);
            jkHudWheel_Text(pFont, L.cx, L.cy - lineH - ts, pTitle, ts);
            jkHudWheel_Text(pFont, L.cx, L.cy + ts, pName, ts);
            break;
        }
        ts--;
    }
}

#else // !(SDL2_RENDER && QOL_IMPROVEMENTS)

int jkHudWheel_FilterButton(int wheel, int bRawDown) { return bRawDown; }
void jkHudWheel_FilterStick(int* pStickX, int* pStickY) {}
int jkHudWheel_IsOpen(void) { return 0; }
void jkHudWheel_Draw(stdFont* pFont) {}
void jkHudWheel_DrawModels(void) {}
void jkHudWheel_DrawModelsPass(void) {}

#endif
