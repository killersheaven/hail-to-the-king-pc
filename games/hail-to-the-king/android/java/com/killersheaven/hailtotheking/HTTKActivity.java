package com.killersheaven.hailtotheking;

import android.Manifest;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;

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
}
