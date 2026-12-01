package org.openjkdf2.app;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;
import android.view.InputDevice;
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

    // Added: controller diagnostics. Logs every input device Android reports at
    // startup (tag "OpenJKDF2Input"), with VID/PID and input sources -- the first
    // thing to check in a logcat when a controller misbehaves.
    private static final String INPUT_TAG = "OpenJKDF2Input";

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
