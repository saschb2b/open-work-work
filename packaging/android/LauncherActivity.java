package io.github.saschb2b.openworkwork;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.util.Log;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;

/** Platform launcher: imports local archives before creating the SDL/game process. */
public class LauncherActivity extends Activity {
    static { System.loadLibrary("mpqcheck"); }
    static native boolean checkArchive(String path);
    private TextView status;
    private Button choose, roc, tft;
    private boolean busy;

    private File dataDirectory() { return new File(getFilesDir(), "data"); }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private StateListDrawable buttonBackground() {
        int radius = dp(8);
        GradientDrawable focused = new GradientDrawable();
        focused.setColor(0xFF1F2B3D);
        focused.setCornerRadius(radius);
        focused.setStroke(dp(3), 0xFFD8B26C);

        GradientDrawable pressed = new GradientDrawable();
        pressed.setColor(0xFF2B3C54);
        pressed.setCornerRadius(radius);
        pressed.setStroke(dp(2), 0xFFF2D492);

        GradientDrawable disabled = new GradientDrawable();
        disabled.setColor(0xFF12161F);
        disabled.setCornerRadius(radius);
        disabled.setStroke(dp(1), 0xFF252C3A);

        GradientDrawable normal = new GradientDrawable();
        normal.setColor(0xFF18202D);
        normal.setCornerRadius(radius);
        normal.setStroke(dp(1), 0xFF39465E);

        StateListDrawable states = new StateListDrawable();
        states.addState(new int[] { -android.R.attr.state_enabled }, disabled);
        states.addState(new int[] { android.R.attr.state_pressed }, pressed);
        states.addState(new int[] { android.R.attr.state_focused }, focused);
        states.addState(new int[] {}, normal);
        return states;
    }

    private Button makeButton(String label, View.OnClickListener onClick) {
        Button button = new Button(this);
        button.setText(label);
        button.setAllCaps(false);
        button.setTextSize(18);
        button.setTextColor(Color.WHITE);
        button.setBackground(buttonBackground());
        button.setFocusable(true);
        button.setPadding(dp(20), dp(14), dp(20), dp(14));
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        params.topMargin = dp(12);
        button.setLayoutParams(params);
        button.setOnClickListener(onClick);
        return button;
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        ScrollView scroller = new ScrollView(this);
        scroller.setBackgroundColor(0xFF0B0D11);
        scroller.setFillViewport(true);

        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(28), dp(24), dp(28), dp(24));

        TextView title = new TextView(this);
        title.setText("Open Work Work");
        title.setTextSize(26);
        title.setTextColor(0xFFF2E6CE);
        panel.addView(title);

        status = new TextView(this);
        status.setTextSize(16);
        status.setTextColor(0xFFC5CDD9);
        status.setPadding(0, dp(8), 0, dp(8));
        panel.addView(status);

        choose = makeButton("Import Warcraft III MPQs", view -> {
            Intent picker = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            picker.setType("*/*");
            picker.addCategory(Intent.CATEGORY_OPENABLE);
            picker.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
            try {
                startActivityForResult(picker, 1);
            } catch (ActivityNotFoundException error) {
                failed(new IOException("No file picker is available on this device."));
            }
        });
        panel.addView(choose);

        roc = makeButton("Play Reign of Chaos", view -> startGame(false));
        panel.addView(roc);

        tft = makeButton("Play The Frozen Throne", view -> startGame(true));
        panel.addView(tft);

        TextView hint = new TextView(this);
        hint.setText("Controller: D-pad to move  ·  A to select  ·  B to exit");
        hint.setTextSize(14);
        hint.setTextColor(0xFF8C97AA);
        hint.setPadding(0, dp(16), 0, 0);
        panel.addView(hint);

