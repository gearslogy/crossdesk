package cn.crossdesk.mobile;

import android.content.Context;
import android.content.SharedPreferences;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.os.Handler;
import android.os.Looper;

final class NetworkBypass {
    interface Listener { void changed(boolean reconnect); }
    static final String PREFERENCE = "bypassVpn";
    private final ConnectivityManager manager;
    private final SharedPreferences preferences;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Listener listener;
    private final NetworkCallback callback = new NetworkCallback();
    private boolean enabled, bound, closed;
    private Network selected;

    NetworkBypass(Context context, Listener listener) {
        manager = context.getSystemService(ConnectivityManager.class);
        preferences = context.getSharedPreferences("settings", Context.MODE_PRIVATE);
        enabled = preferences.getBoolean(PREFERENCE, false);
        this.listener = listener;
        NetworkRequest request = new NetworkRequest.Builder()
                .addCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
                .addCapability(NetworkCapabilities.NET_CAPABILITY_NOT_VPN)
                .build();
        manager.registerNetworkCallback(request, callback, handler);
        refresh(false);
    }

    boolean enabled() { return enabled; }
    boolean bound() { return enabled && bound; }
    String status() {
        if (bound()) return L10n.tr("物理网络直连已启用");
        if (enabled) return L10n.tr("等待可用的 Wi-Fi 或蜂窝网络");
        return L10n.tr("关闭");
    }

    void setEnabled(boolean value) {
        if (enabled == value) { refresh(); return; }
        enabled = value;
        preferences.edit().putBoolean(PREFERENCE, value).apply();
        if (value) { refresh(true); return; }
        manager.bindProcessToNetwork(null);
        selected = null;
        bound = false;
        listener.changed(true);
    }

    void refresh() { refresh(false); }
    void close() {
        if (closed) return;
        closed = true;
        manager.unregisterNetworkCallback(callback);
    }

    static int candidateScore(boolean internet, boolean notVpn, boolean vpnTransport,
                              boolean validated, boolean ethernet, boolean wifi,
                              boolean cellular) {
        return NetworkChoice.score(internet, notVpn, vpnTransport, validated,
                ethernet, wifi, cellular);
    }

    private int score(NetworkCapabilities capabilities) {
        if (capabilities == null) return -1;
        return candidateScore(
                capabilities.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET),
                capabilities.hasCapability(NetworkCapabilities.NET_CAPABILITY_NOT_VPN),
                capabilities.hasTransport(NetworkCapabilities.TRANSPORT_VPN),
                capabilities.hasCapability(NetworkCapabilities.NET_CAPABILITY_VALIDATED),
                capabilities.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET),
                capabilities.hasTransport(NetworkCapabilities.TRANSPORT_WIFI),
                capabilities.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR));
    }

    private Network bestNetwork() {
        Network best = null;
        int bestScore = 0;
        for (Network candidate : manager.getAllNetworks()) {
            int score = score(manager.getNetworkCapabilities(candidate));
            if (score > bestScore) { best = candidate; bestScore = score; }
        }
        return best;
    }

    private void refresh(boolean reconnect) {
        if (!enabled || closed) return;
        Network best = bestNetwork();
        if (best == null) {
            boolean changed = bound;
            if (bound) manager.bindProcessToNetwork(null);
            selected = null;
            bound = false;
            listener.changed(reconnect || changed);
            return;
        }
        if (best.equals(selected) && bound) {
            if (reconnect) listener.changed(true);
            return;
        }
        if (manager.bindProcessToNetwork(best)) {
            selected = best;
            bound = true;
        } else {
            manager.bindProcessToNetwork(null);
            selected = null;
            bound = false;
        }
        listener.changed(true);
    }

    private final class NetworkCallback extends ConnectivityManager.NetworkCallback {
        @Override public void onAvailable(Network network) { refresh(); }
        @Override public void onCapabilitiesChanged(Network network, NetworkCapabilities capabilities) { refresh(); }
        @Override public void onLost(Network network) {
            if (network.equals(selected)) {
                selected = null;
                bound = false;
                manager.bindProcessToNetwork(null);
            }
            refresh(true);
        }
    }
}
