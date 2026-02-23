#define _GNU_SOURCE

#include <signal.h>
#include <sched.h>
#include <getopt.h>
#include <pthread.h>
#include <errno.h>
#include <inttypes.h>


#include "common.h"
 

// constants & default values
#define NSEC_PER_SEC                         1000000000
#define MAX_FRAME_SIZE                       1518
#define MIN_FRAME_SIZE                       64
#define EP_ACK_SIZE                          56
#define CIRCULAR_MAX_SIZE                    1000000
#define MAX_CPUS                             sysconf(_SC_NPROCESSORS_CONF)
#define TOKEN_NUM                            6
#define MAX_PLOT                             1000
                                             
#define DEFAULT_PERIOD                       10 
#define DEFAULT_RT_PRIORITY                  50
#define DEFAULT_FRAME_SIZE                   100
#define DEFAULT_SRC_IP                       "192.168.0.100"
#define DEFAULT_DEST_IP                      "192.168.0.200"
#define DEFAULT_SRC_PORT                     5000
#define DEFAULT_DEST_PORT                    5000

// the common socket
int txrx_socket;

// tx declarations
char *dest_string_ip = DEFAULT_DEST_IP;
struct addrinfo dest_addrinfo_ip;
struct addrinfo* dest_addrinfo_ip_result;
struct sockaddr_in dest_sockaddr_ip;
uint16_t dest_port = DEFAULT_DEST_PORT;
uint8_t *tx_buffer;

// rx declarations
char* src_string_ip = DEFAULT_SRC_IP;
struct addrinfo src_addrinfo_ip;
struct addrinfo* src_addrinfo_ip_result;
struct sockaddr_in src_sockaddr_ip;
socklen_t src_sockaddr_ip_length;
uint16_t src_port = DEFAULT_SRC_PORT;
uint8_t *rx_buffer;
char *well_array[TOKEN_NUM];

// frame & data sizes
int frame_size = DEFAULT_FRAME_SIZE;
int data_size = DEFAULT_FRAME_SIZE -
  (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));

// synchronization & user abortion 
volatile int termination = 0;

// various real-time parameters
int policy = SCHED_OTHER;	
char* policy_string = "SCHED_OTHER";	
int priority = 0;
int max_pingpongs = 0;
int histogram = 0;
int period = DEFAULT_PERIOD; 
int ping_tx_affinity = -1;
int pong_rx_affinity = -1;
int ping_index = 0;
int pong_rx_index = 0;

// rtt & latency data plots
long diff_plus_rtt;
long diff;
long rtt; // = delta
long max_rtt = 0;
long min_rtt = 999999999;
long sum_rtt = 0;
long avg_rtt = 0;
long plot_index;
uint64_t plot[MAX_PLOT] = {0} ;

// total number of sent packages (lost or not)
int nb_packages = 0;

// global timeout
time_t global_timeout = 15; // 15 seconds

void write_samples_data(uint64_t *array_plot);
void write_cdf_data(int cycle, uint64_t *array_plot);

// ntp data
struct ntp {
  struct timespec ping_tx_instant;
  struct timespec ping_rx_instant;
  struct timespec pong_tx_instant;
  struct timespec pong_rx_instant;
};
struct ntp circular_ntp[CIRCULAR_MAX_SIZE];

int min_delta_index;
int64_t theta;

struct timespec ping_tx_instant; // current

// latency trick
static int latency_target_fd = -1;
static int32_t latency_target_value = 0;
static inline void set_cpu_dma_latency(void);

// options
static struct option long_options[] = {
  {"IP address", required_argument, NULL, 'd'},
  {"port", required_argument, NULL, 'r'}, 
  {"packet size", required_argument, NULL, 's'},
  {"ping affinity", required_argument, NULL, 'a'},
  {"pong rx affinity", required_argument, NULL, 'b'},
  {"policy", required_argument, NULL, 'y'},
  {"priority", required_argument, NULL, 'p'},
  {"samples", required_argument, NULL, 'i'},
  {"period", required_argument, NULL, 't'},
  {"histogram", optional_argument, NULL, 'g'},
  {"help", no_argument, NULL, 'h'},
  {"options error", no_argument, NULL, '?'},
  {NULL, 0, NULL, 0}
};

