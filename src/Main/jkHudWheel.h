#ifndef _JKHUDWHEEL_H
#define _JKHUDWHEEL_H

#include "types.h"

// Added (K1): weapon / Force power / item selection wheels for gamepads.
//
// Hold Y (weapons) or X (Force powers) to open a wheel; the left stick picks a
// slot and releasing the button selects it. A quick tap still performs whatever
// the button is bound to (next weapon / activate).

enum
{
    JKHUDWHEEL_WEAPONS = 0,
    JKHUDWHEEL_FORCE = 1,
    JKHUDWHEEL_ITEMS = 2,
    JKHUDWHEEL_COUNT = 3,
};

// Gamepad button filter: returns the state to report for the button's binding.
int jkHudWheel_FilterButton(int wheel, int bRawDown);

// While a wheel is open the left stick drives the wheel and reads as centred to the game.
void jkHudWheel_FilterStick(int* pStickX, int* pStickY);

int jkHudWheel_IsOpen(void);

// Draw the weapon models of an open weapon wheel (first-person/POV 3D pass).
void jkHudWheel_DrawModels(void);

// Full pass for the frame: clear depth, draw the models, flush. Call after the POV weapon.
void jkHudWheel_DrawModelsPass(void);

// Draw the open wheel (GPU HUD pass).
void jkHudWheel_Draw(stdFont* pFont);

#endif // _JKHUDWHEEL_H
