#define _GNU_SOURCE

#include <signal.h>
#include <sched.h>
#include <getopt.h>
#include <pthread.h>
#include <errno.h>
#include <inttypes.h>
#include <curses.h>

#include "common.h"
#include "spatem.h"

// constants 
#define NSEC_PER_SEC                         1000000000
#define MAX_FRAME_SIZE                       1518
#define MIN_FRAME_SIZE                       64
#define EP_ACK_SIZE                          56
#define MAX_CPUS                             sysconf(_SC_NPROCESSORS_CONF)

// default values
#define DEFAULT_RT_PRIORITY                  50
#define DEFAULT_EP_FRAME_SIZE                100
#define DEFAULT_ETH_FRAME_SIZE               100 
#define DEFAULT_EP_SRC_IP                    "192.168.0.100"
#define DEFAULT_EP_DEST_IP                   "192.168.0.200"
#define DEFAULT_ETH_DEST_IP                  "193.169.50.100"
#define DEFAULT_ETH_SRC_IP                   "193.169.50.200"
#define DEFAULT_EP_SRC_PORT                  5000
#define DEFAULT_EP_DEST_PORT                 5000
#define DEFAULT_ETH_DEST_PORT                5000
#define DEFAULT_ETH_SRC_PORT                 5000
#define DEFAULT_SOCKET_TIMEOUT               200

//  socket & timeouts
int ep_rxtx_socket;
int eth_tx_socket;
int ep_rxtx_socket_timeout = DEFAULT_SOCKET_TIMEOUT; // in ms

// 11p rx declarations
char* ep_dest_string_ip = DEFAULT_EP_DEST_IP;
struct sockaddr_in ep_dest_sockaddr_ip;
uint16_t ep_dest_port = DEFAULT_EP_DEST_PORT;
uint8_t *ep_rx_buffer;

// 11p tx declarations
char* ep_src_string_ip = DEFAULT_EP_SRC_IP;
struct sockaddr_in ep_src_sockaddr_ip;
socklen_t ep_src_sockaddr_ip_length;
uint16_t ep_src_port = DEFAULT_EP_SRC_PORT;
uint8_t *ep_tx_buffer;

// eth tx declarations
char *eth_dest_string_ip = DEFAULT_ETH_DEST_IP;
struct sockaddr_in eth_dest_sockaddr_ip;
uint16_t eth_dest_port = DEFAULT_ETH_DEST_PORT;
uint8_t *eth_tx_buffer;

// eth rx declarations
char *eth_src_string_ip = DEFAULT_ETH_SRC_IP;
struct sockaddr_in eth_src_sockaddr_ip;
uint16_t eth_src_port = DEFAULT_ETH_SRC_PORT;

// frame & data sizes
int ep_frame_size = DEFAULT_EP_FRAME_SIZE;
int ep_data_size = DEFAULT_EP_FRAME_SIZE -
  (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));
int eth_frame_size = DEFAULT_ETH_FRAME_SIZE;
int eth_data_size = DEFAULT_ETH_FRAME_SIZE -
  (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));

// various real-time parameters
int policy = SCHED_OTHER;
char* policy_string = "SCHED_OTHER";
int priority = 0;
int affinity = -1;

// current received SPTEM message
SPATEM* spatem;
  
// latency reduction trick
static int latency_target_fd = -1;
static int32_t latency_target_value = 0;
void set_cpu_dma_latency(void);


// user abortion 
volatile int termination = 0;

// options
static struct option long_options[] = {
  {"11p IP address", required_argument, NULL, 'd'},
  {"Ethernet IP destination address", required_argument, NULL, 'e'},   
  {"common port", required_argument, NULL, 'r'}, 
  {"11p frame size", required_argument, NULL, 's'},
  {"Ethernet frame size", required_argument, NULL, 'z'},
  {"Affinity", required_argument, NULL, 'a'},
  {"scheduling policy", required_argument, NULL, 'y'},
  {"real-time priority", required_argument, NULL, 'p'},
  {"11p socket's timeout", required_argument, NULL, 'o'},
  {"help", no_argument, NULL, 'h'},
  {"option errors", no_argument, NULL, '?'},
  {NULL, 0, NULL, 0}
};


