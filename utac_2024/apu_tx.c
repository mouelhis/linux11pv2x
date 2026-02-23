#define _GNU_SOURCE

#include <signal.h>
#include <sched.h>
#include <getopt.h>
#include <pthread.h>
#include <errno.h>
#include <inttypes.h>

#include "common.h"
#include "spatem.h"

// constants 
#define NSEC_PER_SEC                    1000000000
#define MAX_FRAME_SIZE                  1518
#define MIN_FRAME_SIZE                  64
#define EP_ACK_SIZE                     56
#define CIRCULAR_MAX_SIZE               1000000
#define MAX_CPUS                        sysconf(_SC_NPROCESSORS_CONF)
#define MAX_TOKENS                      6
#define MAX_TIMEOUTS                    100

// default values
#define DEFAULT_PERIOD                  10 // en ms 
#define DEFAULT_RT_PRIORITY             50
#define DEFAULT_EP_FRAME_SIZE           100
#define DEFAULT_ETH_FRAME_SIZE          100 
#define DEFAULT_EP_SRC_IP               "192.168.0.100"
#define DEFAULT_EP_DEST_IP              "192.168.0.200"
#define DEFAULT_ETH_SRC_IP              "193.169.50.100"
#define DEFAULT_ETH_DEST_IP             "193.169.50.200"
#define DEFAULT_EP_SRC_PORT             5000
#define DEFAULT_EP_DEST_PORT            5000
#define DEFAULT_ETH_DEST_PORT           5000
#define DEFAULT_ETH_SRC_PORT            5000

// sockets 
int ep_txrx_socket;
int eth_rx_socket;

// timeouts variable of Ethernet sockets
int eth_rx_socket_timeouts = 0;

// 11p tx declarations
char *ep_dest_string_ip = DEFAULT_EP_DEST_IP;
struct addrinfo ep_dest_addrinfo_ip;
struct addrinfo* ep_dest_addrinfo_ip_result;
struct sockaddr_in ep_dest_sockaddr_ip;
socklen_t ep_dest_sockaddr_ip_length;
uint16_t ep_dest_port = DEFAULT_EP_DEST_PORT;
uint8_t *ep_tx_buffer;

// 11p rx declarations
char* ep_src_string_ip = DEFAULT_EP_SRC_IP;
struct addrinfo ep_src_addrinfo_ip;
struct addrinfo* ep_src_addrinfo_ip_result;
struct sockaddr_in ep_src_sockaddr_ip;
socklen_t ep_src_sockaddr_ip_length;
uint16_t ep_src_port = DEFAULT_EP_SRC_PORT;
uint8_t *ep_rx_buffer;
char *ep_rx_tokens[MAX_TOKENS];

// eth rx declarations
char *eth_dest_string_ip = DEFAULT_ETH_DEST_IP;
struct sockaddr_in eth_dest_sockaddr_ip;
uint16_t eth_dest_port = DEFAULT_ETH_DEST_PORT;
uint8_t *eth_rx_buffer;

// eth tx declarations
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
int period = DEFAULT_PERIOD; 
int spatem_msg_tx_affinity = -1;
int spatem_ack_rx_affinity = -1;
int event_echo_rx_affinity = -1;

// latency reduction trick
static int latency_target_fd = -1;
static int32_t latency_target_value = 0;
void set_cpu_dma_latency(void);

// rtt & latency data plots
long diff_plus_rtt;
long diff;
long rtt; 
long max_rtt = 0;
long min_rtt = 999999999;
long sum_rtt = 0;
long avg_rtt = 0;

// global timeout
time_t global_timeout = 15; // in seconds

// RTT time data
struct rtt_time_data {
  struct timespec spatem_msg_tx_instant;
  struct timespec spatem_msg_rx_instant;
  struct timespec spatem_ack_tx_instant;
  struct timespec spatem_ack_rx_instant;
};
struct rtt_time_data circular[CIRCULAR_MAX_SIZE];

// human presence 
uint8_t red_light_event = 0;

// termination / user abortion 
volatile int termination = 0;

// options
static struct option long_options[] = {
  {"11p IP destination address", required_argument, NULL, 'd'},
  {"Ethernet IP source address", required_argument, NULL, 'e'},
  {"common port", required_argument, NULL, 'r'}, 
  {"11p frame size", required_argument, NULL, 's'},
  {"Ethernet frame size", required_argument, NULL, 'z'},
  {"SPATEM message TX thread affinity", required_argument, NULL, 'a'},
  {"SPATEM acknowledgment RX thread affinity", required_argument, NULL, 'b'},
  {"Event echo RX thread affinity", required_argument, NULL, 'c'},
  {"scheduling policy", required_argument, NULL, 'y'},
  {"real-time priority", required_argument, NULL, 'p'},
  {"SPATEM msg tx period", required_argument, NULL, 't'},
  {"global timeout", required_argument, NULL, 't'},
  {"help", no_argument, NULL, 'h'},
  {"options error", no_argument, NULL, '?'},
  {NULL, 0, NULL, 0}
};


