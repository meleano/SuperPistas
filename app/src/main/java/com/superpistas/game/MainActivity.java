package com.superpistas.game;

import android.app.NativeActivity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.view.Display;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;

public class MainActivity extends NativeActivity {
    static {
        System.loadLibrary("superpistas");
    }

    private Vibrator vibrator;

    @SuppressWarnings("deprecation")
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            VibratorManager vm = (VibratorManager) getSystemService(Context.VIBRATOR_MANAGER_SERVICE);
            if (vm != null) {
                vibrator = vm.getDefaultVibrator();
            }
        } else {
            vibrator = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        }

        enableImmersiveMode();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            enableImmersiveMode();
        }
    }

    @SuppressWarnings("deprecation")
    private void enableImmersiveMode() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                controller.setSystemBarsBehavior(
                        WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            View decorView = getWindow().getDecorView();
            decorView.setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_FULLSCREEN);
        }
    }

    // Called from C++ via JNI for tactile haptics on boost, landing, and checkpoint pass.
    @SuppressWarnings({"unused", "deprecation"})
    public void triggerHaptic(final int durationMs, final int amplitude) {
        if (vibrator == null || !vibrator.hasVibrator()) return;
        int clampedAmp = Math.max(1, Math.min(255, amplitude));
        int clampedDur = Math.max(5, Math.min(120, durationMs));
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            vibrator.vibrate(VibrationEffect.createOneShot(clampedDur, clampedAmp));
        } else {
            vibrator.vibrate(clampedDur);
        }
    }

    // Called from C++ via JNI to query display refresh rate (60Hz / 90Hz / 120Hz).
    @SuppressWarnings({"unused", "deprecation"})
    public float getDisplayRefreshRate() {
        Display display = (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
                ? getDisplay()
                : getWindowManager().getDefaultDisplay();
        return (display != null) ? display.getRefreshRate() : 60.0f;
    }

    // Called from C++ via JNI to know exact landscape orientation (ROTATION_90=1 vs ROTATION_270=3).
    @SuppressWarnings({"unused", "deprecation"})
    public int getDisplayRotation() {
        Display display = (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
                ? getDisplay()
                : getWindowManager().getDefaultDisplay();
        return (display != null) ? display.getRotation() : 1;
    }

    // Called from C++ via JNI to persist custom tracks and PBs in app internal storage.
    @SuppressWarnings("unused")
    public String getSaveDir() {
        return getFilesDir().getAbsolutePath();
    }

    // Called from C++ via JNI to copy a compact SP1:... track code to clipboard and open Android Share Sheet.
    @SuppressWarnings("unused")
    public void shareTrackCode(final String code) {
        if (code == null || code.isEmpty()) return;
        runOnUiThread(() -> {
            try {
                ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                if (cm != null) {
                    cm.setPrimaryClip(ClipData.newPlainText("SuperPistas", code));
                }
                Intent send = new Intent(Intent.ACTION_SEND);
                send.setType("text/plain");
                send.putExtra(Intent.EXTRA_SUBJECT, "SuperPistas - Circuito");
                send.putExtra(Intent.EXTRA_TEXT, "Prueba mi circuito en SuperPistas (copia y pulsa PEGAR en el Editor):\n" + code);
                startActivity(Intent.createChooser(send, "Compartir pista SuperPistas"));
            } catch (Throwable ignored) {
            }
        });
    }

    // Called from C++ via JNI to read a copied SP1:... track code from the Android clipboard.
    @SuppressWarnings("unused")
    public String readClipboardText() {
        final AtomicReference<String> result = new AtomicReference<>("");
        final CountDownLatch latch = new CountDownLatch(1);
        runOnUiThread(() -> {
            try {
                ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                if (cm != null && cm.hasPrimaryClip()) {
                    ClipData clip = cm.getPrimaryClip();
                    if (clip != null && clip.getItemCount() > 0) {
                        CharSequence txt = clip.getItemAt(0).coerceToText(MainActivity.this);
                        if (txt != null) {
                            result.set(txt.toString());
                        }
                    }
                }
            } catch (Throwable ignored) {
            } finally {
                latch.countDown();
            }
        });
        try {
            latch.await(400, TimeUnit.MILLISECONDS);
        } catch (InterruptedException ignored) {
        }
        return result.get();
    }
}
