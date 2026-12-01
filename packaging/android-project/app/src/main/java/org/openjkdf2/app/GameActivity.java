package org.openjkdf2.app;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

import org.libsdl.app.SDLControllerManager;

import java.util.Hashtable;
import java.util.Locale;
import org.libsdl.app.SDLActivity;

/**
    SDL Activity
*/
public class GameActivity extends SDLActivity {

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (InstallHelperSAF.onActivityResult(requestCode, resultCode, data)) {
            return;
        }
        super.onActivityResult(requestCode, resultCode, data);
    }

    // Added: field diagnostics for "pad detected but no input" (Shield Tablet K1
    // + Shield Controller). Logs, under tag "OpenJKDF2Input": every input device
    // Android reports, and the first few gamepad/joystick events the activity
    // receives. Compare with the native "[padev]" lines to see where input stops.
    private static final String INPUT_TAG = "OpenJKDF2Input";
    private int mPadKeyEventsLogged = 0;
    private int mPadMotionEventsLogged = 0;

    private static boolean isPadSource(int sources) {
        return (sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
            || (sources & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
            || (sources & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD;
    }

    private static String describeDevice(InputDevice dev) {
        if (dev == null) return "(null device)";
        return "id=" + dev.getId() + " name='" + dev.getName() + "'"
            + String.format(" sources=0x%08x vid=%04x pid=%04x", dev.getSources(), dev.getVendorId(), dev.getProductId())
            + " virtual=" + dev.isVirtual();
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        try {
            for (int id : InputDevice.getDeviceIds()) {
                Log.i(INPUT_TAG, "Input device: " + describeDevice(InputDevice.getDevice(id)));
            }
        } catch (Exception e) {
            Log.w(INPUT_TAG, "Could not enumerate input devices", e);
        }
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (mPadKeyEventsLogged < 40 && isPadSource(event.getSource())) {
            mPadKeyEventsLogged++;
            Log.i(INPUT_TAG, "Key " + KeyEvent.keyCodeToString(event.getKeyCode())
                + " action=" + event.getAction()
                + String.format(" source=0x%08x", event.getSource())
                + " from " + describeDevice(event.getDevice()));
        }
        boolean handled = super.dispatchKeyEvent(event);
        if (mPadKeyEventsLogged <= 40 && isPadSource(event.getSource()) && !handled) {
            Log.i(INPUT_TAG, "  ^ not handled by SDL/view chain");
        }
        return handled;
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (mPadMotionEventsLogged < 20 && isPadSource(event.getSource())) {
            float x = event.getAxisValue(MotionEvent.AXIS_X), y = event.getAxisValue(MotionEvent.AXIS_Y);
            if (Math.abs(x) > 0.5f || Math.abs(y) > 0.5f) {
                mPadMotionEventsLogged++;
                Log.i(INPUT_TAG, "Motion x=" + x + " y=" + y
                    + String.format(" source=0x%08x", event.getSource())
                    + " from " + describeDevice(event.getDevice()));
            }
        }
        return super.dispatchGenericMotionEvent(event);
    }

    // Added: fallback joystick-motion dispatch. SDL's generic-motion listener lives on
    // SDLSurface only; while the text-input dummy view (SDLDummyEdit) holds window focus
    // (every on-screen keyboard session, e.g. the save-game name box), motion events are
    // delivered to that view instead and die there -- gamepad axes freeze at their last
    // value while button key-events (activity-dispatched) keep working. This fallback
    // only runs when the view chain did not consume the event.
    @Override
    public boolean onGenericMotionEvent(MotionEvent event) {
        if (event.getSource() == android.view.InputDevice.SOURCE_JOYSTICK) {
            if (SDLControllerManager.handleJoystickMotionEvent(event)) {
                return true;
            }
        }
        return super.onGenericMotionEvent(event);
    }
}
