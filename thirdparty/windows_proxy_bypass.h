#ifndef MINIRTC_WINDOWS_PROXY_BYPASS_H_
#define MINIRTC_WINDOWS_PROXY_BYPASS_H_

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>

#ifdef __cplusplus
extern "C" {
#endif

static int crossdesk_net_bypass_enabled(void) {
  char* value = NULL;
  size_t length = 0;
  int enabled;
  if (_dupenv_s(&value, &length, "CROSSDESK_BYPASS_SYSTEM_PROXY") != 0 || !value)
    return 0;
  enabled = value[0] == '1' && value[1] == '\0';
  free(value);
  return enabled;
}

static int crossdesk_net_is_local_destination(const struct sockaddr* address) {
  if (!address) return 1;
  if (address->sa_family == AF_INET) {
    const struct sockaddr_in* ipv4 = (const struct sockaddr_in*)address;
    const uint8_t* bytes = (const uint8_t*)&ipv4->sin_addr;
    return bytes[0] == 0 || bytes[0] == 10 || bytes[0] == 127 || bytes[0] >= 224 ||
        (bytes[0] == 100 && bytes[1] >= 64 && bytes[1] <= 127) ||
        (bytes[0] == 169 && bytes[1] == 254) ||
        (bytes[0] == 172 && bytes[1] >= 16 && bytes[1] <= 31) ||
        (bytes[0] == 192 && bytes[1] == 168);
  }
  if (address->sa_family == AF_INET6) {
    const struct sockaddr_in6* ipv6 = (const struct sockaddr_in6*)address;
    const uint8_t* bytes = (const uint8_t*)&ipv6->sin6_addr;
    static const uint8_t loopback[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    static const uint8_t unspecified[16] = {0};
    int i;
    int mapped = 1;
    for (i = 0; i < 10; ++i) mapped &= bytes[i] == 0;
    mapped &= bytes[10] == 0xff && bytes[11] == 0xff;
    if (mapped) {
      struct sockaddr_in ipv4;
      memset(&ipv4, 0, sizeof(ipv4));
      ipv4.sin_family = AF_INET;
      memcpy(&ipv4.sin_addr, bytes + 12, 4);
      return crossdesk_net_is_local_destination((const struct sockaddr*)&ipv4);
    }
    return memcmp(bytes, loopback, 16) == 0 ||
        memcmp(bytes, unspecified, 16) == 0 || bytes[0] == 0xff ||
        (bytes[0] & 0xfe) == 0xfc || (bytes[0] == 0xfe && (bytes[1] & 0xc0) == 0x80);
  }
  return 1;
}

static ULONG crossdesk_net_physical_interface(ADDRESS_FAMILY family) {
  IP_ADAPTER_ADDRESSES* adapters = NULL;
  IP_ADAPTER_ADDRESSES* adapter;
  ULONG bytes = 0;
  ULONG selected = 0;
  ULONG selected_metric = ~(ULONG)0;
  ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
      GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS;
  ULONG result = GetAdaptersAddresses(family, flags, NULL, NULL, &bytes);
  if (result != ERROR_BUFFER_OVERFLOW || bytes == 0) return 0;
  adapters = (IP_ADAPTER_ADDRESSES*)malloc(bytes);
  if (!adapters) return 0;
  if (GetAdaptersAddresses(family, flags, NULL, adapters, &bytes) != NO_ERROR) {
    free(adapters);
    return 0;
  }
  for (adapter = adapters; adapter; adapter = adapter->Next) {
    MIB_IF_ROW2 row;
    IP_ADAPTER_GATEWAY_ADDRESS_LH* gateway;
    ULONG index = family == AF_INET6 ? adapter->Ipv6IfIndex : adapter->IfIndex;
    ULONG metric = family == AF_INET6 ? adapter->Ipv6Metric : adapter->Ipv4Metric;
    int has_gateway = 0;
    if (!index || adapter->OperStatus != IfOperStatusUp ||
        adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK || adapter->IfType == IF_TYPE_TUNNEL)
      continue;
    memset(&row, 0, sizeof(row));
    row.InterfaceLuid = adapter->Luid;
    if (GetIfEntry2(&row) != NO_ERROR ||
        !row.InterfaceAndOperStatusFlags.HardwareInterface ||
        !row.InterfaceAndOperStatusFlags.ConnectorPresent ||
        row.MediaConnectState != MediaConnectStateConnected)
      continue;
    for (gateway = adapter->FirstGatewayAddress; gateway; gateway = gateway->Next) {
      if (gateway->Address.lpSockaddr && gateway->Address.lpSockaddr->sa_family == family) {
        has_gateway = 1;
        break;
      }
    }
    if (has_gateway && metric < selected_metric) {
      selected = index;
      selected_metric = metric;
    }
  }
  free(adapters);
  return selected;
}

static int crossdesk_net_bind_interface(intptr_t socket_handle, ADDRESS_FAMILY family,
                                        ULONG interface_index) {
  DWORD index;
  int option;
  int level;
  if (!interface_index) return -1;
  if (family == AF_INET) {
    index = htonl(interface_index);
    option = IP_UNICAST_IF;
    level = IPPROTO_IP;
  } else if (family == AF_INET6) {
    index = interface_index;
    option = IPV6_UNICAST_IF;
    level = IPPROTO_IPV6;
  } else {
    return -1;
  }
  return setsockopt((SOCKET)socket_handle, level, option,
      (const char*)&index, (int)sizeof(index)) == 0 ? 0 : -1;
}

static int crossdesk_net_bind_physical(intptr_t socket_handle,
                                       const struct sockaddr* destination) {
  ULONG interface_index;
  if (!crossdesk_net_bypass_enabled() || crossdesk_net_is_local_destination(destination))
    return 0;
  interface_index = crossdesk_net_physical_interface((ADDRESS_FAMILY)destination->sa_family);
  return crossdesk_net_bind_interface(socket_handle,
      (ADDRESS_FAMILY)destination->sa_family, interface_index);
}

#ifdef __cplusplus
}  // extern "C"

template <typename Socket, typename Endpoint>
static bool crossdesk_net_prepare_websocket(Socket& socket, const Endpoint& endpoint) {
  if (!crossdesk_net_bypass_enabled() ||
      crossdesk_net_is_local_destination(endpoint.data()))
    return true;
  asio::error_code error;
  if (!socket.is_open()) socket.open(endpoint.protocol(), error);
  if (error) return true;
  if (crossdesk_net_bind_physical(socket.native_handle(), endpoint.data()) == 0)
    return true;
  socket.close(error);
  return false;
}
#endif

#else
#ifdef __cplusplus
template <typename Socket, typename Endpoint>
static bool crossdesk_net_prepare_websocket(Socket&, const Endpoint&) {
  return true;
}
#endif
#endif

#endif
