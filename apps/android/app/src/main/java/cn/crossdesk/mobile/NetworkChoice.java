package cn.crossdesk.mobile;

final class NetworkChoice {
    static int score(boolean internet, boolean notVpn, boolean vpnTransport,
                     boolean validated, boolean ethernet, boolean wifi,
                     boolean cellular) {
        if (!internet || !notVpn || vpnTransport) return -1;
        int transport = ethernet ? 512 : wifi ? 256 : cellular ? 128 : 1;
        return (validated ? 1024 : 0) + transport;
    }

    private NetworkChoice() {}
}
