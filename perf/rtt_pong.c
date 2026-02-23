#define _GNU_SOURCE

#include <signal.h>
#include <sched.h>
#include <getopt.h>
#include <pthread.h>
#include <errno.h>
#include <inttypes.h>
#include <curses.h>

#include "common.h"

// constants 
#define NSEC_PER_SEC                         1000000000
#define MAX_FRAME_SIZE                       1518
#define MIN_FRAME_SIZE                       64
#define EP_ACK_SIZE                          56
#define MAX_CPUS                             sysconf(_SC_NPROCESSORS_CONF)
#define MAX_TOKENS 3

// default values
#define DEFAULT_RT_PRIORITY                  50
#define DEFAULT_FRAME_SIZE                   100
#define DEFAULT_SRC_IP                       "192.168.0.100"
#define DEFAULT_DEST_IP                      "192.168.0.200"
#define DEFAULT_SRC_PORT                     5000
#define DEFAULT_DEST_PORT                    5000
#define DEFAULT_SOCKET_TIMEOUT               200

//  socket & timeouts
int rxtx_socket;
int rxtx_socket_timeout = DEFAULT_SOCKET_TIMEOUT; // in ms

// rx declarations
char* dest_string_ip = DEFAULT_DEST_IP; 
struct sockaddr_in dest_sockaddr_ip;
uint16_t dest_port = DEFAULT_DEST_PORT;
uint8_t *rx_buffer;

// tx declarations
char* src_string_ip = DEFAULT_SRC_IP;
struct sockaddr_in src_sockaddr_ip;
socklen_t src_sockaddr_ip_length;
uint16_t src_port = DEFAULT_SRC_PORT;
uint8_t *tx_buffer;

// well
char *well_array[MAX_TOKENS];

// frame & data sizes
int frame_size = DEFAULT_FRAME_SIZE;
int data_size = DEFAULT_FRAME_SIZE -
  (sizeof(struct udphdr) + sizeof(struct iphdr) + sizeof(struct ethhdr));


// various real-time parameters
int policy = SCHED_OTHER;
char* policy_string = "SCHED_OTHER";
int priority = 0;
int affinity = -1;

// latency reduction trick
static int latency_target_fd = -1;
static int32_t latency_target_value = 0;
static inline void set_cpu_dma_latency(void);

// user abortion 
volatile int termination = 0;

// options
static struct option long_options[] = {
  {"IP address", required_argument, NULL, 'd'},
  {"Port", required_argument, NULL, 'r'}, 
  {"Packet size", required_argument, NULL, 's'},
  {"Affinity", required_argument, NULL, 'a'},
  {"Policy", required_argument, NULL, 'y'},
  {"Priority", required_argument, NULL, 'p'},
  {"Help", no_argument, NULL, 'h'},
  {"Option errors", no_argument, NULL, '?'},
  {NULL, 0, NULL, 0}
};

// help and options
void process_options(int argc, char *argv[]);
void help(int error);

// abortion signal handler
static void abortion_handler(int sig);

