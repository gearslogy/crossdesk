package cn.crossdesk.mobile;

import org.junit.Test;
import static org.junit.Assert.*;

public class NetworkBypassTest {
    @Test public void rejectsVpnAndNonInternetNetworks() {
        assertEquals(-1, NetworkBypass.candidateScore(false, true, false, true, false, true, false));
        assertEquals(-1, NetworkBypass.candidateScore(true, false, false, true, false, true, false));
        assertEquals(-1, NetworkBypass.candidateScore(true, true, true, true, false, true, false));
    }

    @Test public void prefersValidatedWifiOverCellularAndUnknownNetworks() {
        int wifi = NetworkBypass.candidateScore(true, true, false, true, false, true, false);
        int cellular = NetworkBypass.candidateScore(true, true, false, true, false, false, true);
        int unvalidatedWifi = NetworkBypass.candidateScore(true, true, false, false, false, true, false);
        int unknown = NetworkBypass.candidateScore(true, true, false, false, false, false, false);
        assertTrue(wifi > cellular);
        assertTrue(cellular > unvalidatedWifi);
        assertTrue(unvalidatedWifi > unknown);
        assertTrue(unknown > 0);
    }

    @Test public void prefersValidatedEthernetOverWifi() {
        int ethernet = NetworkBypass.candidateScore(true, true, false, true, true, false, false);
        int wifi = NetworkBypass.candidateScore(true, true, false, true, false, true, false);
        assertTrue(ethernet > wifi);
    }
}
