#include <errno.h>
#include <getopt.h>

#include "common.h"

char *nic_name;
char *ip;

// options
static struct option options[] = {
  {"NIC name", required_argument, NULL, 'i'},
  {"IP address", required_argument, NULL, 'a'},
  {"help", no_argument, NULL, 'h'},
  {"options error", no_argument, NULL, '?'},
  {NULL, 0, NULL, 0}
};

void process_options(int argc, char *argv[]);
void help(int error); 


int main(int argc, char *argv[]){
  char cmd[255];
  
  process_options(argc, argv);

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
    
    int opt = getopt_long(argc, argv, "i:a:h?", options, NULL);
    
    if (opt == -1) break;
    
    switch (opt) {
    case 'i':
      nic_name = optarg;
      break;   
    case 'a':
      ip = optarg;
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
      fprintf(stderr, "# %s is not available as network interface \n \t please pick up the good Ethernet interface from: %s\n", nic_name, cmd_string);
      error = 1;
    }
    pclose(cmd);
  }
  
  if(inet_pton(AF_INET, ip, &(test_sockaddr_ip.sin_addr)) == 0){
    fprintf(stderr, "# %s is not a correct IPv4 address\n", ip);
    error = 1;
  }

  
  if (error) help(1); 

  FILE *fptr;

  fptr = fopen("eth_config","w"); 

  if (fptr == NULL) {
    fprintf(stderr, "# erroneous eth_config file\n");
    fclose(fptr);
    error = 1;
  }

  fprintf(fptr,"NIC:%s\n",nic_name);
  fprintf(fptr,"IP:%s\n",ip);
  

  fclose(fptr);
  
}

void help(int error){
  printf("# usage: sudo ./nic_eth_setup <options>\n"
         "  -i I    --nic_name=I    set the interface NIC name #I\n"
         "  -a A    --ip_address=A  set the IP address #A\n"
         "  -h      --help          the help\n");
  if(error) exit(EXIT_FAILURE);
  exit(EXIT_SUCCESS); 
}