// ncurses display 
static inline void display(int pi);
static inline void display_abortion();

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

  // thread ids
  pthread_t tid;

  // the instant at which the ping is received
  struct timespec ping_rx_instant;

  // the instant at which the pong is sent
  struct timespec pong_tx_instant;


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

  // socket creation
  rxtx_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (rxtx_socket == -1) {
    endwin();
    perror("ERROR / socket creation");
    return ERROR_SOCKET_CREATION;
  }

  // set socket options
  //rxtx_socket_timeout_struct.tv_sec = 0; 
  //rxtx_socket_timeout_struct.tv_usec = (suseconds_t)(rxtx_socket_timeout*1000); 
  //if (setsockopt(rxtx_socket, SOL_SOCKET, SO_RCVTIMEO,
  //               &rxtx_socket_timeout_struct, sizeof(rxtx_socket_timeout_struct)) < 0) {
  //  perror("ERROR / setting RX socket timeout");
  //  exit(ERROR_SOCKET_OPTIONS);
  //}

  int rxtx_socket_optim = 1;
  if (setsockopt(rxtx_socket, SOL_SOCKET, SO_RCVBUF,
                 &rxtx_socket_optim, sizeof(rxtx_socket_optim)) == -1) {
    endwin();
    perror("ERROR / setting RX socket options");
    if (rxtx_socket > 0) close(rxtx_socket);
    return ERROR_SOCKET_OPTIONS;
  }

  // destination IP address (local) data structure preparation
  (void)memset(&dest_sockaddr_ip, 0, sizeof(dest_sockaddr_ip));
  dest_sockaddr_ip.sin_family = AF_INET;
  dest_sockaddr_ip.sin_addr.s_addr = INADDR_ANY; 
  dest_sockaddr_ip.sin_port =  htons((unsigned short)src_port);

  // source IP address (remote) conversion (from the input string)
  //if (inet_aton(dest_string_ip, &dest_sockaddr_ip.sin_addr) == 0) {
  //  endwin();
  //  perror("ERROR / IP string conversion failed");
  //  if (rxtx_socket > 0) close(rxtx_socket);
  //  return ERROR_IP_CONVERSION;
  //}
  
  if (bind(rxtx_socket, (struct sockaddr *)&dest_sockaddr_ip,
           sizeof(dest_sockaddr_ip)) == -1) {
    endwin();
    perror("ERROR / RX socket binding failed");
    if (rxtx_socket > 0) close(rxtx_socket);
    return ERROR_SOCKET_BINDING;
  } 

  // ping RX buffer preparation
  rx_buffer = (uint8_t *)calloc(data_size, sizeof(uint8_t));
  if (rx_buffer == NULL) {
    endwin();
    perror("ERROR / Ping RX buffer memory allocation failed");
    return ERROR_BUFFER_ALLOCATION;
  }

  // pong TX buffer preparation 
  tx_buffer = (uint8_t*)calloc(EP_ACK_SIZE, sizeof(uint8_t));
  if (tx_buffer == NULL) {
    endwin();
    perror("ERROR / Pong TX buffer memory allocation failed");
    if (rxtx_socket > 0) close(rxtx_socket);
    return ERROR_BUFFER_ALLOCATION;
  }

  display(0);

  while(!termination){
    // clear the ncurses display
    clear();

    // clean the source IP address data structure
    (void)memset(&src_sockaddr_ip, 0, sizeof(src_sockaddr_ip));
    src_sockaddr_ip_length = sizeof(src_sockaddr_ip);

    // clean the input buffer after previous usage
    (void)memset(rx_buffer, '\0', data_size);


    // listen to input pings
    int ret = recvfrom(rxtx_socket, rx_buffer, data_size, 0,
                       (struct sockaddr *)&src_sockaddr_ip, &src_sockaddr_ip_length);

    // mark the current ping reception instant
    clock_gettime(CLOCK_MONOTONIC, &ping_rx_instant);

    if (ret < 0 && !termination) {
      endwin();
      perror("ERROR / Ping RX failed");
      if (rxtx_socket > 0) close(rxtx_socket);
      return ERROR_MESSAGE_RECEPTION;
    }

    

    if(!termination){
      // to block execution in case SIGINT signal is received  
           
      char* token = NULL;
      
      for (int index = 0; index < MAX_TOKENS; index++) well_array[index] = 0; 
      
      token = strtok((char*)rx_buffer, " ");
      
      for (int index = 0; index < MAX_TOKENS; index++){
        well_array[index] = token;
        token = strtok(NULL, " ");
      }

      // check if data is correct & handle it
      if (strcmp(well_array[0], "ping") == 0 && atol(well_array[1]) >= 0){
        // mark time
        clock_gettime(CLOCK_MONOTONIC, &pong_tx_instant);
        
        (void)snprintf((char*)tx_buffer, EP_ACK_SIZE,
                       "%s %d %ld %ld %ld %ld","pong", atoi(well_array[1]),
                       ping_rx_instant.tv_sec, ping_rx_instant.tv_nsec,
                       pong_tx_instant.tv_sec, pong_tx_instant.tv_nsec);

        // pong
        int ret = sendto(rxtx_socket, tx_buffer, EP_ACK_SIZE, 0,
                         (struct sockaddr *)&src_sockaddr_ip, sizeof(src_sockaddr_ip));
        
        if (ret == -1 && !termination) {
          endwin();
          perror("ERROR / Pong TX failed");
          if (rxtx_socket > 0) close(rxtx_socket);
          return ERROR_MESSAGE_SENDING;
        }

        (void)memset(tx_buffer, '\0', EP_ACK_SIZE);

        // print packet index
        display(atoi(well_array[1]));
      }
    }
  }

  // clean up ncurses
  endwin();
  return NO_ERROR;
}


