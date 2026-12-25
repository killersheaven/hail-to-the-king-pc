package com.killersheaven.hailtotheking;
/** No Android dependency: bounded restart-state decision, separately testable. */
public final class ResetPolicy {
    public static final long TIMEOUT_MS = 10000;
    public static final int WAIT = 0, RELAUNCH = 1, FAIL = 2;
    private ResetPolicy() {}
    public static boolean validPid(int oldPid,int ownPid) { return oldPid > 0 && oldPid != ownPid; }
    public static int decide(boolean oldAlive,long elapsedMs) {
        if (elapsedMs < 0 || elapsedMs >= TIMEOUT_MS) return FAIL;
        return oldAlive ? WAIT : RELAUNCH;
    }
}
