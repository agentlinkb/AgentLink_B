#include "lwip/opt.h"
#include "lwip/mem.h"
#include "lwip/memp.h"
#include "lwip/pbuf.h"
#include "lwip/sys.h"
#include "lwip/netif.h"
#include "lwip/etharp.h"
#include "netif/ethernet.h"
#include "eth_driver.h"
#include "symbio_ring.h"
#include <string.h>

#define netifMTU                                1500

extern ETH_DMADESCTypeDef *DMATxDescToSet;
extern ETH_DMADESCTypeDef *DMARxDescToGet;
extern volatile uint32_t g_eth_rx_last_tick;

volatile uint32_t g_eth_tx_pkts = 0;
volatile uint32_t g_eth_rx_pkts = 0;
volatile uint32_t g_eth_tx_busy = 0;
volatile uint32_t g_eth_rx_drop = 0;

static void low_level_init(struct netif *netif)
{
    /* set MAC hardware address length */
    netif->hwaddr_len = ETHARP_HWADDR_LEN;

    /* set MAC hardware address */
    ETH_GetMacAddr(netif->hwaddr);

    /* maximum transfer unit */
    netif->mtu = netifMTU;

    /* device capabilities */
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_LINK_UP;

    /* Initialize the MAC and DMA */
    ETH_Init(netif->hwaddr);

    /* Enable MAC and DMA transmission and reception */
    ETH_Start();
}

static err_t low_level_output(struct netif *netif, struct pbuf *p)
{
    (void)netif;
    struct pbuf *q;
    uint32_t l = 0;
    uint8_t *buffer;

    MA74_LOG("[LL_OUT] enter: p=%p tot_len=%u DMATxDesc=%p", (void*)p, (unsigned int)(p ? p->tot_len : 0), (void*)DMATxDescToSet);

    if ((p == NULL) || (DMATxDescToSet == NULL)) {
        MA74_LOG("[LL_OUT] fail: null");
        return ERR_IF;
    }
    if ((p->tot_len == 0) || (p->tot_len > ETH_MAX_PACKET_SIZE)) {
        MA74_LOG("[LL_OUT] fail: len %u", (unsigned int)p->tot_len);
        return ERR_BUF;
    }

    /* Non-blocking: if current descriptor is busy with DMA, kick DMA and return ERR_MEM */
    if ((DMATxDescToSet->Status & ETH_DMATxDesc_OWN) != (uint32_t)RESET) {
        MA74_LOG("[LL_OUT] busy: own=1 status=0x%08lX", (unsigned long)DMATxDescToSet->Status);
        g_eth_tx_busy++;
        if ((ETH->DMASR & ETH_DMASR_TBUS) != (uint32_t)RESET) {
            ETH->DMASR = ETH_DMASR_TBUS;
            ETH->DMATPDR = 0;
        }
        return ERR_MEM;
    }

    buffer = (uint8_t *)(DMATxDescToSet->Buffer1Addr);
    if (buffer == NULL) {
        MA74_LOG("[LL_OUT] fail: buffer null");
        return ERR_IF;
    }

    for (q = p; q != NULL; q = q->next) {
        if ((q->payload == NULL) || (q->len > (ETH_MAX_PACKET_SIZE - l))) {
            MA74_LOG("[LL_OUT] fail: payload len error");
            return ERR_BUF;
        }
        memcpy((uint8_t *)&buffer[l], q->payload, q->len);
        l = l + q->len;
    }

    if (l < 60) {
        memset((uint8_t *)&buffer[l], 0, 60 - l);
        l = 60;
    }

    uint32_t tx_ret = ETH_TxPktChainMode((uint16_t)l, (uint32_t *)buffer);
    if (tx_ret == ETH_SUCCESS) {
        g_eth_tx_pkts++;
        ETH_LED_Act_Pulse();
        MA74_LOG("[LL_OUT] SUCCESS sent l=%lu tx_pkts=%lu", (unsigned long)l, (unsigned long)g_eth_tx_pkts);
        return ERR_OK;
    }

    MA74_LOG("[LL_OUT] fail: ChainMode ret=%lu", (unsigned long)tx_ret);
    return ERR_MEM;
}

