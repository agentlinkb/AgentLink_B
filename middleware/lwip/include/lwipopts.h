#ifndef LWIP_LWIPOPTS_H
#define LWIP_LWIPOPTS_H

#define NO_SYS                          1
#define SYS_LIGHTWEIGHT_PROT            1

#ifndef LWIP_DECLARE_MEMORY_ALIGNED
#define LWIP_DECLARE_MEMORY_ALIGNED(variable_name, size) u8_t variable_name[LWIP_MEM_ALIGN_BUFFER(size)]
#endif
#define MEM_ALIGNMENT                   4U

#include <string.h>
#define MEMCPY(dst,src,len)             memcpy(dst,src,len)
#define SMEMCPY(dst,src,len)            memcpy(dst,src,len)

/* Memory configuration */
#define MEM_USE_POOLS                   0
#define MEMP_USE_CUSTOM_POOLS           0
#define MEM_SIZE                        (16 * 1024)

#define MEMP_NUM_PBUF                   32
#define MEMP_NUM_RAW_PCB                2
#define MEMP_NUM_UDP_PCB                4
#define MEMP_NUM_TCP_PCB                8
#define MEMP_NUM_TCP_PCB_LISTEN         4
#define MEMP_NUM_TCP_SEG                32
#define MEMP_NUM_REASSDATA              1
#define MEMP_NUM_ARP_QUEUE              8
#define MEMP_NUM_SYS_TIMEOUT            8

/* RX Buffer pool */
#define PBUF_POOL_SIZE                  16
#define PBUF_LINK_HLEN                  16
#define PBUF_POOL_BUFSIZE               LWIP_MEM_ALIGN_SIZE(TCP_MSS+40+PBUF_LINK_HLEN)

/* Core Protocols */
#define LWIP_ARP                        1
#define ARP_QUEUEING                    1
#define ETHARP_SUPPORT_VLAN             1
#define IP_FORWARD                      0
#define IP_OPTIONS_ALLOWED              1
#define IP_REASSEMBLY                   0
#define IP_FRAG                         0
#define IP_DEFAULT_TTL                  255
#define LWIP_ICMP                       1
#define LWIP_RAW                        0

/* DHCP */
#define LWIP_DHCP                       1
#define LWIP_DHCP_DOES_ACD_CHECK        0
#define LWIP_NETIF_STATUS_CALLBACK      1
#define LWIP_NETIF_LINK_CALLBACK        1
#define LWIP_NETIF_HOSTNAME             1

/* TCP Options */
#define LWIP_TCP                        1
#define TCP_TTL                         255
#define TCP_QUEUE_OOSEQ                 0
#define TCP_MSS                         1460
#define LWIP_WND_SCALE                  0
#define TCP_RCV_SCALE                   0
#define TCP_WND                         (8 * 1024)
#define TCP_SND_BUF                     (4 * 1024)
#define TCP_SND_QUEUELEN                16
#define TCP_SNDLOWAT                    (2 * TCP_MSS)

/* UDP */
#define LWIP_UDP                        1

/* Checksums: Software calculations for 100% reliability */
#define CHECKSUM_GEN_IP                 1
#define CHECKSUM_GEN_UDP                1
#define CHECKSUM_GEN_TCP                1
#define CHECKSUM_GEN_ICMP               1
#define CHECKSUM_CHECK_IP               1
#define CHECKSUM_CHECK_UDP              1
#define CHECKSUM_CHECK_TCP              1
#define CHECKSUM_CHECK_ICMP             1

#define LWIP_IPV4                       1
#define LWIP_IPV6                       0
#define LWIP_ETHERNET                   1

/* Sockets API disabled in NO_SYS */
#define LWIP_NETCONN                    0
#define LWIP_SOCKET                     0

#define LWIP_STATS                      0
#define LWIP_DEBUG                      0

#endif /* LWIP_LWIPOPTS_H */
