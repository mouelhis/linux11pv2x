#include <errno.h>
#include <getopt.h>

#include "common.h"

char *nic_name;
char *ip;
int frequency;
int bandwidth;
int txpower;
int bitrate;

// options
static struct option options[] = {
  {"NIC name", required_argument, NULL, 'i'},
  {"IP address", required_argument, NULL, 'a'}, 
  {"Frequency", required_argument, NULL, 'f'},
  {"Bandwidth", required_argument, NULL, 'b'},
  {"TX power", required_argument, NULL, 't'},
  {"Bit rate", required_argument, NULL, 'r'},
  {"Help", no_argument, NULL, 'h'},
  {"Options error", no_argument, NULL, '?'},
  {NULL, 0, NULL, 0}
};

void process_options(int argc, char *argv[]);
void help(int error); 

int main(int argc, char *argv[]){
  char cmd[255];
  
  process_options(argc, argv);

  sprintf(cmd, "/bin/bash -c 'ip link set %s down'", nic_name);
  system(cmd);

  sprintf(cmd, "/bin/bash -c 'iw dev %s set type ocb'", nic_name);
  system(cmd);

  sprintf(cmd, "/bin/bash -c 'ip link set %s up'", nic_name);
  system(cmd);

  sprintf(cmd, "/bin/bash -c 'iw dev %s ocb join %d %dMHZ'", nic_name, frequency, bandwidth);
  system(cmd);

  sprintf(cmd, "/bin/bash -c 'iw dev %s set txpower fixed %dmBm'", nic_name, txpower);
  system(cmd);

  sprintf(cmd, "/bin/bash -c 'iw dev %s set bitrates legacy-5 %d'", nic_name, bitrate);
  system(cmd);

  sprintf(cmd, "/bin/bash -c 'iw dev %s info'", nic_name);
  system(cmd);

  sprintf(cmd, "/bin/bash -c 'ip addr flush  %s'", nic_name);
  system(cmd);
  
  sprintf(cmd, "/bin/bash -c 'ip address add %s/24 dev %s'", ip, nic_name);
  system(cmd);

  return NO_ERROR; 
}

// options handler
void process_options(int argc, char *argv[]){
  int error = 0;
  
  char cmd_string[255];
  FILE *cmd;
  char cmd_output[2];

  struct sockaddr_in test_sockaddr_ip;
 
  for (;;) {  
    
    int opt = getopt_long(argc, argv, "i:a:f:b:t:r:p:h?", options, NULL);
    
    if (opt == -1) break;
    
    switch (opt) {
    case 'i':
      nic_name = optarg;
      break;   
    case 'a':
      ip = optarg;
      break;
    case 'f':
      frequency = atoi(optarg);
      if (frequency <= 0)
	error = 1;
      break;
    case 'b':
      bandwidth = atoi(optarg);
      if (bandwidth <= 0)
	error = 1;
      break;
    case 't':
      txpower = atoi(optarg);
      if (txpower <= 0)
	error = 1;
      break;
    case 'r':
      bitrate = atoi(optarg);
      if (bitrate <= 0)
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

  sprintf(cmd_string, "/bin/bash -c 'ls /sys/class/net/ | grep %s | wc -l'", nic_name);
  cmd = popen(cmd_string, "r");
  if (fgets(cmd_output, sizeof(cmd_output), cmd) != NULL){
    if (!strcmp(cmd_output,"0")){
      sprintf(cmd_string, "/bin/bash -c 'ls /sys/class/net/'");
      fprintf(stderr, "# %s is not available as network interface \n \t please pick up the good 802.11p compatible interface from: %s\n", nic_name, cmd_string);
      error = 1;
    }
    pclose(cmd);
  }
  
  if(inet_pton(AF_INET, ip, &(test_sockaddr_ip.sin_addr)) == 0){
    fprintf(stderr, "# %s is not a correct IPv4 address\n", ip);
    error = 1;
  }
  
  if (frequency != 5855 &&
      frequency != 5860 &&
      frequency != 5865 &&
      frequency != 5870 &&
      frequency != 5875 &&
      frequency != 5880 &&
      frequency != 5885 &&
      frequency != 5890 && 
      frequency != 5895 &&
      frequency != 5900 &&
      frequency != 5905 &&
      frequency != 5910 &&
      frequency != 5915 &&
      frequency != 5920 &&
      frequency != 5925){
    fprintf(stderr, "# %d is not a correct 802.11p frequency \n \t available frequencies are between 5855 and 5925 with steps of 5MHz\n", frequency);
    error = 1;
  }
  
  if (bandwidth != 5 && bandwidth != 10){
    fprintf(stderr, "# %d is not a correct 802.11p bandwidth \n \t possible bandwidths are 5 or 10\n", bandwidth);
    error = 1;
  }

  if (bitrate != 6 &&
      bitrate != 9 &&
      bitrate != 12 &&
      bitrate != 18 &&
      bitrate != 24 &&
      bitrate != 36 &&
      bitrate != 48 &&
      bitrate != 54){
    fprintf(stderr, "# %d is not a correct bitrate \n \t possible bitrates are 6, 9, 12, 18, 24, 36, 48 and 54\n", bitrate);
    error = 1;
  }
  
  if (error) help(1); 


  FILE *fptr;

  fptr = fopen("config","w");

  if (fptr == NULL) {
    fprintf(stderr, "# erroneous 11p_config file\n");
    fclose(fptr);
    error = 1;
  }

  fprintf(fptr,"NIC:%s\n",nic_name);
  fprintf(fptr,"IP:%s\n",ip);
  fprintf(fptr,"FREQUENCY:%d\n",frequency);
  fprintf(fptr,"BANDWIDTH:%d\n",bandwidth);
  fprintf(fptr,"TXPOWER:%d\n",txpower);
  fprintf(fptr,"BITRATE:%d\n",bitrate);
  

  fclose(fptr);
  
}


void help(int error){
  printf("# usage: sudo ./nic_11p_setup <options>\n"
         "  -i I    --nic_name=I    set the interface NIC name #I\n"
         "  -a A    --ip_address=A  set the IP address #A\n"
         "  -f F    --frequency=F   set the 802.11p frequency #F MHz [5855-5925] with 5 MHz steps)\n"
         "  -b B    --bandwidth=B   set the 802.11p bandwidth (#B=10 or #B=5) MHz\n"
         "  -r R    --bitrate=R     set the 802.11p bitrate (#R in {6, 9, 12, 18, 24, 36, 48, 54} Mbps\n"
         "  -t T    --txpower=T     set the 802.11p TX power (max #T = 17) dmBm\n"
         "  -h      --help          the help\n");
  if(error) exit(EXIT_FAILURE);
  exit(EXIT_SUCCESS); 
}