void process_options(int argc, char *argv[]);
void help(int error);

// abortion signal handler
static void abortion_handler(int sig);

// ncurses display 
static inline void display_information();
static inline void display_abortion();
static inline void display_rtt_statistics(int count, int index);

// pong rx threads' core
void *pong_rx();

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


// the ping tx thread (in main) 
int main(int argc, char *argv[]){

  struct sched_param sched_params;
  
  //current CPU
  cpu_set_t mask;

  // thread ids
  pthread_t ping_tid;
  pthread_t pong_rx_tid;

  // RT periodic task release instants
  struct timespec next;

  // initialize ncurses
  initscr();

  // don't display input characters
  noecho();

  // hide the cursor
  curs_set(1);

  // user abortion handling
  signal(SIGINT, abortion_handler);

  // get network configuration
  get_config();

  // get process options
  process_options(argc, argv);

  // needed for real time
  lock_memory();
  stack_prefault();
  set_cpu_dma_latency();

  
  // set the CPU affinity 
  if (ping_tx_affinity >= 0){
    CPU_ZERO(&mask);
    CPU_SET(ping_tx_affinity, &mask);
    ping_tid = pthread_self();
    if (pthread_setaffinity_np(ping_tid, sizeof(mask), &mask) == -1)
      fprintf(stderr, "could not set CPU affinity #%d to the ping thread\n", ping_tx_affinity);
  }
  
  // init rtt data circular array 
  (void)memset(&circular_ntp, 0, sizeof(circular_ntp));

    
  memset(&sched_params, 0, sizeof(sched_params));
  sched_params.sched_priority = priority;
  sched_setscheduler(0, policy, &sched_params);

  txrx_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  
  if (txrx_socket == -1) {
    endwin();
    perror("ERROR / socket creation");
    exit(ERROR_SOCKET_CREATION);
  }

  
  //(void)memset(&dest_sockaddr_ip, 0, sizeof(dest_sockaddr_ip)); 
  //dest_addrinfo_ip.ai_family = AF_INET;
  //dest_addrinfo_ip.ai_socktype = SOCK_DGRAM;
  //if(getaddrinfo(dest_string_ip, NULL, &dest_addrinfo_ip, &dest_addrinfo_ip_result) != 0){
  //  perror("ERROR / wrong destination IP address");
  //  return ERROR_WRONG_IP_ADDRESS;
  //}
  //(void)memcpy(&dest_sockaddr_ip, dest_addrinfo_ip_result->ai_addr, sizeof(dest_sockaddr_ip));
  //dest_sockaddr_ip.sin_family = AF_INET;
  //dest_sockaddr_ip.sin_port = htons((unsigned short)dest_port);
  //char dest_sockaddr_ip_to_string[INET_ADDRSTRLEN];
  //inet_ntop(AF_INET, &(dest_sockaddr_ip.sin_addr), dest_sockaddr_ip_to_string, sizeof(dest_sockaddr_ip_to_string));
  //
  //if(connect(txrx_socket, (struct sockaddr *)&dest_sockaddr_ip, sizeof(dest_sockaddr_ip)) < 0){
  //  perror("ERROR / connection problem");
  //  if (txrx_socket > 0) close(txrx_socket);
  //  return ERROR_CONNECT_SOCKET;
  //}

  // destination IP address (local) data structure preparation
  (void)memset(&dest_sockaddr_ip, 0, sizeof(dest_sockaddr_ip));
  dest_sockaddr_ip.sin_family = AF_INET;
  //dest_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; 
  dest_sockaddr_ip.sin_port = htons((unsigned short)dest_port);

  // RX IP address conversion (from the input string)
  if (inet_aton(dest_string_ip, &dest_sockaddr_ip.sin_addr) == 0) {
    endwin();
    perror("ERROR / 11p IP string conversion failed");
    return ERROR_IP_CONVERSION;
  }

  // ping tx socket
  tx_buffer = (uint8_t *) calloc(data_size, sizeof(uint8_t));

  if (tx_buffer == NULL) {
    endwin();
    perror("ERROR / memory allocation for tx frame");
    return ERROR_BUFFER_ALLOCATION;
  }

  // create pong rx thread
  (void)pthread_create(&pong_rx_tid, NULL, pong_rx, NULL);

  // sleep for 2 seconds 
  sleep(1);
 
  // periodic ping activity
  period = period * 1000000; // to nanoseconds

  clock_gettime(CLOCK_MONOTONIC, &next);

  // initial_display();
  
  while (ping_index < max_pingpongs && !termination){

    // clear the ncurses display
    clear();
    
    (void)memset(tx_buffer, '\0', data_size);
    
    // mark the ping time
    clock_gettime(CLOCK_MONOTONIC, &ping_tx_instant);

    // message elaboration
    (void)snprintf((char*)tx_buffer, data_size,
                   "%s %d %d", "ping", ping_index, 0);
          
    // send ping frame
    int ret = sendto(txrx_socket, tx_buffer, data_size, MSG_DONTWAIT,
                     (struct sockaddr *)&dest_sockaddr_ip, sizeof(dest_sockaddr_ip));

    
    if (ret < 0 && !termination) {
      endwin();
      perror("ERROR / ping tx failed");
      if (txrx_socket > 0) close(txrx_socket);
      return ERROR_MESSAGE_SENDING;
    }

    // save ntp ping_tx  
    circular_ntp[ping_index % CIRCULAR_MAX_SIZE].ping_tx_instant.tv_sec = ping_tx_instant.tv_sec;
    circular_ntp[ping_index % CIRCULAR_MAX_SIZE].ping_tx_instant.tv_nsec = ping_tx_instant.tv_nsec;
    
    ping_index++;

    display_information();
 
    // update periodic next
    if (next.tv_nsec > (NSEC_PER_SEC - period)) {
      next.tv_nsec += period - NSEC_PER_SEC;
      next.tv_sec++;
    }
    else next.tv_nsec += period;

    // delay until periodic next
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
  }

  pthread_join(pong_rx_tid, NULL);
  
  // close opened sockets
  if (txrx_socket > 0) close(txrx_socket);

  free(tx_buffer);
  free(rx_buffer);
  
  // memory allocation unlock
  munlockall();
  
  // close the latency_target_fd (/dev/cpu_dma_latency)
  if (latency_target_fd >= 0) close(latency_target_fd);

  
  return NO_ERROR;  
}