// help and options
void process_options(int argc, char *argv[]);
void help(int error);

// abortion signal handler
static void abortion_handler(int sig);

// ncurses display 
void display_information(bool refresh);
void display_rtt_statistics(int count, int index);
void display_abortion();

// External events echo RX (via Ethernet)
void *event_echo_eth_rx();

// SPATEM acknowledgment RX thread core
void *spatem_ack_11p_rx();

// nanosecond diff
static inline int64_t calcdiff_ns(struct timespec t1, struct timespec t2){
  int64_t diff;
  diff = NSEC_PER_SEC * ((int64_t)t1.tv_sec - (int64_t)t2.tv_sec);
  diff += ((int64_t)t1.tv_nsec - (int64_t)t2.tv_nsec);
  return diff;
}

static inline int64_t calcsum_ns(struct timespec t1, struct timespec t2){
  int64_t sum;
  sum = NSEC_PER_SEC * ((int64_t) t1.tv_sec + (int64_t) t2.tv_sec);
  sum += ((int64_t)t1.tv_nsec + (int64_t)t2.tv_nsec);
  return sum;
}

// main program
int main(int argc, char *argv[]){

  // scheduling parameters
  struct sched_param sched_params;

  // current CPU
  cpu_set_t mask;

  // the process three threads
  pthread_t spatem_msg_11p_tx_tid;
  pthread_t spatem_ack_11p_rx_tid;
  pthread_t event_echo_eth_rx_tid;

  // current SPATEM message to be sent
  SPATEM* spatem = NULL;

  // the index of current sent SPATEM message
  int spatem_index = 0;

  // the current instant at which the SPATEM message is sent
  struct timespec spatem_msg_tx_instant; 

  // the periodic next
  struct timespec next;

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

  // get the main process options
  process_options(argc, argv);

  // needed for real-time and low network tx/rx latency
  lock_memory();
  stack_prefault();
  set_cpu_dma_latency();

  // set the CPU affinity of spatem_msg_11p_tx_tid
  if (spatem_msg_tx_affinity >= 0){
    CPU_ZERO(&mask);
    CPU_SET(spatem_msg_tx_affinity, &mask);
    spatem_msg_11p_tx_tid = pthread_self();
    if (pthread_setaffinity_np(spatem_msg_11p_tx_tid, sizeof(mask), &mask) == -1)
      fprintf(stderr, "could not set CPU affinity #%d to the SPATEM tx thread\n", spatem_msg_tx_affinity);
  }

  // scheduling global policy setting
  memset(&sched_params, 0, sizeof(sched_params));
  sched_params.sched_priority = priority;
  sched_setscheduler(0, policy, &sched_params);

  // initialize the RTT time data of SPATEM messages ping-pongs
  (void)memset(&circular, 0, sizeof(circular));

  // global 11p TX/RX socket creation
  ep_txrx_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  
  if (ep_txrx_socket == -1) {
    endwin();
    perror("ERROR / socket creation");
    return ERROR_SOCKET_CREATION;
  }

  // 11p destination IP address (local) data structure preparation
  (void)memset(&ep_dest_sockaddr_ip, 0, sizeof(ep_dest_sockaddr_ip));
  ep_dest_sockaddr_ip.sin_family = AF_INET;
  //ep_dest_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; 
  ep_dest_sockaddr_ip.sin_port = htons((unsigned short)ep_dest_port);

  // 11p RX IP address conversion (from the input string)
  if (inet_aton(ep_dest_string_ip, &ep_dest_sockaddr_ip.sin_addr) == 0) {
    endwin();
    perror("ERROR / 11p IP string conversion failed");
    exit(ERROR_IP_CONVERSION);
  }

  // create event_echo_eth_rx thread 
  (void)pthread_create(&event_echo_eth_rx_tid, NULL, event_echo_eth_rx, NULL);

  // create spatem_ack_rx thread
  (void)pthread_create(&spatem_ack_11p_rx_tid, NULL, spatem_ack_11p_rx, NULL);

  // periodic behavior of spatem_msg_11p_tx_tid (the main thread)
  period = period * 1000000; // to nanoseconds

  // set the time reference of spatem_msg_11p_tx_tid periodic activity
  clock_gettime(CLOCK_MONOTONIC, &next);

  // spatem_msg_11p_tx_tid periodic activity
  while (!termination){

    if (red_light_event){

      // SPATEM message elaboration
      spatem = create_spatem_message();   
      
      if (spatem == NULL) {
        endwin();
        perror("ERROR / SPATEM message creation failed");
        if (ep_txrx_socket > 0) close(ep_txrx_socket);
        return ERROR_SPATEM_MESSAGE_CREATION;
      }

      // set the right filed in the SPATEM message
      spatem->intersection.id = SPATEM_MSG_TYPE_TIM_TRAFFIC_LIGHT;
      spatem->intersection.state.event_state = SPATEM_TRAFFIC_LIGHT_STATE_RED;
   
      // buffer preparation for indexed SPATEMs 
      ep_tx_buffer = (uint8_t *)calloc(ep_data_size, sizeof(uint8_t));
      
      if (ep_tx_buffer == NULL) {
        endwin();
        perror("ERROR / 11p TX buffer memory allocation failed");
        free(spatem);
        return ERROR_BUFFER_ALLOCATION;
      }

      // clean the indexed SPATEM buffer
      (void)memset(ep_tx_buffer, '\0',ep_data_size);   

      // buffer pointer (the SPATEM is copied first then its index)
      uint8_t* curr_ptr_ep_tx_buffer = ep_tx_buffer; 
      memcpy(curr_ptr_ep_tx_buffer, spatem, sizeof(SPATEM));
      curr_ptr_ep_tx_buffer += sizeof(SPATEM);
      memcpy(curr_ptr_ep_tx_buffer, &spatem_index, sizeof(int));

      // mark the time of sending the indexed SPATEM buffer on the 11p network
      clock_gettime(CLOCK_MONOTONIC, &spatem_msg_tx_instant);

      // send the indexed SPATEM buffer
      int ret = sendto(ep_txrx_socket, ep_tx_buffer, ep_data_size, MSG_DONTWAIT,
                       (struct sockaddr *)&ep_dest_sockaddr_ip, sizeof(ep_dest_sockaddr_ip));
      
      if (ret < 0 && !termination) {
        endwin();
        perror("ERROR / spatem_msg_tx failed");
        free(spatem);
        free(ep_tx_buffer);
        if (ep_txrx_socket > 0) close(ep_txrx_socket);
        return ERROR_MESSAGE_SENDING;
      }
      
      // save the RTT time TX data in circular
      circular[spatem_index % CIRCULAR_MAX_SIZE].spatem_msg_tx_instant.tv_sec =
        spatem_msg_tx_instant.tv_sec;
      circular[spatem_index % CIRCULAR_MAX_SIZE].spatem_msg_tx_instant.tv_nsec =
        spatem_msg_tx_instant.tv_nsec;

      // increment the current SPATEM index
      spatem_index++;
      
    }

    display_information(true);
    
    // update the periodic next
    if (next.tv_nsec > (NSEC_PER_SEC - period)) {
      next.tv_nsec += period - NSEC_PER_SEC;
      next.tv_sec++;
    }
    else next.tv_nsec += period;

    // delay until the periodic next
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
  }
  
  //  wait for the termination of event_echo_eth_rx_tid and spatem_ack_11p_rx_tid
  pthread_join(event_echo_eth_rx_tid, NULL);
  pthread_join(spatem_ack_11p_rx_tid, NULL);
  
  // close opened sockets
  if (ep_txrx_socket > 0) close(ep_txrx_socket);
  if (eth_rx_socket > 0) close(eth_rx_socket);
 
  free(spatem);
  free(ep_tx_buffer);
  free(ep_rx_buffer);
  free(eth_rx_buffer);
  
  // memory allocation unlock
  munlockall();
  
  // close latency_target_fd (/dev/cpu_dma_latency)
  //   set by the procedure set_cpu_dma_latency(void)
  if (latency_target_fd >= 0) close(latency_target_fd);
    
  return NO_ERROR;  
}