void process_options(int argc, char *argv[]){
  int error = 0;

  struct sockaddr_in test_src_sockaddr_ip;
  
  for (;;) {
    int option_index = 0;   
    int opt = getopt_long(argc, argv, "d:r:s:a:y:p:h?",long_options, &option_index);
    
    if (opt == -1) break;
    
    switch (opt) {
    case 'd':
      // source IP
      src_string_ip = optarg;
      if(inet_pton(AF_INET,src_string_ip, &(test_src_sockaddr_ip.sin_addr)) == 0)
        error = 1;
      // destination IP
      dest_string_ip = get_ip();
      break;
    case 'r':
      src_port = (unsigned int)atoi(optarg);
      if (src_port == 0)
	error = 1;
      break;
    case 'a':
      affinity = atoi(optarg);
      if (affinity < 0)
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

  if(frame_size < ETH_ZLEN || frame_size > ETH_FRAME_LEN){
    fprintf(stderr, "wrong packet size (values between 60 and 1514) \n");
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


static inline void display(int pi){  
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
  else mvprintw(2, 0, "# no priority under SCHED_OTHER");
  mvprintw(3, 0,  "# frame size is %d", frame_size);
  mvprintw(4, 0,  "# data size is %d", data_size);
  mvprintw(5, 0,  "# global main loop launched ...");
  mvprintw(6, 0,  "# rx/tx socket created ...");
  mvprintw(7, 0,  "# rx socket binding to %s (port %u) done", dest_string_ip, dest_port);
  mvprintw(8, 0,  "# pings received on %s (port %u)", dest_string_ip, dest_port);
  mvprintw(9, 0,  "# pongs sent to %s (port %u)", src_string_ip, src_port); 
  mvprintw(10, 0, "\n");
  mvprintw(11, 0, "\n");
  
  attron(COLOR_PAIR(3));
  attron(A_BOLD);
  mvprintw(12, 0, "Ping index: %d", pi);
  attroff(A_BOLD);    
  attroff(COLOR_PAIR(3));
  
  refresh();
 
}

static inline void display_abortion(){
  clear();
  mvprintw(0, 0,  "# user SIGINT detected");
  mvprintw(1, 0,  "# rtt_pong aborted");
  refresh();  
}

static inline void set_cpu_dma_latency(void)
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
  termination = 1;
    
  // close opened sockets
  if (rxtx_socket > 0) close(rxtx_socket);
  
  // memory allocation unlock
  munlockall();
  
  // close the latency_target_fd (/dev/cpu_dma_latency)
  if (latency_target_fd >= 0) close(latency_target_fd);

  display_abortion();
  sleep(1);
}

void help(int error){
  endwin();
  printf("# usage: sudo ./rtt_pong <options>\n"
         "  -d D   --ip_address=D       set the source IP address #D\n"
         "  -r R   --port=R             set the port #R\n"
         "  -s S   --packet_size=S      set the packet size #S\n"
         "  -a N   --affinity=N         run on processor #N\n"
         "  -y P   --policy=P           set the scheduling policy:\n" 
         "                                SCHED_FIFO (#P is fifo, default) or SCHED_RR (#P is rr)\n"
         "  -p P   --priority=P         set threads' real-time priority\n"
         "  -h     --help               the help menu\n");
  if(error) exit(EXIT_FAILURE);
  exit(EXIT_SUCCESS);
}
