#ifndef __COMMON_H
#define __COMMON_H

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include <math.h>
#include <ncurses.h>
#include <fcntl.h>
#include <time.h>

#include <sys/types.h> 
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>

#include <linux/sockios.h>
#include <linux/if.h>
#include <linux/if_arp.h>

#include <netdb.h>
#include <net/ethernet.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <linux/if_packet.h>

#include <arpa/inet.h>

// error status
#define NO_ERROR                      0
#define ERROR_OPEN_FILE               1
#define ERROR_SOCKET_CREATION         2
#define ERROR_SOCKET_BINDING          3
#define ERROR_BUFFER_ALLOCATION       4
#define ERROR_MESSAGE_SENDING         5
#define ERROR_MESSAGE_RECEPTION       6
#define ERROR_MLOCKALL                7
#define ERROR_WRONG_IP_ADDRESS        8
#define ERROR_SOCKET_OPTIONS          9
#define ERROR_IP_CONVERSION           10

// get network configuration
char *ep_nic_name;
char *ep_ip;
int ep_frequency;
int ep_bandwidth;
int ep_txpower;
int ep_bitrate;

char *eth_nic_name;
char *eth_ip;
int eth_bitrate;
int eth_mtu;


int get_11p_config();
char* get_11p_nic_name();
char* get_11p_ip();
int get_11p_frequency();
int get_11p_bandwidth();
int get_11p_txpower();
int get_11p_bitrate();

int get_eth_config();
char* get_eth_nic_name();
char* get_eth_ip();
int get_eth_bitrate();
int get_eth_mtu();


// memory allocation lock & pre-faulting the stack
#define MAX_SAFE_STACK (8*1024)
void stack_prefault(void);
void lock_memory (void);
#endif