void *event_echo_eth_rx(){

  // current CPU
  cpu_set_t mask;

  // the self TID of event_echo_eth_rx
  pthread_t tid;

  // used to save the IP of received event echos
  struct sockaddr_in eth_src_l_sockaddr_ip;
  socklen_t eth_src_l_sockaddr_ip_length;

  // the socket's listening timeout
  struct timeval eth_rx_socket_timeout;

  // the whole thread's timeout
  time_t event_echos_timeout_start;
  time_t event_echos_timeout_end;

  // set the CPU affinity of event_echo_eth_rx_tid
  //   if event_echo_rx_affinity is not specified, it takes
  //   the same affinity as spatem_msg (the main() task)  
  if(event_echo_rx_affinity >= 0){
    CPU_ZERO(&mask);
    CPU_SET(event_echo_rx_affinity, &mask);
    tid = pthread_self();
    if(pthread_setaffinity_np(tid, sizeof(mask), &mask) == -1)
      fprintf(stderr, "ERROR (eth_rx): could not set CPU affinity to #%d!\n", event_echo_rx_affinity);
  }

  // Ethernet RX socket creation
  eth_rx_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (eth_rx_socket == -1) {
    endwin();
    perror("ERROR / socket creation");
    exit(ERROR_SOCKET_CREATION);
  }

  // set Ethernet socket listening timeout
  eth_rx_socket_timeout.tv_sec = 2; // two seconds 
  eth_rx_socket_timeout.tv_usec = 0;
  if (setsockopt(eth_rx_socket, SOL_SOCKET, SO_RCVTIMEO,
                 &eth_rx_socket_timeout, sizeof(eth_rx_socket_timeout)) < 0) {
    endwin();
    perror("ERROR / setting Ethernet RX socket timeout");
    exit(ERROR_SOCKET_OPTIONS);
  }

  // Ethernet RX IP address (local) data structure preparation
  (void)memset(&eth_dest_sockaddr_ip, 0, sizeof(eth_dest_sockaddr_ip));
  eth_dest_sockaddr_ip.sin_family = AF_INET;
  //eth_dest_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; // don't listen on any input address
  eth_dest_sockaddr_ip.sin_port =  htons((unsigned short)eth_dest_port);

  // Ethernet RX IP address conversion (from the input string)
  if (inet_aton(eth_dest_string_ip, &eth_dest_sockaddr_ip.sin_addr) == 0) {
    endwin();
    perror("ERROR / Ethernet IP string conversion failed");
    exit(ERROR_IP_CONVERSION);
  }

  // bind listening events echos on the converted Ethernet IP address (local)
  if (bind(eth_rx_socket, (struct sockaddr *)&eth_dest_sockaddr_ip,
           sizeof(eth_dest_sockaddr_ip)) == -1) {
    endwin();
    perror("ERROR / Ethernet RX socket binding failed");
    if (eth_rx_socket > 0) close(eth_rx_socket);
    exit(ERROR_SOCKET_BINDING);
  }
  
  // input Ethernet events buffer preparation
  eth_rx_buffer = (uint8_t *)calloc(eth_data_size, sizeof(uint8_t));
  if (eth_rx_buffer == NULL) {
    endwin();
    perror("ERROR / Ethernet RX buffer memory allocation failed");
    exit(ERROR_BUFFER_ALLOCATION);
  }

  // set event_echo_eth_rx_tid's timeout period
  event_echos_timeout_start = time(NULL);
  event_echos_timeout_end = event_echos_timeout_start + global_timeout;

  // event_echo_eth_rx_tid's loop 
  while (!termination && event_echos_timeout_start < event_echos_timeout_end) {
    
    // clean the source Ethernet IP address data structure
    (void)memset(&eth_src_l_sockaddr_ip, 0, sizeof(eth_src_l_sockaddr_ip));
    eth_src_l_sockaddr_ip_length = sizeof(eth_src_l_sockaddr_ip);

    // clean the input Ethernet events buffer after previous usage
    (void)memset(eth_rx_buffer, '\0',eth_data_size);

    // listen input Ethernet events
    int ret = recvfrom(eth_rx_socket, eth_rx_buffer, eth_data_size, 0,
                       (struct sockaddr *)&eth_src_l_sockaddr_ip, &eth_src_l_sockaddr_ip_length);

    if (ret < 0){
      // this is a socket timeout after two seconds
      eth_rx_socket_timeouts++;
      // if at least 100 consecutive timeouts, means that
      // 1/ connection is dropped
      // 2/ no need to keep red_light_event = 1 if it was
      //    otherwise fake SPATEM messages will continue to be sent
      //    indefinitely ...
      if (eth_rx_socket_timeouts == MAX_TIMEOUTS){
        red_light_event = 0;
      }
    }
    else{
      // input Ethernet RX buffer received ...
      //   it is simply ignored if not received from the specified source Ethernet IP address
      if (!termination && strcmp(eth_src_string_ip, inet_ntoa(eth_src_l_sockaddr_ip.sin_addr)) == 0){
        memcpy(&red_light_event, eth_rx_buffer, sizeof(uint8_t));
        //printf("%u\n", eth_rx_buffer[0]);
      }
    }
    event_echos_timeout_start = time(NULL);
    
  }

  if (termination || event_echos_timeout_start >= event_echos_timeout_end){
    
    termination = 1;
    red_light_event = 0;
                  
  }
  
  pthread_exit(NULL); 
  
}

