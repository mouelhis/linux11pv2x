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
char *nic_name;
char *ip;
int frequency;
int bandwidth;
int txpower;
int bitrate;


int get_config();
char* get_nic_name();
char* get_ip();
int get_frequency();
int get_bandwidth();
int get_txpower();
int get_bitrate();


// memory allocation lock & pre-faulting the stack
#define MAX_SAFE_STACK (8*1024)
void stack_prefault(void);
void lock_memory (void);
#endif
