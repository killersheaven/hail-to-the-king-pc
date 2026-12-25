package com.killersheaven.hailtotheking;

import android.Manifest;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Process;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import android.provider.Settings;
import android.system.Os;

import java.io.File;

import org.libsdl.app.SDLActivity;

/* SDL's activity does the work (window, GLES context, audio, controllers); this names the
 * native libraries (SDL itself, then the game: libmain.so, entry SDL_main) and, on the first
 * start only, asks for read access to shared storage, so the game can find a disc image the
 * player already keeps on the device or SD card (a ROMs folder, Download...). Without it the
 * game still works with the disc copied into the app's own folder. */
public class HTTKActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected void onCreate(Bundle state) {
        publishStorageRoots();
        super.onCreate(state);
        SharedPreferences prefs = getSharedPreferences("httk", MODE_PRIVATE);
        if (prefs.getBoolean("asked_storage", false)) return;
        prefs.edit().putBoolean("asked_storage", true).apply();
        try {
            if (Build.VERSION.SDK_INT >= 30) {
                /* Android 11+: "All files access" is a switch in Settings, not a dialog */
                if (!Environment.isExternalStorageManager()) {
                    Intent i = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                                          Uri.parse("package:" + getPackageName()));
                    startActivity(i);
                }
            } else if (Build.VERSION.SDK_INT >= 23
                       && checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
                requestPermissions(new String[] { Manifest.permission.READ_EXTERNAL_STORAGE }, 1);
            }
        } catch (Exception e) {
            /* some devices have no such settings screen: the app folder still works */
        }
    }

    /* Called only after the player confirms Reset in the native menu. Request an
     * explicit foreground Activity in our own app, then let native exit normally.
     * A bounded wait avoids a stuck SDL/native thread if the UI cannot respond. */
    public boolean requestGameRestart() {
        final CountDownLatch accepted = new CountDownLatch(1);
        final boolean[] ok = {false};
        runOnUiThread(() -> {
            try {
                Intent i = new Intent(this, ResetActivity.class);
                i.putExtra("oldPid", Process.myPid());
                startActivity(i);
                ok[0] = true;
            } catch (Exception ignored) {
                // Native fallback tells the player to reopen manually.
            } finally {
                accepted.countDown();
            }
        });
        try { return accepted.await(2, TimeUnit.SECONDS) && ok[0]; }
        catch (InterruptedException e) { Thread.currentThread().interrupt(); return false; }
    }

    /* Tells the game (HTTK_STORAGE_ROOTS, ':'-separated) where internal storage and every SD
     * card are mounted, e.g. /storage/emulated/0 and /storage/1234-ABCD. Apps often can't list
     * /storage itself, so the game can't find SD cards on its own. Each volume's app folder is
     * <root>/Android/data/<app id>/files, which gives the root. */
    private void publishStorageRoots() {
        StringBuilder roots = new StringBuilder();
        try {
            for (File f : getExternalFilesDirs(null)) {
                if (f == null) continue;                 /* a volume that is not mounted */
                String p = f.getAbsolutePath();
                int i = p.indexOf("/Android/data/");
                if (i <= 0) continue;
                if (roots.length() > 0) roots.append(':');
                roots.append(p, 0, i);
            }
            Os.setenv("HTTK_STORAGE_ROOTS", roots.toString(), true);
        } catch (Exception e) {
            /* the game falls back to its own guesses */
        }
    }
}
