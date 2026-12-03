#include <cstdlib>
#include <iostream>

#ifdef _WIN32
#include <ws2tcpip.h>
#endif
#include "windows_proxy_bypass.h"

namespace {

bool Expect(bool condition, const char* message) {
  if (!condition) std::cerr << message << '\n';
  return condition;
}

sockaddr_in Address(const char* text) {
  sockaddr_in address{};
  address.sin_family = AF_INET;
  InetPtonA(AF_INET, text, &address.sin_addr);
  return address;
}

}  // namespace

int main() {
#ifdef _WIN32
  WSADATA data{};
  bool ok = Expect(WSAStartup(MAKEWORD(2, 2), &data) == 0, "WSAStartup failed");
  const auto loopback = Address("127.0.0.1");
  const auto lan = Address("192.168.1.20");
  const auto public_ip = Address("8.8.8.8");
  ok &= Expect(crossdesk_net_is_local_destination(
      reinterpret_cast<const sockaddr*>(&loopback)) == 1, "loopback must stay local");
  ok &= Expect(crossdesk_net_is_local_destination(
      reinterpret_cast<const sockaddr*>(&lan)) == 1, "LAN must stay local");
  ok &= Expect(crossdesk_net_is_local_destination(
      reinterpret_cast<const sockaddr*>(&public_ip)) == 0, "public IP misclassified");

  _putenv("CROSSDESK_BYPASS_SYSTEM_PROXY=0");
  SOCKET socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  ok &= Expect(socket != INVALID_SOCKET, "socket creation failed");
  ok &= Expect(crossdesk_net_bind_physical(socket,
      reinterpret_cast<const sockaddr*>(&public_ip)) == 0, "disabled policy changed socket");
  DWORD disabled_index = 1;
  int disabled_size = sizeof(disabled_index);
  ok &= Expect(getsockopt(socket, IPPROTO_IP, IP_UNICAST_IF,
      reinterpret_cast<char*>(&disabled_index), &disabled_size) == 0 && disabled_index == 0,
      "disabled policy set an interface");
  closesocket(socket);

  _putenv("CROSSDESK_BYPASS_SYSTEM_PROXY=1");
  socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  ok &= Expect(crossdesk_net_bind_physical(socket,
      reinterpret_cast<const sockaddr*>(&lan)) == 0, "LAN socket was pinned");
  DWORD lan_index = 1;
  int lan_size = sizeof(lan_index);
  ok &= Expect(getsockopt(socket, IPPROTO_IP, IP_UNICAST_IF,
      reinterpret_cast<char*>(&lan_index), &lan_size) == 0 && lan_index == 0,
      "LAN socket has an explicit interface");
  closesocket(socket);

  const ULONG index = crossdesk_net_physical_interface(AF_INET);
  if (index) {
    socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ok &= Expect(crossdesk_net_bind_physical(socket,
        reinterpret_cast<const sockaddr*>(&public_ip)) == 0, "physical interface bind failed");
    DWORD actual = 0;
    int size = sizeof(actual);
    ok &= Expect(getsockopt(socket, IPPROTO_IP, IP_UNICAST_IF,
        reinterpret_cast<char*>(&actual), &size) == 0, "IP_UNICAST_IF readback failed");
    ok &= Expect(actual == index, "wrong physical interface selected");
    closesocket(socket);
  } else {
    std::cout << "No physical IPv4 default gateway; bind check skipped\n";
  }
  _putenv("CROSSDESK_BYPASS_SYSTEM_PROXY=0");
  WSACleanup();
  return ok ? 0 : 1;
#else
  return 0;
#endif
}