static struct pbuf * low_level_input(struct netif *netif)
{
    (void)netif;
    struct pbuf *p = NULL;

    if (DMARxDescToGet == NULL) return NULL;

    if ((DMARxDescToGet->Status & ETH_DMARxDesc_OWN) == (uint32_t)RESET)
    {
        if (((DMARxDescToGet->Status & ETH_DMARxDesc_ES) == (uint32_t)RESET) &&
            ((DMARxDescToGet->Status & ETH_DMARxDesc_LS) != (uint32_t)RESET) &&
            ((DMARxDescToGet->Status & ETH_DMARxDesc_FS) != (uint32_t)RESET))
        {
            uint32_t frame_len = (DMARxDescToGet->Status & ETH_DMARxDesc_FL) >>
                                 ETH_DMARxDesc_FrameLengthShift;
            if (frame_len >= 4 && frame_len <= (ETH_MAX_PACKET_SIZE + 4))
            {
                uint16_t len = (uint16_t)(frame_len - 4);
                uint8_t *src_buf = (uint8_t *)DMARxDescToGet->Buffer1Addr;
                if (src_buf != NULL)
                {
                    p = pbuf_alloc(PBUF_RAW, len, PBUF_POOL);
                    if (p != NULL)
                    {
                        if (pbuf_take(p, src_buf, len) == ERR_OK) {
                            g_eth_rx_pkts++;
                        } else {
                            pbuf_free(p);
                            p = NULL;
                            g_eth_rx_drop++;
                        }
                    } else {
                        g_eth_rx_drop++;
                    }
                }
            } else {
                g_eth_rx_drop++;
            }
        } else {
            g_eth_rx_drop++;
        }

        __asm__ volatile ("fence iorw, iorw" ::: "memory");
        DMARxDescToGet->ControlBufferSize = ETH_DMARxDesc_RCH | (uint32_t)ETH_MAX_PACKET_SIZE;
        DMARxDescToGet->Status = ETH_DMARxDesc_OWN;
        __asm__ volatile ("fence iorw, iorw" ::: "memory");
        ETH->DMARPDR = 0;
        ETH->DMAIER |= (uint32_t)ETH_DMA_IT_RBU;
        DMARxDescToGet = (ETH_DMADESCTypeDef*) (DMARxDescToGet->Buffer2NextDescAddr);
    }
    return p;
}

void ethernetif_input(struct netif *netif)
{
    struct pbuf *p = NULL;

    while ((DMARxDescToGet->Status & ETH_DMARxDesc_OWN) == (uint32_t)RESET)
    {
        p = low_level_input(netif);
        if (p != NULL)
        {
            ETH_LED_Act_Pulse();
            uint16_t proto = 0;
            if (p->len >= 14) {
                uint8_t *raw = (uint8_t*)p->payload;
                proto = (raw[12] << 8) | raw[13];
            }
            if (proto == 0x0806) {
                MA74_LOG("[RX] ARP pkt len=%u", (unsigned int)p->tot_len);
            } else if (proto == 0x0800) {
                MA74_LOG("[RX] IP pkt len=%u", (unsigned int)p->tot_len);
            }
            if (netif->input(p, netif) != ERR_OK)
            {
                g_eth_rx_drop++;
                pbuf_free(p);
            }
        }
    }

    __asm__ volatile ("fence iorw, iorw" ::: "memory");
    if ((ETH->DMASR & ETH_DMASR_RBUS) != (uint32_t)RESET)
    {
        ETH->DMASR = ETH_DMASR_RBUS;
    }
    ETH->DMARPDR = 0;
}

void ethernetif_poll(struct netif *netif)
{
    (void)netif;
    ETH_PHY_MainTask();
    ETH_LED_Poll();
}

err_t ethernetif_init(struct netif *netif)
{
    LWIP_ASSERT("netif != NULL", (netif != NULL));

#if LWIP_NETIF_HOSTNAME
    netif->hostname = "wch32h417";
#endif

    netif->name[0] = 'e';
    netif->name[1] = 'n';

    netif->output = etharp_output;
    netif->linkoutput = low_level_output;

    low_level_init(netif);

    return ERR_OK;
}

void lwip_eth_isr(void)
{
    /* Bare-metal ISR notification: handled in poll loop */
}