        scroller.addView(panel);
        setContentView(scroller);
        updateStatus();
        if (getIntent().getBooleanExtra("play", false) && roc.isEnabled())
            startGame(getIntent().getBooleanExtra("tft", false));
    }

    private void updateStatus() {
        File data = dataDirectory();
        boolean base = new File(data, "war3.mpq").isFile();
        boolean expansion = base && new File(data, "war3x.mpq").isFile();
        status.setText(base ? "War3.mpq is installed. Import additional language or expansion MPQs as needed."
            : "Import your classic Warcraft III archives. War3.mpq is required. Game data is not included.");
        choose.setEnabled(!busy);
        roc.setEnabled(base && !busy);
        tft.setEnabled(expansion && !busy);
        choose.setTextColor(choose.isEnabled() ? Color.WHITE : 0xFF667084);
        roc.setTextColor(roc.isEnabled() ? Color.WHITE : 0xFF667084);
        tft.setTextColor(tft.isEnabled() ? Color.WHITE : 0xFF667084);
        ensureButtonFocus();
    }

    private void ensureButtonFocus() {
        View current = getCurrentFocus();
        if (current instanceof Button && current.isEnabled()) return;
        Button target = tft.isEnabled() ? tft : (roc.isEnabled() ? roc : choose);
        if (target.isEnabled()) target.requestFocus();
    }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int dpad = event.getKeyCode() == KeyEvent.KEYCODE_UNKNOWN ? GameActivity.dpadFromScanCode(event) : 0;
        if (dpad != 0) {
            event = new KeyEvent(event.getDownTime(), event.getEventTime(), event.getAction(), dpad,
                event.getRepeatCount(), event.getMetaState(), event.getDeviceId(), event.getScanCode(),
                event.getFlags(), event.getSource());
        }
        int code = event.getKeyCode();
        if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
            if (code == KeyEvent.KEYCODE_BUTTON_A) {
                View current = getCurrentFocus();
                if (current instanceof Button && current.isEnabled()) {
                    current.performClick();
                } else {
                    ensureButtonFocus();
                }
                return true;
            }
            if (code == KeyEvent.KEYCODE_BUTTON_B || code == KeyEvent.KEYCODE_BACK) {
                if (!busy) finish();
                return true;
            }
        }
        if (event.getAction() == KeyEvent.ACTION_UP
            && (code == KeyEvent.KEYCODE_BUTTON_A || code == KeyEvent.KEYCODE_BUTTON_B || code == KeyEvent.KEYCODE_BACK)) {
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    private void failed(Exception error) {
        Log.e("OpenWorkWork", "Import/startup failed", error);
        busy = false;
        updateStatus();
        new AlertDialog.Builder(this).setTitle("Could not prepare Warcraft III").setMessage(error.getMessage())
            .setPositiveButton("OK", null).show();
    }

    @Override protected void onActivityResult(int request, int result, Intent intent) {
        super.onActivityResult(request, result, intent);
        if (request != 1 || result != RESULT_OK || intent == null) return;
        ArrayList<Uri> uris = new ArrayList<>();
        if (intent.getClipData() != null) {
            for (int i = 0; i < intent.getClipData().getItemCount(); i++) uris.add(intent.getClipData().getItemAt(i).getUri());
        } else if (intent.getData() != null) uris.add(intent.getData());
        busy = true;
        updateStatus();
        new Thread(() -> {
            try {
                for (Uri uri : uris) {
                    String name;
                    long size = -1;
                    try (Cursor cursor = getContentResolver().query(uri,
                            new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE }, null, null, null)) {
                        if (cursor == null || !cursor.moveToFirst()) throw new IOException("Cannot read selected file metadata");
                        name = ArchiveStore.archiveName(cursor.getString(0));
                        if (!cursor.isNull(1)) size = cursor.getLong(1);
                    }
                    final String current = name;
                    runOnUiThread(() -> status.setText("Importing " + current + "…"));
                    ArchiveStore.copy(dataDirectory(), name, getContentResolver().openInputStream(uri), size,
                        LauncherActivity::checkArchive);
                    Log.i("OpenWorkWork", "Imported " + name);
                }
                runOnUiThread(() -> { busy = false; updateStatus(); });
            } catch (Exception error) { runOnUiThread(() -> failed(error)); }
        }, "MPQ import").start();
    }

    /* Assets stay separate from retail data and are refreshed from this APK before each launch. */
    static void installAssets(Context context, String path) throws IOException {
        String[] children = context.getAssets().list(path);
        File destination = new File(context.getFilesDir(), path);
        if (children != null && children.length > 0) {
            if (!destination.isDirectory() && !destination.mkdirs()) throw new IOException("Cannot create " + path);
            for (String child : children) installAssets(context, path + "/" + child);
        } else {
            try (InputStream input = context.getAssets().open(path); FileOutputStream output = new FileOutputStream(destination)) {
                byte[] buffer = new byte[16384];
                int count;
                while ((count = input.read(buffer)) != -1) output.write(buffer, 0, count);
            }
        }
    }

    private void startGame(boolean expansion) {
        /* A bounded diagnostic run must not affect subsequent Play button launches. */
        final int frames = getIntent().getIntExtra("frames", 0);
        final int profile = getIntent().getIntExtra("profile", 0), particles = getIntent().getIntExtra("particles", -1);
        final String map = getIntent().getStringExtra("map");
        getIntent().removeExtra("frames");
        getIntent().removeExtra("map");
        getIntent().removeExtra("profile");
        getIntent().removeExtra("particles");
        busy = true;
        updateStatus();
        status.setText("Preparing game…");
        new Thread(() -> {
            try {
                installAssets(this, "share");
                runOnUiThread(() -> {
                    Intent game = new Intent(this, GameActivity.class);
                    game.putExtra("tft", expansion);
                    game.putExtra("frames", frames);
                    game.putExtra("profile", profile);
                    game.putExtra("particles", particles);
                    if (map != null) game.putExtra("map", map);
                    startActivity(game);
                    busy = false;
                    updateStatus();
                });
            } catch (Exception error) { runOnUiThread(() -> failed(error)); }
        }, "Game assets").start();
    }
}
