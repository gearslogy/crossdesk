package cn.crossdesk.mobile;

import android.content.Context;
import android.content.SharedPreferences;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.os.SystemClock;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import static org.junit.Assert.*;

public class NetworkBypassDeviceTest {
    @Test public void bindsProcessToUnderlyingNetworkAndRestoresDefault() {
        Context context = InstrumentationRegistry.getInstrumentation().getTargetContext();
        SharedPreferences preferences = context.getSharedPreferences("settings", Context.MODE_PRIVATE);
        preferences.edit().putBoolean(NetworkBypass.PREFERENCE, false).commit();
        ConnectivityManager manager = context.getSystemService(ConnectivityManager.class);
        NetworkBypass bypass = new NetworkBypass(context, reconnect -> {});
        try {
            bypass.setEnabled(true);
            for (int i = 0; i < 50 && !bypass.bound(); ++i) SystemClock.sleep(100);
            assertTrue(bypass.status(), bypass.bound());
            assertTrue(preferences.getBoolean(NetworkBypass.PREFERENCE, false));
            Network network = manager.getBoundNetworkForProcess();
            assertNotNull(network);
            NetworkCapabilities capabilities = manager.getNetworkCapabilities(network);
            assertNotNull(capabilities);
            assertFalse(capabilities.hasTransport(NetworkCapabilities.TRANSPORT_VPN));
            assertTrue(capabilities.hasCapability(NetworkCapabilities.NET_CAPABILITY_NOT_VPN));
            bypass.setEnabled(false);
            assertFalse(bypass.bound());
            assertFalse(preferences.getBoolean(NetworkBypass.PREFERENCE, true));
            assertNull(manager.getBoundNetworkForProcess());
        } finally {
            bypass.close();
            preferences.edit().putBoolean(NetworkBypass.PREFERENCE, false).commit();
            manager.bindProcessToNetwork(null);
        }
    }
}
