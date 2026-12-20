#ifndef ODN_LWIPOPTS_H
#define ODN_LWIPOPTS_H

#define NO_SYS 1
#define SYS_LIGHTWEIGHT_PROT 0
#define LWIP_NETCONN 0
#define LWIP_SOCKET 0
#define LWIP_IPV6 0
#define LWIP_DHCP 1
#define LWIP_IGMP 1
#define MEMP_NUM_IGMP_GROUP 8
#define LWIP_HOOK_FILENAME "network_lwip_hooks.h"
#define LWIP_NETIF_HOSTNAME 1
#define LWIP_DNS 0
#define IP_REASSEMBLY 0
#define IP_FRAG 0
#ifndef MEM_ALIGNMENT
#define MEM_ALIGNMENT 4
#endif
#define MEM_SIZE (8 * 1024)
#define PBUF_POOL_SIZE 8
#define TCP_MSS 1460
#define TCP_WND (2 * TCP_MSS)
#define TCP_SND_BUF (2 * TCP_MSS)
#define MEMP_NUM_TCP_PCB 6
#define LWIP_HTTPD_SUPPORT_POST 1
#define LWIP_HTTPD_CUSTOM_FILES 1
#define LWIP_HTTPD_FILE_EXTENSION 1
#define HTTPD_FSDATA_FILE "starter_fsdata.h"

#endif