void *spatem_ack_11p_rx(){

  // current CPU
  cpu_set_t mask;

  // the self TID of spatem_ack_11p_rx
  pthread_t tid;

  // used to save SPATEM acknowledgments source IP address
  //  it is the destination of SPATEM msg tx)
  struct sockaddr_in ep_dest_l_sockaddr_ip;
  socklen_t ep_dest_l_sockaddr_ip_length;

  // the socket's listening timeout variables
  struct timeval ep_txrx_socket_timeout;
  int ep_txrx_socket_timeouts = 0;

  // the whole thread's timeout
  time_t spatem_s_ack_timeout_start;
  time_t spatem_s_ack_timeout_end;

  // used to compute SPATEMs ping-pongs RTTs
  struct timespec spatem_ack_rx_instant; 

  // SPATEMs indexes and count
  int spatem_ack_rx_index = 0;
  int spatem_acks_count = 0;

  // 11p frames statistics 
  int nb_ep_frames = 0;
  int nb_lost_frames = 0;

  // set the CPU affinity of spatem_ack_11p_rx_tid
  //   if spatem_ack_rx_affinity is not specified, it takes
  //   the same affinity as spatem_msg (the main() task)  
  if(spatem_ack_rx_affinity >= 0){
    CPU_ZERO(&mask);
    CPU_SET(spatem_ack_rx_affinity, &mask);
    tid = pthread_self();
    if(pthread_setaffinity_np(tid, sizeof(mask), &mask) == -1)
      fprintf(stderr, "ERROR (spatem_ack_rx): could not set CPU affinity to #%d!\n", spatem_ack_rx_affinity);
  }
  
  // set 11p socket listening timeout
  ep_txrx_socket_timeout.tv_sec = 2; // two seconds also
  ep_txrx_socket_timeout.tv_usec = 0;
  if (setsockopt(ep_txrx_socket, SOL_SOCKET, SO_RCVTIMEO,
                 &ep_txrx_socket_timeout, sizeof(ep_txrx_socket_timeout)) < 0) {
    endwin();
    perror("ERROR / setting 11p SPATEM acknowledgment RX socket timeout");
    exit(ERROR_SOCKET_OPTIONS);
  }

  // 11p RX IP address (local) data structure preparation
  (void)memset(&ep_src_sockaddr_ip, 0, sizeof(ep_src_sockaddr_ip));
  ep_src_sockaddr_ip.sin_family = AF_INET;
  //ep_src_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; 
  ep_src_sockaddr_ip.sin_port =  htons((unsigned short)ep_dest_port);

  // 11p RX IP address conversion (from the input string)
  if (inet_aton(ep_src_string_ip, &ep_src_sockaddr_ip.sin_addr) == 0) {
    endwin();
    perror("ERROR / 11p IP string conversion failed");
    exit(ERROR_IP_CONVERSION);
  }

  // bind listening SPATEM acknowledgments on the converted 11p IP address (local)
  if (bind(ep_txrx_socket, (struct sockaddr*)&ep_src_sockaddr_ip,
           sizeof(ep_src_sockaddr_ip)) < 0) {
    endwin();
    perror("ERROR / 11p RX socket binding failed");
    if (ep_txrx_socket > 0) close(ep_txrx_socket);
    exit(ERROR_SOCKET_BINDING);
  }

  // SPATEM acknowledgment RX buffer preparation 
  ep_rx_buffer = (uint8_t *) calloc(EP_ACK_SIZE, sizeof(uint8_t)); 
  if (ep_rx_buffer == NULL) {
    endwin();
    perror("ERROR / 11p RX buffer memory allocation failed");
    exit(ERROR_BUFFER_ALLOCATION);
  }

  // set spatem_ack_11p_rx_tid's timeout period
  spatem_s_ack_timeout_start = time(NULL);
  spatem_s_ack_timeout_end = spatem_s_ack_timeout_start + global_timeout;

  // spatem_ack_11p_rx_tid's loop 
  while (!termination && spatem_s_ack_timeout_start < spatem_s_ack_timeout_end) {

    // clean the source 11p IP address data structure
    (void)memset(&ep_dest_l_sockaddr_ip, 0, sizeof(ep_dest_l_sockaddr_ip));
    ep_dest_l_sockaddr_ip_length = sizeof(ep_dest_l_sockaddr_ip);

    // clean the input 11p SPATEM acknowledgments buffer after previous usage
    (void)memset(ep_rx_buffer, '\0', EP_ACK_SIZE); 
    
    // listen to input SPATEM acknowledgments
    int ret = recvfrom(ep_txrx_socket, ep_rx_buffer, EP_ACK_SIZE, 0,
                       (struct sockaddr *)&ep_dest_l_sockaddr_ip, &ep_dest_l_sockaddr_ip_length);

    // mark the current SPATEM acknowledgment reception instant
    clock_gettime(CLOCK_MONOTONIC, &spatem_ack_rx_instant); 
    
    if (ret < 0){
      // this is a socket timeout after two seconds
      ep_txrx_socket_timeouts++;
    }
    else{

      // input SPATEM acknowledgment  buffer received ...
      //   it is simply ignored if not received from the specified source 11p IP address
      //   which is the destination of SPATEMs
      if(!termination && strcmp(ep_dest_string_ip, inet_ntoa(ep_dest_l_sockaddr_ip.sin_addr)) == 0){

        // tokenize the buffer
        char* token = NULL;
        
        for (int index = 0; index < MAX_TOKENS; index++) ep_rx_tokens[index] = 0;
        token = strtok((char *)ep_rx_buffer, " ");
        
        for (int index = 0; index < MAX_TOKENS; index++){
          if (token == NULL){
            endwin();
            perror("ERROR / empty buffer");
            if (ep_txrx_socket > 0) close(ep_txrx_socket);
            pthread_exit(NULL);
          }
          else{
            ep_rx_tokens[index] = token;
            token = strtok(NULL, " ");
          }
        }
        
        // check if the acknowledgment data are correctly received 
        if (strcmp(ep_rx_tokens[0],"spatem_ack") == 0 && (atoi(ep_rx_tokens[1]) >=  0) &&
            (atol(ep_rx_tokens[2]) >=  0) && (atol(ep_rx_tokens[3]) >=  0) &&
            (atol(ep_rx_tokens[4]) >=  0) && (atol(ep_rx_tokens[5]) >=  0)) {

          // get the corresponding index in circular
          spatem_ack_rx_index = atoi(ep_rx_tokens[1]) % CIRCULAR_MAX_SIZE;

          // save the acknowledgment time data
          circular[spatem_ack_rx_index].spatem_ack_rx_instant.tv_sec = spatem_ack_rx_instant.tv_sec;
          circular[spatem_ack_rx_index].spatem_ack_rx_instant.tv_nsec = spatem_ack_rx_instant.tv_nsec;
          circular[spatem_ack_rx_index].spatem_msg_rx_instant.tv_sec = atol(ep_rx_tokens[2]);
          circular[spatem_ack_rx_index].spatem_msg_rx_instant.tv_nsec = atol(ep_rx_tokens[3]);
          circular[spatem_ack_rx_index].spatem_ack_tx_instant.tv_sec = atol(ep_rx_tokens[4]);
          circular[spatem_ack_rx_index].spatem_ack_tx_instant.tv_nsec = atol(ep_rx_tokens[5]);

          // RTT statistics
          diff_plus_rtt = calcdiff_ns(circular[spatem_ack_rx_index].spatem_ack_rx_instant,
                                      circular[spatem_ack_rx_index].spatem_msg_tx_instant);
          
          diff = calcdiff_ns(circular[spatem_ack_rx_index].spatem_ack_tx_instant,
                             circular[spatem_ack_rx_index].spatem_msg_rx_instant);
          
          rtt = diff_plus_rtt - diff;
          
          if(max_rtt < rtt) max_rtt = rtt;
          if(min_rtt > rtt) min_rtt = rtt; 
          
          sum_rtt += rtt;
          avg_rtt = sum_rtt / (spatem_acks_count+1);
          
          // print important information & RTT statistics
          display_information(true);
          display_rtt_statistics(spatem_acks_count+1,spatem_ack_rx_index);

          // count acknowledgments
          spatem_acks_count++;          
        }    
      }
    }
    
    spatem_s_ack_timeout_start = time(NULL);
  }
  
  if (termination || spatem_s_ack_timeout_start >= spatem_s_ack_timeout_end){
    
    termination = 1;
        
    printf("\n\n");
    
    // SPATEM messages statistics
    for (int i = 0; i < CIRCULAR_MAX_SIZE; i++) {
      if ((circular[i].spatem_ack_rx_instant.tv_nsec == 0 && circular[i].spatem_ack_rx_instant.tv_sec == 0) &&
          (circular[i].spatem_msg_tx_instant.tv_nsec != 0 && circular[i].spatem_msg_tx_instant.tv_sec != 0)) {
        nb_lost_frames++;
      }
    }
    
    nb_ep_frames = spatem_acks_count + nb_lost_frames;

    // clean up ncurses
    endwin();  
    
    printf("\n## statistics\n");
    printf("%d lost from %d 11p frames\n", nb_lost_frames, nb_ep_frames);
    printf("%d 11p RX socket timeouts (of 2s)\n", ep_txrx_socket_timeouts);
    printf("%d Ethernet RX socket timeouts (of 2s)\n", eth_rx_socket_timeouts);
    if(spatem_acks_count > 0 || nb_lost_frames > 0)
      printf("11p PDR: %.2f%%\n", 100 - ((double)nb_lost_frames/((double)nb_ep_frames))*100);
    else
      printf("11p PDR: none\n"); 
    
  }
  pthread_exit(NULL);
  
}


