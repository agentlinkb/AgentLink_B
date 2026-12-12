#include "net_lwip.h"
#include "debug.h"
#include "symbio_ring.h"
#include "lwip/init.h"
#include "lwip/timeouts.h"
#include "lwip/dhcp.h"
#include "lwip/etharp.h"
#include "netif/ethernet.h"
#include "eth_driver.h"
#include <stdio.h>

struct netif g_netif;
volatile uint8_t g_dhcp_bound = 0;
static uint32_t s_last_dhcp_check = 0;
static uint32_t s_last_garp = 0;
static uint32_t s_dhcp_timeout_cnt = 0;

static void netif_link_callback(struct netif *netif)
{
    if (netif_is_link_up(netif)) {
        MA74_LOG("[NET] Ethernet Link is UP");
        etharp_gratuitous(netif);
    } else {
        MA74_LOG("[NET] Ethernet Link is DOWN");
    }
}

void lwip_phy_link_up(void)
{
    netif_set_link_up(&g_netif);
    etharp_gratuitous(&g_netif);
}

void lwip_phy_link_down(void)
{
    netif_set_link_down(&g_netif);
}

static void netif_status_callback(struct netif *netif)
{
    if (netif_is_up(netif) && !ip4_addr_isany_val(*netif_ip4_addr(netif))) {
        MA74_LOG("[NET] IP Active: %u.%u.%u.%u",
                 ip4_addr1_16(netif_ip4_addr(netif)),
                 ip4_addr2_16(netif_ip4_addr(netif)),
                 ip4_addr3_16(netif_ip4_addr(netif)),
                 ip4_addr4_16(netif_ip4_addr(netif)));
    }
}

void net_init(void)
{
    ip4_addr_t ipaddr, netmask, gw;

    MA74_LOG("[NET] Initializing LWIP stack & ETH controller...");

    /* 1. Initialize LWIP core */
    lwip_init();

    /* 2. Configure default fallback static IP: 192.168.71.111 / 255.255.255.0 / 192.168.71.1 */
    IP4_ADDR(&ipaddr, 192, 168, 71, 111);
    IP4_ADDR(&netmask, 255, 255, 255, 0);
    IP4_ADDR(&gw, 192, 168, 71, 1);

    /* 3. Add network interface */
    netif_add(&g_netif, &ipaddr, &netmask, &gw, NULL, ethernetif_init, ethernet_input);
    netif_set_default(&g_netif);
    netif_set_link_callback(&g_netif, netif_link_callback);
    netif_set_status_callback(&g_netif, netif_status_callback);
    netif_set_up(&g_netif);

    /* 4. Enable ETH Interrupt */
    NVIC_SetPriority(ETH_IRQn, 0xF0);
    NVIC_EnableIRQ(ETH_IRQn);

    /* Test LWIP RAM heap & PBUF allocation */
    struct pbuf *tp = pbuf_alloc(PBUF_LINK, 28, PBUF_RAM);
    MA74_LOG("[TEST_PBUF] pbuf_alloc(PBUF_LINK, 28, PBUF_RAM) = %p", (void*)tp);
    if (tp) {
        pbuf_free(tp);
    }

    /* 5. Announce self immediately via Gratuitous ARP */
    err_t garp_ret = etharp_gratuitous(&g_netif);
    MA74_LOG("[GARP] init etharp_gratuitous res=%d", (int)garp_ret);

    MA74_LOG("[NET] Initialized. MAC: %02X:%02X:%02X:%02X:%02X:%02X",
             g_netif.hwaddr[0], g_netif.hwaddr[1], g_netif.hwaddr[2],
             g_netif.hwaddr[3], g_netif.hwaddr[4], g_netif.hwaddr[5]);
    MA74_LOG("[NET] Active Static IP: 192.168.71.111 (netmask: 255.255.255.0)");

}

void net_poll(void)
{
    extern volatile uint32_t g_tick_ms;

    /* 1. Receive incoming frames */
    ethernetif_input(&g_netif);

    /* 2. Process LWIP timers (DHCP, TCP, ARP) */
    sys_check_timeouts();

    /* 3. Handle PHY & LED status */
    ethernetif_poll(&g_netif);

    /* 4. Periodic Gratuitous ARP (every 1s) to ensure PC and switch ARP tables have us */
    if ((g_tick_ms - s_last_garp) >= 1000) {
        s_last_garp = g_tick_ms;
        if (netif_is_link_up(&g_netif) && netif_is_up(&g_netif)) {
            err_t res = etharp_gratuitous(&g_netif);
            MA74_LOG("[GARP] etharp_gratuitous res=%d", (int)res);
        }
    }
}