void *pong_rx(){

  // current CPU
  cpu_set_t mask;

  // the self TID of pong_rx
  pthread_t tid;

  // the socket's listening timeout variables
  struct timeval txrx_socket_timeout;
  int txrx_socket_timeouts = 0;

  // the whole thread's timeout
  time_t timeout_start;
  time_t timeout_end;

  // used to compute ping-pongs RTTs
  struct timespec pong_rx_instant; 

  // ping count
  int pongs_count = 0;

  // 11p frames statistics
  int nb_lost_packages = 0;
 
  // if pong_rx_affinity is not specified, it takes
  // the same affinity as ping (the main() task)  
  if(pong_rx_affinity >= 0){
    CPU_ZERO(&mask);
    CPU_SET(pong_rx_affinity, &mask);
    tid = pthread_self();
    if(pthread_setaffinity_np(tid, sizeof(mask), &mask) == -1)
      printf("ERROR (pong_rx): could not set CPU affinity to #%d!\n", pong_rx_affinity);
  }

  // set receive timeout
  txrx_socket_timeout.tv_sec = 2;
  txrx_socket_timeout.tv_usec = 0;
  if (setsockopt(txrx_socket, SOL_SOCKET, SO_RCVTIMEO,
                 &txrx_socket_timeout, sizeof(txrx_socket_timeout)) < 0) {
    perror("ERROR / setting socket timeout");
    exit(ERROR_SOCKET_CREATION);
  }

  // 11p RX IP address (local) data structure preparation
  (void)memset(&src_sockaddr_ip, 0, sizeof(src_sockaddr_ip));
  src_sockaddr_ip.sin_family = AF_INET;
  //src_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; 
  src_sockaddr_ip.sin_port =  htons((unsigned short)dest_port);

  // 11p RX IP address conversion (from the input string)
  if (inet_aton(src_string_ip, &src_sockaddr_ip.sin_addr) == 0) {
    perror("ERROR / 11p IP string conversion failed");
    exit(ERROR_IP_CONVERSION);
  }

  // bind listening pong acknowledgments on the converted 11p IP address (local)
  if (bind(txrx_socket, (struct sockaddr*)&src_sockaddr_ip,
           sizeof(src_sockaddr_ip)) < 0) {
    perror("ERROR / 11p RX socket binding failed");
    if (txrx_socket > 0) close(txrx_socket);
    exit(ERROR_SOCKET_BINDING);
  }

  // init rx_buffer 
  rx_buffer = (uint8_t *) calloc(EP_ACK_SIZE, sizeof(uint8_t));
  
  if (rx_buffer == NULL) {
    perror("ERROR / memory allocation for rx frame");
    exit(ERROR_BUFFER_ALLOCATION);
  }  
  
  timeout_start = time(NULL);
  timeout_end = timeout_start + global_timeout;
  
  while (!termination && timeout_start < timeout_end) {
    
    (void)memset(&src_sockaddr_ip, 0, sizeof(src_sockaddr_ip));
    src_sockaddr_ip_length = sizeof(src_sockaddr_ip);
    
    // rx pong
    int ret = recvfrom(txrx_socket, rx_buffer, EP_ACK_SIZE, 0,
                       (struct sockaddr *)&src_sockaddr_ip, &src_sockaddr_ip_length);

    // mark the pong rx time
    clock_gettime(CLOCK_MONOTONIC, &pong_rx_instant);
    
    if  (ret < 0){
      txrx_socket_timeouts++;

      //if (rx_ret_frame_length >= 0 && 
      //    ((src_sockaddr_ip.sin_addr.s_addr != dest_sockaddr_ip.sin_addr.s_addr) || 
      //     (src_sockaddr_ip.sin_port != dest_sockaddr_ip.sin_port))) {
      //  
      //  printf("\n\n# wrong pong IP address ...\n");
      //}
      
    }
    else{
      
      if(!termination){ // to block execution in case SIGINT signal is received  
        // parse data
        char* token = NULL;
        
        for (int index = 0; index < TOKEN_NUM; index++) well_array[index] = 0;
        //token = strtok((char *)&rx_buffer[rx_buffer_headers_offset], " ");
        token = strtok((char *)rx_buffer, " ");
        
        for (int index = 0; index < TOKEN_NUM; index++) {
          if (token == NULL){
            perror("ERROR / empty frame");
            if (txrx_socket > 0) close(txrx_socket);
            pthread_exit(NULL);
          }
          else{
            well_array[index] = token;
            token = strtok(NULL, " ");
          }
        }
        
        
        
        // check if data is correct & handle it
        if (strcmp(well_array[0],"pong") == 0 && (atoi(well_array[1]) >=  0) &&
            (atol(well_array[2]) >=  0) && (atol(well_array[3]) >=  0) &&
            (atol(well_array[4]) >=  0) && (atol(well_array[5]) >=  0)) {
          
          
          pong_rx_index =  atoi(well_array[1]) % CIRCULAR_MAX_SIZE;
          
          circular_ntp[pong_rx_index].pong_rx_instant.tv_sec = pong_rx_instant.tv_sec;
          circular_ntp[pong_rx_index].pong_rx_instant.tv_nsec = pong_rx_instant.tv_nsec;
          circular_ntp[pong_rx_index].ping_rx_instant.tv_sec = atol(well_array[2]);
          circular_ntp[pong_rx_index].ping_rx_instant.tv_nsec = atol(well_array[3]);
          circular_ntp[pong_rx_index].pong_tx_instant.tv_sec = atol(well_array[4]);
          circular_ntp[pong_rx_index].pong_tx_instant.tv_nsec = atol(well_array[5]);
          
          diff_plus_rtt = calcdiff_ns(circular_ntp[pong_rx_index].pong_rx_instant,
                                      circular_ntp[pong_rx_index].ping_tx_instant);
          
          diff = calcdiff_ns(circular_ntp[pong_rx_index].pong_tx_instant,
                             circular_ntp[pong_rx_index].ping_rx_instant);
          
          rtt = diff_plus_rtt - diff;
          
          
          if(max_rtt < rtt) max_rtt = rtt;
          if(min_rtt > rtt) min_rtt = rtt; 
          
          
          sum_rtt += rtt;
          avg_rtt = sum_rtt / (pongs_count+1);
          
          // print ntp data 
          //printf("C:%d PI:%d | RTT/AL :: Min:%ld/%ld Act:%ld Avg:%ld/%ld Max:%ld/%ld | Diff :: Act:%ld\r",
          //       pongs_count+1, pong_rx_index, min_rtt, min_rtt/2, rtt, avg_rtt, avg_rtt/2, max_rtt, max_rtt/2, diff);
          //fflush(stdout);

          // print important information & RTT statistics
          //display_information();
          display_rtt_statistics(pongs_count+1,pong_rx_index);
          
          if(histogram) {
            plot_index = (int)nearbyint(rtt/10000); 
            if(plot_index < MAX_PLOT && plot_index >= 0) plot[plot_index]++;
          }

          if(pongs_count < max_pingpongs) pongs_count++;          
        }    
      } 
    }
    
    if(pongs_count >= max_pingpongs)
      termination = 1;
    
    timeout_start = time(NULL);
  }

  if (termination || timeout_start >= timeout_end){
    
    termination = 1;
      
    sleep(1);

      // clean up ncurses
    endwin();
   
    // statistics
    for (int i = 0; i < max_pingpongs; i++) {
      if ((circular_ntp[i].pong_rx_instant.tv_nsec == 0 && circular_ntp[i].pong_rx_instant.tv_sec == 0) &&
          (circular_ntp[i].ping_tx_instant.tv_nsec != 0 && circular_ntp[i].ping_tx_instant.tv_sec != 0)) {
        nb_lost_packages++;
      }
    }
    
    nb_packages = pongs_count + nb_lost_packages;

    // plots 
    if(histogram == 1) write_samples_data(plot);
    if(histogram == 2) write_cdf_data(nb_packages, plot);
    if(histogram == 3){
      write_samples_data(plot);
      write_cdf_data(nb_packages, plot);
    }
    
    printf("## packet statistics\n");
    printf("%d lost from %d packets", nb_lost_packages, nb_packages);
    printf("\n%d socket timeouts", txrx_socket_timeouts);
    if(pongs_count > 0 || nb_lost_packages > 0)
      printf("\nPDR: %.2f%%\n\n", 100 - ((double)nb_lost_packages/((double)nb_packages))*100);
    else
      printf("\nPDR: none\n\n"); 
    
    printf("## NTP clocks deviation approximation\n"); 
    printf("Min Delta (RTT): %ld\n", min_rtt);
    printf("### The shorter the delay Delta (RTT) is, the better the precision with\n"); 
    printf("### which the deviation Theta between the ping & pong clocks is known ...\n\n");
    
    theta =
      calcsum_ns(circular_ntp[min_delta_index].ping_rx_instant, circular_ntp[min_delta_index].pong_tx_instant) / 2 -
      calcsum_ns(circular_ntp[min_delta_index].ping_tx_instant, circular_ntp[min_delta_index].pong_rx_instant) / 2;
    
    printf("NTP Theta (RT monotonic clocks deviation): %ld\n", theta);

  }
  
  // exit pong_rx thread
  pthread_exit(NULL);
}