// options handler
void process_options(int argc, char *argv[]){
  int error = 0;
  
  struct sockaddr_in test_ep_dest_sockaddr_ip;
  struct sockaddr_in test_eth_src_sockaddr_ip;
 
  for (;;) {  
    int option_index = 0;
    int opt = getopt_long(argc, argv, "d:e:r:s:z:a:b:c:y:p:t:o:h?", long_options, &option_index);

    if (opt == -1) break;
    
    switch (opt) {
    case 'd':
      // destination 11p IP
      ep_dest_string_ip = optarg;
      if(inet_pton(AF_INET,ep_dest_string_ip, &(test_ep_dest_sockaddr_ip.sin_addr)) == 0)
        error = 1;
      // source 11p IP
      ep_src_string_ip = get_11p_ip(); 
      break;
    case 'e':
      // source Ethernet IP
      eth_src_string_ip = optarg;
      if(inet_pton(AF_INET, eth_src_string_ip, &(test_eth_src_sockaddr_ip.sin_addr)) == 0)
        error = 1;
      // destination Ethernet IP
      eth_dest_string_ip = get_eth_ip();
      break;  
    case 'r':
      ep_dest_port = (unsigned int)atoi(optarg);
      if (ep_dest_port == 0)
	error = 1;
      break;
    case 'a':
      spatem_msg_tx_affinity = atoi(optarg);
      if (spatem_msg_tx_affinity < 0)
	error = 1;
      break;
    case 'b':
      spatem_ack_rx_affinity = atoi(optarg);
      if (spatem_ack_rx_affinity < 0)
	error = 1;
      break;
    case 'c':
      event_echo_rx_affinity = atoi(optarg);
      if (event_echo_rx_affinity < 0)
	error = 1;
      break;
    case 's':
      ep_frame_size = atoi(optarg);
      ep_data_size = ep_frame_size - (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));
      break;
    case 'z':
      eth_frame_size = atoi(optarg);
      eth_data_size = eth_frame_size - (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));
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
    case 't':
      period = atoi(optarg);
      break;
    case 'o':
      global_timeout = (time_t)atoi(optarg);
      break;
    case 'h':
      help(0);
      break;
    case '?':
      help(0);
      break;   
    }
  }

  if (spatem_msg_tx_affinity >= MAX_CPUS){
    fprintf(stderr, "CPU #%d not found (%ld CPUs are available)\n", spatem_msg_tx_affinity, MAX_CPUS);
    error = 1;
  }
 
  if (spatem_ack_rx_affinity >= MAX_CPUS){
    fprintf(stderr, "CPU #%d not found (%ld CPUs are available)\n", spatem_ack_rx_affinity, MAX_CPUS);
    error = 1;
  }

  if (event_echo_rx_affinity >= MAX_CPUS){
    fprintf(stderr, "CPU #%d not found (%ld CPUs are available)\n", event_echo_rx_affinity, MAX_CPUS);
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
    fprintf(stderr, "Wrong RT priority %d (1 to 99)\n", priority);
    error = 1;
  }

  if (priority && policy != SCHED_FIFO && policy != SCHED_RR) {
    fprintf(stderr, "RT priorities are only assignable under SCHED_FIFO or SCHED_RR\n");
    policy = SCHED_FIFO;
  }

  if ((policy == SCHED_FIFO || policy == SCHED_RR) && priority == 0) {
    printf("# RT priority is set to %d\n", DEFAULT_RT_PRIORITY);
    priority = DEFAULT_RT_PRIORITY;
  }
  
  if(period <= 0){
    fprintf(stderr, "Wrong inter-communication period (non-null natural value)\n");
    error = 1;
  }
  
  if (error) help(1); 
}

