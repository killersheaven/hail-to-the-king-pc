package com.killersheaven.hailtotheking;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.os.SystemClock;
import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;
import android.view.Gravity;
import android.widget.TextView;

/** Internal foreground trampoline in :reset. Waits for the old native game to
 * exit normally; it never kills anything, clears data or uses an alarm. */
public final class ResetActivity extends Activity {
    private final Handler handler = new Handler(Looper.getMainLooper());
    private TextView status;
    private int oldPid;
    private long started;
    private boolean finished;
    @Override public void onCreate(Bundle bundle) {
        super.onCreate(bundle);
        status = new TextView(this);
        status.setGravity(Gravity.CENTER);
        status.setTextSize(24);
        status.setText("Restarting Hail to the King...");
        setContentView(status);
        oldPid = getIntent().getIntExtra("oldPid", -1);
        started = SystemClock.elapsedRealtime();
        if (!ResetPolicy.validPid(oldPid, Process.myPid())) { fail(); return; }
        handler.post(check);
    }
    private boolean oldAlive() {
        try { Os.kill(oldPid, 0); return true; } // signal 0 is existence check only
        catch (ErrnoException e) { return e.errno != OsConstants.ESRCH; } // unknown/denied: fail closed
        catch (RuntimeException e) { return true; }
    }
    private final Runnable check = new Runnable() {
        @Override public void run() {
            if (finished || isFinishing()) return;
            int result = ResetPolicy.decide(oldAlive(), SystemClock.elapsedRealtime() - started);
            if (result == ResetPolicy.WAIT) { handler.postDelayed(this, 100); return; }
            if (result == ResetPolicy.FAIL) { fail(); return; }
            finished = true;
            try {
                Intent next = new Intent();
                next.setClassName(getPackageName(), "com.killersheaven.hailtotheking.HTTKActivity");
                next.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
                startActivity(next);
                finish();
            } catch (Exception ignored) { fail(); }
        }
    };
    private void fail() {
        finished = true;
        status.setText("Could not restart automatically. Tap here, then reopen Hail to the King.");
        status.setOnClickListener(view -> finish());
    }
    @Override protected void onDestroy() {
        handler.removeCallbacks(check);
        super.onDestroy();
    }
}