// help and options
void process_options(int argc, char *argv[]);
void help(int error);

// abortion signal handler
static void abortion_handler(int sig);

// ncurses display 
void display(bool spatem_presence, SPATEM* spatem, int index);
void display_abortion();

// nanosecond diff
static inline int64_t calcdiff_ns(struct timespec t1, struct timespec t2){
  int64_t diff;
  diff = NSEC_PER_SEC * ((int64_t)t1.tv_sec - (int64_t)t2.tv_sec);
  diff += ((int64_t)t1.tv_nsec - (int64_t)t2.tv_nsec);
  return diff;
}

// main program
int main(int argc, char *argv[]){

  // scheduling parameters
  struct sched_param sched_params;

  //current CPU
  cpu_set_t mask;
  pthread_t tid;

  // the socket's listening timeout variables
  struct timeval ep_rxtx_socket_timeout_struct;
  int ep_rxtx_socket_timeouts = 0;


  // the index of current received SPATEM message
  int spatem_index = 0;

  // the current instant at which the SPATEM message is received
  struct timespec spatem_msg_rx_instant;

  // the current instant at which the SPATEM acknowledgment is sent
  struct timespec spatem_ack_tx_instant;

  // initialize ncurses
  initscr();

  // don't display input characters
  noecho();

  // hide the cursor
  curs_set(1);   

  // user abortion handling
  signal(SIGINT, abortion_handler);
  
  // get network (11p and Ethernet) configuration
  get_11p_config();
  get_eth_config();

  // get process options
  process_options(argc, argv);

  // needed for real-time and low network tx/rx latency
  lock_memory();
  stack_prefault();
  set_cpu_dma_latency();

  // set the CPU affinity 
  if (affinity != -1) {
    CPU_ZERO(&mask);
    CPU_SET(affinity, &mask);
    tid = pthread_self();
    if (pthread_setaffinity_np(tid, sizeof(mask), &mask) == -1)
      fprintf(stderr, "could not set CPU affinity #%d\n", affinity);
  }

  // scheduling policy setting
  memset(&sched_params, 0, sizeof(sched_params));
  sched_params.sched_priority = priority;
  sched_setscheduler(0, policy, &sched_params);
  
  // 11p socket creation
  ep_rxtx_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (ep_rxtx_socket == -1) {
    endwin();
    perror("ERROR / socket creation");
    return ERROR_SOCKET_CREATION;
  }

  // set 11p socket listening timeout
  ep_rxtx_socket_timeout_struct.tv_sec = 0; 
  ep_rxtx_socket_timeout_struct.tv_usec = (suseconds_t)(ep_rxtx_socket_timeout*1000); 
  if (setsockopt(ep_rxtx_socket, SOL_SOCKET, SO_RCVTIMEO,
                 &ep_rxtx_socket_timeout_struct, sizeof(ep_rxtx_socket_timeout_struct)) < 0) {
    endwin();
    perror("ERROR / setting 11p SPATEM  RX socket timeout");
    exit(ERROR_SOCKET_OPTIONS);
  }

  // 11p destination IP address (local) data structure preparation
  (void)memset(&ep_dest_sockaddr_ip, 0, sizeof(ep_dest_sockaddr_ip));
  ep_dest_sockaddr_ip.sin_family = AF_INET;
  //ep_dest_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; 
  ep_dest_sockaddr_ip.sin_port =  htons((unsigned short)ep_src_port);

  // 11p RX IP address conversion (from the input string)
  if (inet_aton(ep_dest_string_ip, &ep_dest_sockaddr_ip.sin_addr) == 0) {
    endwin();
    perror("ERROR / 11p IP string conversion failed");
    exit(ERROR_IP_CONVERSION);
  }
  
  if (bind(ep_rxtx_socket, (struct sockaddr *)&ep_dest_sockaddr_ip,
           sizeof(ep_dest_sockaddr_ip)) == -1) {
    endwin();
    perror("ERROR / 11p RX socket binding failed");
    if (ep_rxtx_socket > 0) close(ep_rxtx_socket);
    return ERROR_SOCKET_BINDING;
  }

  // Ethernet RX socket creation
  eth_tx_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (eth_tx_socket == -1) {
    endwin();
    perror("ERROR / socket creation");
    exit(ERROR_SOCKET_CREATION);
  }

  // Ethernet destination IP address (local) data structure preparation
  memset(&eth_dest_sockaddr_ip, 0, sizeof(eth_dest_sockaddr_ip));
  eth_dest_sockaddr_ip.sin_family = AF_INET;
  //eth_dest_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; // don't listen on any input address
  eth_dest_sockaddr_ip.sin_port = htons((unsigned short)eth_dest_port);

  // Ethernet destination IP address conversion (from the input string)
  if (inet_aton(eth_dest_string_ip, &(eth_dest_sockaddr_ip.sin_addr)) == 0) {
    perror("ERROR / Ethernet IP string conversion failed");
    exit(ERROR_IP_CONVERSION);
  }
 
  // SPATEM message RX buffer preparation
  ep_rx_buffer = (uint8_t *)calloc(ep_data_size, sizeof(uint8_t));
  if (ep_rx_buffer == NULL) {
    endwin();
    perror("ERROR / 11p RX buffer memory allocation failed");
    return ERROR_BUFFER_ALLOCATION;
  }

  // SPATEM acknowledgment TX buffer preparation 
  ep_tx_buffer = (uint8_t *) calloc(EP_ACK_SIZE, sizeof(uint8_t));
  if (ep_tx_buffer == NULL) {
    endwin();
    perror("ERROR / 11p TX buffer memory allocation failed\n");
    if (ep_rxtx_socket > 0) close(ep_rxtx_socket);
    return ERROR_BUFFER_ALLOCATION;
  }

  // SPATEM acknowledgment TX buffer preparation 
  eth_tx_buffer = (uint8_t *) calloc(eth_data_size, sizeof(uint8_t));
  if (eth_tx_buffer == NULL) {
    endwin();
    perror("ERROR / Ethernet RX buffer memory allocation failed\n");
    if (ep_rxtx_socket > 0) close(ep_rxtx_socket);
    return ERROR_BUFFER_ALLOCATION;
  }

  while(!termination){

    // clear the ncurses display
    clear();
    
    // clean the source 11p IP address data structure
    (void)memset(&ep_src_sockaddr_ip, 0, sizeof(ep_src_sockaddr_ip));
    ep_src_sockaddr_ip_length = sizeof(ep_src_sockaddr_ip);

    // clean the input 11p SPATEM message buffer after previous usage
    (void)memset(ep_rx_buffer, '\0',ep_data_size);

    // listen to input SPATEM messages 
    int ret = recvfrom(ep_rxtx_socket, ep_rx_buffer, ep_data_size, 0,
                       (struct sockaddr *)&ep_src_sockaddr_ip, &ep_src_sockaddr_ip_length);

    
    // mark the current SPATEM reception instant
    clock_gettime(CLOCK_MONOTONIC, &spatem_msg_rx_instant);

    // this is a timeout, which means there is no SPATEM received
    //   in this case, send no event (value 0)
    if (ret < 0) {

      ep_rxtx_socket_timeouts++;
          
      // clean the output Ethernet event TX buffer after previous usage
      (void)memset(eth_tx_buffer, '\0', eth_data_size);
      
      eth_tx_buffer[0] = 0;
      
      ret = sendto(eth_tx_socket, eth_tx_buffer, eth_data_size, 0,
                   (struct sockaddr *)&eth_dest_sockaddr_ip, sizeof(eth_dest_sockaddr_ip));
      
      if (ret < 0 && !termination) {
        endwin();
        free(spatem);
        perror("ERROR / SPATEM event tx failed");
        free(ep_tx_buffer);
        free(ep_rx_buffer);
        free(eth_tx_buffer);
        if (ep_rxtx_socket > 0) close(ep_rxtx_socket);
        if (eth_tx_socket > 0) close(eth_tx_socket);
        return ERROR_MESSAGE_SENDING;
      }

      display(false, spatem, 0);
    
    }
    else{
      
      // input SPATEM messages buffer received ...
      //   it is simply ignored if not received from the specified
      //   source 11p IP address which is the source of SPATEMs
      if(!termination &&
         strcmp(ep_src_string_ip, inet_ntoa(ep_src_sockaddr_ip.sin_addr)) == 0){ 
        
        // format the buffer into a SPATEM message
        spatem = create_spatem_message();
        uint8_t* curr_ptr_ep_rx_buffer = ep_rx_buffer;
        memcpy(spatem, curr_ptr_ep_rx_buffer, sizeof(SPATEM));
        curr_ptr_ep_rx_buffer += sizeof(SPATEM);      
        
        // get the received SPATEM index
        memcpy(&spatem_index, curr_ptr_ep_rx_buffer, sizeof(int));
        
        
        // check if red light is activated
        if (spatem->intersection.id == SPATEM_MSG_TYPE_TIM_TRAFFIC_LIGHT &&
            spatem->intersection.state.event_state == SPATEM_TRAFFIC_LIGHT_STATE_RED){
          
          
          
          // mark the current SPATEM acknowledgment TX instant
          clock_gettime(CLOCK_MONOTONIC, &spatem_ack_tx_instant);
          
          // elaborate time stamped ack message 
          (void)snprintf((char*)ep_tx_buffer, EP_ACK_SIZE,
                         "%s %d %ld %ld %ld %ld","spatem_ack", spatem_index,
                         spatem_msg_rx_instant.tv_sec, spatem_msg_rx_instant.tv_nsec,
                         spatem_ack_tx_instant.tv_sec, spatem_ack_tx_instant.tv_nsec);
          
          
          // SPATEM time-stamped acknowledgment
          int ret = sendto(ep_rxtx_socket, ep_tx_buffer, EP_ACK_SIZE, 0,
                           (struct sockaddr *)&ep_src_sockaddr_ip,
                           sizeof(ep_src_sockaddr_ip));
          
          
          if (ret < 0 && !termination) {
            endwin();
            perror("ERROR / SPATEM acknowledgment tx failed");
            free(spatem);
            free(ep_tx_buffer);
            free(ep_rx_buffer);
            free(eth_tx_buffer);
            if (ep_rxtx_socket > 0) close(ep_rxtx_socket);
            if (eth_tx_socket > 0) close(eth_tx_socket);
            return ERROR_MESSAGE_SENDING;
          }
          
          // clean the output 11p TX buffer after previous usage
          (void)memset(ep_tx_buffer, '\0', EP_ACK_SIZE);
          
          // clean the output Ethernet TX buffer after previous usage
          (void)memset(eth_tx_buffer, '\0', eth_data_size);
          
          eth_tx_buffer[0] = 1;
          
          ret = sendto(eth_tx_socket, eth_tx_buffer, eth_data_size, 0,
                       (struct sockaddr *)&eth_dest_sockaddr_ip,
                       sizeof(eth_dest_sockaddr_ip));
          
          if (ret < 0 && !termination) {
            endwin();
            perror("ERROR / SPATEM event tx failed");
            free(spatem);
            free(ep_tx_buffer);
            free(ep_rx_buffer);
            free(eth_tx_buffer);
            if (ep_rxtx_socket > 0) close(ep_rxtx_socket);
            if (eth_tx_socket > 0) close(eth_tx_socket);
            return ERROR_MESSAGE_SENDING;
          }
          
          eth_tx_buffer[0] = 0;
          
          display(true, spatem, spatem_index);
        }
      }
    }
  }

  // clean up ncurses
  endwin();   
  
  printf("\n## statistics\n");
  printf("%d 11p socket RX timeouts (of %dms with no SPATEM messages)\n",
         ep_rxtx_socket_timeouts, ep_rxtx_socket_timeout);

  
  
  return NO_ERROR;
}