void display_information(bool refresh){
  start_color();
  use_default_colors();
  
  init_color(COLOR_CYAN, 169, 169, 169);
  
  init_pair(1, COLOR_BLACK, COLOR_WHITE);     
  init_pair(2, COLOR_RED, COLOR_WHITE);
  init_pair(3, COLOR_CYAN, COLOR_WHITE);
  
  bkgd(COLOR_PAIR(1));

  mvprintw(0, 0,  "# /dev/cpu_dma_latency set to 0us", latency_target_value);
  mvprintw(1, 0,  "# global scheduling policy is %s", policy_string);
  if (policy != SCHED_OTHER) mvprintw(2, 0, "# golobal priority is %d", priority);
  mvprintw(3, 0,  "# size of 11p frames is %d", ep_frame_size);
  mvprintw(4, 0,  "# size of ITS-G5 data (SPATEM) is %d", ep_data_size);
  mvprintw(5, 0,  "# size of Ethernet frames is %d", eth_frame_size);
  mvprintw(6, 0,  "# size of Ethernet data is %d", eth_data_size);
  mvprintw(7, 0,  "# size of a SPATEM message is %zu", sizeof(SPATEM));
  mvprintw(8, 0,  "# SPATEM messages 11p TX loop thread launched ...");
  mvprintw(9, 0,  "# SPATEM acknowledgment 11p RX loop thread launched ...");
  mvprintw(10, 0, "# Ethernet event RX loop thread launched ...");
  mvprintw(11, 0, "# 11p TX/RX socket created ...");
  mvprintw(12, 0, "# Ethernet RX socket created ...");
  mvprintw(13, 0, "# Ethernet RX socket binding to %s (port %u) done", eth_dest_string_ip, eth_dest_port);
  mvprintw(14, 0, "# 11p RX socket binding to %s (port %u) done", ep_src_string_ip, ep_src_port);
  mvprintw(15, 0, "# listen events echo on Ethernet %s (port %u) ...", eth_dest_string_ip, eth_dest_port);
  mvprintw(16, 0, "# at each event echo, a SPATEM is sent to %s (port %u) each %d ms",
           ep_dest_string_ip, ep_dest_port, period / 1000000);
  mvprintw(17, 0, "# listen SPATEM acknowledgment timestamps on 11p %s (port %u) ...", ep_src_string_ip, ep_src_port);
  mvprintw(18, 0, "\n");

  mvprintw(19, 0, "# C is the number of received SPATEM acknowledgments");
  mvprintw(20, 0, "# I is the SPATEM message index in the RTT circular time data table");
  mvprintw(21, 0, "# RTT is Round-Trip Time");
  mvprintw(22, 0, "# Diff is the delay between the SPATEM emission and its acknowledgment (to determine network RTT)");
  mvprintw(23, 0, "# AL is the average latency = RTT/2");
  mvprintw(23, 0, "# Min is the minimal value");
  mvprintw(24, 0, "# Act is the actual value");
  mvprintw(25, 0, "# Avg is the average value");
  mvprintw(26, 0, "# Max is the maximal value");
  mvprintw(27, 0, "# RPT is the 11p receiver processing time of the SPATEM message");
  mvprintw(28, 0, "\n");
  
  if(refresh) refresh();
}

