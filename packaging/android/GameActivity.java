package io.github.saschb2b.openworkwork;

import android.content.Intent;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.WindowManager;
import java.io.File;
import java.util.ArrayList;
import java.util.Arrays;
import org.libsdl.app.SDLActivity;

/** SDL owns the native thread and lifecycle; game logic remains in its own library. */
public class GameActivity extends SDLActivity {
    static String[] libraries() {
        return new String[] { "SDL2", "realm_shared", "realm_sheet", "realm_jass", "realm_renderer",
            "realm_game", "realm_menu", "warcraft3" };
    }

    @Override protected void onCreate(Bundle state) {
        /* Deliver Android hardware/gesture Back as SDLK_AC_BACK (-> K_ESCAPE) instead of
         * abruptly killing an active match; normal Exit Game still terminates cleanly. */
        try {
            Os.setenv("SDL_ANDROID_TRAP_BACK_BUTTON", "1", true);
        } catch (ErrnoException ignored) {
            /* Fall back to SDL's default Back handling if setenv fails. */
        }
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    /** Translate Linux hid-nintendo D-pad scan codes (0x220..0x223) reported as KEYCODE_UNKNOWN
     *  so SDL2's Android gamepad driver receives them on Joy-Con and similar controllers. */
    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int dpad = event.getKeyCode() == KeyEvent.KEYCODE_UNKNOWN ? dpadFromScanCode(event) : 0;
        if (dpad != 0) {
            event = new KeyEvent(event.getDownTime(), event.getEventTime(), event.getAction(), dpad,
                event.getRepeatCount(), event.getMetaState(), event.getDeviceId(), event.getScanCode(),
                event.getFlags(), event.getSource());
        }
        return super.dispatchKeyEvent(event);
    }

    static int dpadFromScanCode(KeyEvent event) {
        int source = event.getSource();
        if ((source & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD
            && (source & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) return 0;
        switch (event.getScanCode()) {
        case 0x220: return KeyEvent.KEYCODE_DPAD_UP;
        case 0x221: return KeyEvent.KEYCODE_DPAD_DOWN;
        case 0x222: return KeyEvent.KEYCODE_DPAD_LEFT;
        case 0x223: return KeyEvent.KEYCODE_DPAD_RIGHT;
        default: return 0;
        }
    }

    @Override protected void onDestroy() {
        super.onDestroy();
        /* Isolated :game process: ensure stale native statics never survive an Activity finish. */
        if (isFinishing()) System.exit(0);
    }

    @Override protected String[] getLibraries() {
        if (!getIntent().getBooleanExtra("smoke", false)) return libraries();
        ArrayList<String> libs = new ArrayList<>(Arrays.asList(libraries()));
        libs.add(libs.size() - 1, "realm_smoke");
        return libs.toArray(new String[0]);
    }

    @Override protected String[] getArguments() {
        return arguments(getFilesDir(), getCacheDir(), getIntent());
    }

    /* Normal play waits for fresh loading input; smoke launches use their own fixture data. */
    static String[] arguments(File files, File cache, Intent intent) {
        boolean smoke = intent.getBooleanExtra("smoke", false);
        ArrayList<String> args = new ArrayList<>(Arrays.asList("-data", new File(files, "data").getAbsolutePath(),
            "+set", "com_maxfps", "60", "+set", "vid_native", "1", "+set", "vid_fullscreen", "1",
            "+set", "cl_loading_wait", "1", "+set", "sv_wait_for_begin", "1"));
        if (smoke) {
            args.set(1, new File(cache, "engine-smoke").getAbsolutePath());
            args.addAll(Arrays.asList("+dedicated", "1", "+test", "wc3_smoke.*"));
        }
        if (intent.getBooleanExtra("tft", false)) args.add("-tft");
        if (!smoke) {
            int profile = intent.getIntExtra("profile", 0), particles = intent.getIntExtra("particles", -1);
            if (profile >= 1 && profile <= 2) args.addAll(Arrays.asList("+set", "r_profile", Integer.toString(profile)));
            if (particles == 0 || particles == 1) args.addAll(Arrays.asList("+set", "r_particles", Integer.toString(particles)));
        }
        int frames = intent.getIntExtra("frames", 0);
        String map = intent.getStringExtra("map");
        if (map != null && map.matches("[A-Za-z0-9_./\\\\ ()-]+"))
            args.addAll(Arrays.asList("+map", map));
        if (frames > 0) args.addAll(Arrays.asList("+com_frame_limit", Integer.toString(frames)));
        return args.toArray(new String[0]);
    }
}