void process_options(int argc, char *argv[]){
  int error = 0;

  struct sockaddr_in test_ep_src_sockaddr_ip;
  struct sockaddr_in test_eth_dest_sockaddr_ip;
  
  for (;;) {
    int option_index = 0;   
    int opt = getopt_long(argc, argv, "d:e:r:s:z:a:y:p:o:h?",long_options, &option_index);
    
    if (opt == -1) break;
    
    switch (opt) {
    case 'd':
      // source 11p IP
      ep_src_string_ip = optarg;
      if(inet_pton(AF_INET,ep_src_string_ip, &(test_ep_src_sockaddr_ip.sin_addr)) == 0)
        error = 1;
      // destination 11p IP
      ep_dest_string_ip = get_11p_ip();
      break;
    case 'e':
      // destination Ethernet IP
      eth_dest_string_ip = optarg;
      if(inet_pton(AF_INET,eth_src_string_ip, &(test_eth_dest_sockaddr_ip.sin_addr)) == 0)
        error = 1;
      // source Ethernet IP
      eth_src_string_ip = get_eth_ip();
      break;
    case 'r':
      ep_src_port = (unsigned int)atoi(optarg);
      if (ep_src_port == 0)
	error = 1;
      break;
    case 'a':
      affinity = atoi(optarg);
      if (affinity < 0)
	error = 1;
      break;
    case 's':
      ep_frame_size = atoi(optarg);
      ep_data_size = ep_frame_size -
        (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));
      break;
    case 'z':
      eth_frame_size = atoi(optarg);
      eth_data_size = eth_frame_size -
        (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));
      break;
    case 'y':
      if (strncasecmp(optarg, "other", 5) == 0){
        policy = SCHED_OTHER;
        policy_string = "SCHED_OTHER";
      }
      else if (strncasecmp(optarg, "fifo", 4) == 0){
        policy = SCHED_FIFO;
        policy_string = "SCHED_FIFO";
      }
      else if (strncasecmp(optarg, "rr", 2) == 0){
        policy = SCHED_RR;
        policy_string = "SCHED_RR";
      }
      else ;
      break;
    case 'p':
      priority = atoi(optarg); 
      if (policy != SCHED_FIFO && policy != SCHED_RR)
        policy = SCHED_FIFO;
      break;
    case 'o':
      ep_rxtx_socket_timeout = atoi(optarg); 
      if (ep_rxtx_socket_timeout < 0)
        error = 1;
      break;
    case 'h':
      help(0);
      break;
    case '?':
      help(0);
      break;   
    }
  }
  
  if (affinity >= MAX_CPUS){
    fprintf(stderr, "CPU #%d not found (%ld CPUs are available)\n",affinity, MAX_CPUS);
    error = 1;
  }

  if(ep_frame_size > ETH_FRAME_LEN){
    fprintf(stderr, "Wrong 11p frame size (values between 64 and 1518) \n");
    error = 1;
  }

  if(eth_frame_size > ETH_FRAME_LEN){
    fprintf(stderr, "Wrong Ethernet frame size (values between 64 and 1518) \n");
    error = 1;
  }
  
  if (priority < 0 || priority > 99){
    fprintf(stderr, "wrong RT priority %d (1 to 99)\n", priority);
    error = 1;
  }

  if (priority && policy != SCHED_FIFO && policy != SCHED_RR) {
    fprintf(stderr, "RT priorities are assignable under SCHED_FIFO and SCHED_RR\n");
    policy = SCHED_FIFO;
  }

  if ((policy == SCHED_FIFO || policy == SCHED_RR) && priority == 0) {
    printf("default RT priority is set to %d\n", DEFAULT_RT_PRIORITY);
    priority = DEFAULT_RT_PRIORITY;
  }
  
  if ((policy == SCHED_FIFO || policy == SCHED_RR) && priority == 0) {
    printf("# RT priority is set to %d\n", DEFAULT_RT_PRIORITY);
    priority = DEFAULT_RT_PRIORITY;
  }
  
  if (error) help(1); 
}