void display_rtt_statistics(int count, int index){  
  attron(A_BOLD);
  mvprintw(29, 0, "C:%07d I:%06d | RTT/AL :: Act:%ld | RPT:%ld", count, index, rtt, diff);
  attron(COLOR_PAIR(2));
  mvprintw(30, 19, "| RTT/AL :: Min:%ld/%ld Avg:%ld/%ld Max:%ld/%ld",
           min_rtt, min_rtt/2, avg_rtt, avg_rtt/2, max_rtt, max_rtt/2);
  attroff(COLOR_PAIR(2));
  attroff(A_BOLD);
  
  refresh();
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
  red_light_event = 0;
  display_abortion();
  sleep(1);
}




void help(int error){
  endwin();
  printf("# usage: sudo ./apu_tx <options>\n"
         "  -d D    --11p_ip_address=D         set the 80.211p destination IP address #D\n"
         "  -e D    --eth_ip_address=D         set the Ethernet source IP address #D\n"
         "  -r R    --common_port=R            set the common port #R\n"
         "  -s S    --11p_frame_size=S         set the 11p frame size #S\n"
         "  -z S    --eth_frame_size=S         set the Ethernet frame size #S\n"
         "  -a N    --spatem_msg_tx_affinity=N   run SPATEM tx thread on processor #N\n"
         "                                       if -b and -c are not set, all threads run on the same core\n"
         "  -b N    --spatem_ack_rx_affinity=N   run SPATEM ack rx thread on processor #N\n"
         "  -c N    --event_echo_affinity=N    run event echo rx thread on processor #N\n"
         "  -y P    --policy=P                 set threads scheduling policy #P:\n" 
         "                                       SCHED_FIFO (#P is fifo, default) or SCHED_RR (#P is rr)\n"
         "  -p P    --priority=P               set threads' real-time priority #P\n"
         "  -t T    --period=T                 set inter-requests period to #T ms (default 10ms)\n"
         "  -o T    --timeout=T                set the global timeout of the test to #T (default 20s)\n"
         "                                       it shall be sufficiently greater than period*samples\n"
         "  -h      --help                     the help\n");
  if(error) exit(EXIT_FAILURE);
  exit(EXIT_SUCCESS); 
}
