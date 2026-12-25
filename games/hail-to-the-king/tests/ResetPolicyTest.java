import com.killersheaven.hailtotheking.ResetPolicy;
public final class ResetPolicyTest {
    public static void main(String[] args) {
        if (!ResetPolicy.validPid(10,11) || ResetPolicy.validPid(-1,11)||ResetPolicy.validPid(11,11)) throw new AssertionError();
        if (ResetPolicy.decide(true,0)!=ResetPolicy.WAIT || ResetPolicy.decide(true,9999)!=ResetPolicy.WAIT) throw new AssertionError();
        if (ResetPolicy.decide(false,9999)!=ResetPolicy.RELAUNCH || ResetPolicy.decide(true,10000)!=ResetPolicy.FAIL || ResetPolicy.decide(false,10000)!=ResetPolicy.FAIL || ResetPolicy.decide(false,-1)!=ResetPolicy.FAIL) throw new AssertionError();
        System.out.println("ResetPolicy bounded wait / relaunch / timeout / invalid PID PASS");
    }
}