void display(bool spatem_presence, SPATEM* spatem, int index){

  if(!termination){
  
    start_color();
    use_default_colors();
    
    init_color(COLOR_CYAN, 169, 169, 169);
    
    init_pair(1, COLOR_BLACK, COLOR_WHITE);     
    init_pair(2, COLOR_RED, COLOR_WHITE);
    init_pair(3, COLOR_CYAN, COLOR_WHITE);
    
    bkgd(COLOR_PAIR(1));
    
    mvprintw(0, 0,  "# /dev/cpu_dma_latency set to 0us", latency_target_value);
    mvprintw(1, 0,  "# scheduling policy is %s", policy_string);
    if (policy != SCHED_OTHER) mvprintw(2, 0, "# priority is %d", priority);
    mvprintw(3, 0,  "# size of 11p frames is %d", ep_frame_size);
    mvprintw(4, 0,  "# size of ITS-G5 data (SPATEM) is %d", ep_data_size);
    mvprintw(5, 0,  "# size of Ethernet frames is %d", eth_frame_size);
    mvprintw(6, 0,  "# size of Ethernet data is %d", eth_data_size);
    mvprintw(7, 0,  "# size of a SPATEM message is %zu", sizeof(SPATEM));
    mvprintw(8, 0,  "# global main loop launched ...");
    mvprintw(9, 0,  "# 11p RX/TX socket created ...");
    mvprintw(10, 0, "# 11p RX socket binding to %s (port %u) done", ep_dest_string_ip, ep_dest_port);
    mvprintw(11, 0, "# SPATEM messages received on %s (port %u)", ep_dest_string_ip, ep_dest_port);
    mvprintw(12, 0, "# SPATEM are to be acknowledged by %s (port %u)", ep_src_string_ip, ep_src_port); 
    mvprintw(13, 0, "# SPATEM events are transmitted to endpoint %s (port %u)",
             eth_dest_string_ip, eth_dest_port);
    mvprintw(14, 0, "\n");
    
    if (spatem_presence) {
    
      attron(COLOR_PAIR(2));
      attron(A_BOLD);
      mvprintw(15, 0, "SPATEM index: %d", index);
      mvprintw(16, 0, "|------------------------------------------------------------------------|");
      mvprintw(17, 0, "| SPATEM message is displayed                                            |");
      mvprintw(18, 0, "|------------------------------------------------------------------------|");
      mvprintw(19, 0, "| ......                                                                 |");
      mvprintw(20, 0, "|------------------------------------------------------------------------|");
      mvprintw(21, 0, "| Field \"id\": %02u                                                         |",
               spatem->intersection.id);
      mvprintw(22, 0, "|------------------------------------------------------------------------|");
      mvprintw(23, 0, "| Field \"event_state\":    %02u                                             |",
               spatem->intersection.state.event_state);
      mvprintw(24, 0, "|------------------------------------------------------------------------|");
      mvprintw(25, 0, "| ......                                                                 |");
      mvprintw(26, 0, "|------------------------------------------------------------------------|");
      mvprintw(27, 0, "\n");
      mvprintw(28, 0, "Id = 01 (SPATEM message type: TIM traffic light)");
      mvprintw(29, 0, "Event state = 01 (RED light)");
      attroff(A_BOLD);    
      attroff(COLOR_PAIR(2));
    }
    else{
      
      attron(COLOR_PAIR(3));
      attron(A_BOLD);    
      mvprintw(15, 0, "SPATEM index: no index since no SPATEM received");
      mvprintw(16, 0, "|------------------------------------------------------------------------|");
      mvprintw(17, 0, "| This is to represent \"No SPATEM messages received\"                     |");
      mvprintw(18, 0, "|------------------------------------------------------------------------|");
      mvprintw(19, 0, "| XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX |");
      mvprintw(20, 0, "|------------------------------------------------------------------------|");
      mvprintw(21, 0, "| XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX |");
      mvprintw(22, 0, "|------------------------------------------------------------------------|");
      mvprintw(23, 0, "| XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX |");
      mvprintw(24, 0, "|------------------------------------------------------------------------|");
      mvprintw(25, 0, "| XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX |");
      mvprintw(26, 0, "|------------------------------------------------------------------------|");
      attroff(A_BOLD);
      attroff(COLOR_PAIR(3));
      
    }
    
    refresh();
  }
}


