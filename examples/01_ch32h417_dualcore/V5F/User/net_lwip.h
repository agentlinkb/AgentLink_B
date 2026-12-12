#ifndef NET_LWIP_H
#define NET_LWIP_H

#include <stdint.h>
#include "lwip/netif.h"
#include "lwip/ip_addr.h"

extern struct netif g_netif;
extern volatile uint8_t g_dhcp_bound;

void net_init(void);
void net_poll(void);

#endif /* NET_LWIP_H */