// options handler
void process_options(int argc, char *argv[]){
  int error = 0;
  
  struct sockaddr_in test_dest_sockaddr_ip;
 
  for (;;) {  
    int option_index = 0;
    int opt = getopt_long(argc, argv, "d:r:s:a:b:y:p:i:t:o:g:h?", long_options, &option_index);

    if (opt == -1) break;
    
    switch (opt) {
    case 'd':
      // destination IP
      dest_string_ip = optarg;
      if(inet_pton(AF_INET,dest_string_ip, &(test_dest_sockaddr_ip.sin_addr)) == 0)
        error = 1;
      // source IP
      src_string_ip = get_ip(); 
      break;
    case 'r':
      dest_port = (unsigned int)atoi(optarg);
      if (dest_port == 0)
	error = 1;
      break;
    case 'a':
      ping_tx_affinity = atoi(optarg);
      if (ping_tx_affinity < 0)
	error = 1;
      break;
    case 'b':
      pong_rx_affinity = atoi(optarg);
      if (pong_rx_affinity < 0)
	error = 1;
      break;
    case 's':
      frame_size = atoi(optarg);
      data_size = frame_size - (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));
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
    case 'i': 
      max_pingpongs = atoi(optarg);
      if(atoi(optarg) <= 0)
        error = 1;
      break;
    case 'g':
      if(optarg!=NULL) histogram = atoi(optarg);
      if (histogram != 1 && histogram != 2 && histogram != 3) error = 1;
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

  if (ping_tx_affinity >= MAX_CPUS){
    fprintf(stderr, "CPU #%d not found (%ld CPUs are available)\n", ping_tx_affinity, MAX_CPUS);
    error = 1;
  }
 
  if (pong_rx_affinity >= MAX_CPUS){
    fprintf(stderr, "CPU #%d not found (%ld CPUs are available)\n", pong_rx_affinity, MAX_CPUS);
    error = 1;
  }
  
  if(frame_size < ETH_ZLEN || frame_size > ETH_FRAME_LEN){
    fprintf(stderr, "Wrong packet size (values between 60 and 1514) \n");
    error = 1;
  }

  if (priority < 0 || priority > 99){
    fprintf(stderr, "Wrong RT priority %d (1 to 99)\n", priority);
    error = 1;
  }

  if (priority && policy != SCHED_FIFO && policy != SCHED_RR) {
    fprintf(stderr, "RT priorities are assignable under SCHED_FIFO and SCHED_RR\n");
    policy = SCHED_FIFO;
  }

  if ((policy == SCHED_FIFO || policy == SCHED_RR) && priority == 0) {
    printf("# RT priority is set to %d\n", DEFAULT_RT_PRIORITY);
    priority = DEFAULT_RT_PRIORITY;
  }
  
  if(period <= 0){
    fprintf(stderr, "Wrong inter-pings period (non-null natural value)\n");
    error = 1;
  }
  
  if (error) help(1); 
}

inline void display_information(){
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
  else  mvprintw(2, 0, "# no priority under SCHED_OTHER");
  mvprintw(3, 0,  "# frame size is %d", frame_size);
  mvprintw(4, 0,  "# data size is %d", data_size);
  mvprintw(5, 0,  "## ping thread launched ...");
  mvprintw(6, 0, "# TX/RX socket created ...");
  mvprintw(7, 0, "# ping %s on port %d each %dms", dest_string_ip, dest_port, period);
  mvprintw(8, 0, "# rx pong %s on port %d", dest_string_ip, dest_port);
  mvprintw(9, 0, "# C is the number of received pongs");
  mvprintw(10, 0, "# I is the ping index in NTP circular time data table");
  mvprintw(11, 0, "# RTT is Round-Trip Time");
  mvprintw(12, 0, "# RPT is the 11p receiver processing time of the DENM message");
  mvprintw(13, 0, "# AL is the average tx/rx latency = RTT/2");
  mvprintw(14, 0, "# Min is the minimal value");
  mvprintw(15, 0, "# Act is the actual value");
  mvprintw(16, 0, "# Avg is the average value");
  mvprintw(17, 0, "# Max is the maximal value");
  
}

inline void display_rtt_statistics(int count, int index){  
  attron(A_BOLD);
  mvprintw(19, 0, "C:%07d I:%06d | RTT/AL :: Act:%ld | RPT:%ld", count, index, rtt, diff);
  attron(COLOR_PAIR(2));
  mvprintw(20, 19, "| RTT/AL :: Min:%ld/%ld Avg:%ld/%ld Max:%ld/%ld",
           min_rtt, min_rtt/2, avg_rtt, avg_rtt/2, max_rtt, max_rtt/2);
  attroff(COLOR_PAIR(2));
  attroff(A_BOLD);
  
  refresh();
}

inline void display_abortion(){
  clear();
  mvprintw(0, 0,  "# user SIGINT detected");
  mvprintw(1, 0,  "# rtt_ping aborted");
  refresh();  
}

inline void set_cpu_dma_latency(void)
{
  struct stat s;
  int err;
 
  err = stat("/dev/cpu_dma_latency", &s);
  if (err == -1) {
    printf("ERROR / stat /dev/cpu_dma_latency failed\n");
    return;
  }

  latency_target_fd = open("/dev/cpu_dma_latency", O_RDWR);
  if (latency_target_fd == -1) {
    printf("ERROR / open /dev/cpu_dma_latency failed\n");
    return;
  }

  err = write(latency_target_fd, &latency_target_value, 4);
  if (err < 1) {
    printf("ERROR / write %d in /dev/cpu_dma_latency failed\n", latency_target_value);
    close(latency_target_fd);
    return;
  }
}

static void abortion_handler(int sig){
  // end all ping-pong loops
  termination = 1;
  
  display_abortion();
  sleep(1);
}

void write_samples_data(uint64_t *array_plot){  
  FILE *fd = fopen("plot/rtt_samples.dat","w");
  
  if (fd == NULL) 
    perror("ERROR / null plot file descriptor");
  else{
    for (int index = 0; index < MAX_PLOT; index++) 
      fprintf(fd,"%d\t%ld\n",index, array_plot[index]);
    
    fclose(fd);
  }
}

void write_cdf_data(int total, uint64_t *array_plot) {
  FILE *fd = fopen("plot/rtt_cdf.dat","w");
  long i=0;
  int sum=0;
  
  if (fd == NULL)
    perror("ERROR / null plot file descriptor");
  else{
    for (int index = 0; index < MAX_PLOT; index++) {
      sum += array_plot[index];       
      i=(sum*100)/total;
      fprintf(fd,"%d\t%d\n",index,(int)nearbyint(i));  
    }  
    fclose(fd);
  }
}

void help(int error){
  endwin();
  printf("# usage: sudo ./rtt_ping <options>\n"
         "  -d D    --ip_address=D          set the destination IP address #D\n"
         "  -r R    --port=R                set the port #R\n"
         "  -s S    --packet_size=S         set the packets size #S\n"
         "  -a N    --ping_tx_affinity=N    run main ping thread on processor #N\n"
         "                                    if -b is not defined, run rtt_pings threads on the same processor\n"
         "  -b N    --pong_rx_affinity=N    run ping thread on processor #N\n"
         "  -y P    --policy=P              set threads scheduling policy #P:\n" 
         "                                    SCHED_FIFO (#P is fifo, default) or SCHED_RR (#P is rr)\n"
         "  -p P    --priority=P            set threads' real-time priority #P\n"
         "  -i S    --samples=S             set the number of samples #S (rtt_ping requests)\n"
         "  -t T    --period=T              set inter-requests period to #T ms (default 10ms)\n"
         "  -o T    --timeout=T             set the global timeout of the test to #T (default 20s)\n"
         "                                    it shall be sufficiently greater than period*samples\n"
         "  -g SOC  --histogram=SOC         write samples data if #SOC = 1 / CDF data if #SOC = 2 / both of #SOC = 3\n"
         "  -h      --help                  the help\n");
  if(error) exit(EXIT_FAILURE);
  exit(EXIT_SUCCESS); 
}