void set_cpu_dma_latency(void)
{
  struct stat s;
  int err;
 
  err = stat("/dev/cpu_dma_latency", &s);
  if (err == -1) {
    endwin();
    printf("ERROR / stat /dev/cpu_dma_latency failed\n");
    return;
  }

  latency_target_fd = open("/dev/cpu_dma_latency", O_RDWR);
  if (latency_target_fd == -1) {
    endwin();
    printf("ERROR / open /dev/cpu_dma_latency failed\n");
    return;
  }

  err = write(latency_target_fd, &latency_target_value, 4);
  if (err < 1) {
    endwin();
    printf("ERROR / write %d in /dev/cpu_dma_latency failed\n", latency_target_value);
    close(latency_target_fd);
    return;
  }
}

void display_abortion(){
  
  clear();
  mvprintw(0, 0,  "# user SIGINT detected");
  mvprintw(1, 0,  "# apu_tx aborted");
  refresh();
  
}


static void abortion_handler(int sig){
  termination = 1;
    
  // close opened sockets
  if (ep_rxtx_socket > 0) close(ep_rxtx_socket);
  if (eth_tx_socket > 0) close(eth_tx_socket);

  // free buffers
  free(spatem);
  free(ep_rx_buffer);
  free(ep_tx_buffer);
  free(eth_tx_buffer);
  
  // memory allocation unlock
  munlockall();
  
  // close the latency_target_fd (/dev/cpu_dma_latency)
  if (latency_target_fd >= 0) close(latency_target_fd);

  display_abortion();
  sleep(1);
}

void help(int error){
  endwin();
  printf("# usage: sudo ./apu_rxw <options>\n"
         "  -d D    --11p_ip_address=D     set the 802.11p source IP address #D\n"
         "  -e D    --eth_ip_address=D     set the Ethernet destination IP address #D\n"
         "  -r R    --common_port=R        set the common port #R\n"
         "  -s S    --11p_frame_size=S     set the 11p frame size #S\n"
         "  -z S    --eth_frame_size=S     set the Ethernet frame size #S\n"
         "  -a N    --affinity=N           run on processor #N\n"
         "  -y P    --policy=P             set the scheduling policy:\n" 
         "                                   SCHED_FIFO (#P is fifo, default) or\n" 
         "                                   SCHED_RR (#P is rr)\n"
         "  -p P   --priority=P            set threads' real-time priority\n"
         "  -o T   --11p_socket_timeout=T  set the 802.11p socket's timeout in ms"
         "                                   (default 200ms)\n"
         "  -h     --help                  the help menu\n");
  if(error) exit(EXIT_FAILURE);
  exit(EXIT_SUCCESS);
}

