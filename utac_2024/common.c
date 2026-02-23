#include <errno.h>
#include "common.h"

int get_eth_config(){
  
  FILE *fptr = NULL;
  fptr = fopen("eth_config", "r");
  
  int line_index = 0;

  if (fptr == NULL) {
    perror("ERROR / erroneous eth_config format");
    fclose(fptr);
    return ERROR_OPEN_FILE;
  }

  char line[255];
  char* token = NULL;

  while (!feof(fptr)) {
    fgets(line, sizeof(line), fptr);
    token = strtok(line, ":");

    if(line_index == 0) {
      token = strtok(NULL, "\n");
      eth_nic_name = (char*)malloc(sizeof(char)*strlen(token));
      strcpy(eth_nic_name, token);
    }
    
    if(line_index == 1) {
      token = strtok(NULL, "\n");
      eth_ip = (char*)malloc(sizeof(char)*strlen(token));
      strcpy(eth_ip, token);
    }

    line_index++;
  }

  fclose(fptr);

  return NO_ERROR;
  
}

char* get_eth_nic_name() {
  return eth_nic_name;
}

char* get_eth_ip() {
  return eth_ip;
}

int get_11p_config(){
  
  FILE *fptr = NULL;
  fptr = fopen("11p_config", "r");
  
  int line_index = 0;

  if (fptr == NULL) {
    perror("ERROR / erroneous 11p_config format");
    fclose(fptr);
    return ERROR_OPEN_FILE;
  }
  
  char line[255];
  char* token = NULL;
  
  while (!feof(fptr)) {
    fgets(line, sizeof(line), fptr);
    token = strtok(line, ":");
    
    if(line_index == 0) {
      token = strtok(NULL, "\n");
      ep_nic_name = (char*)malloc(sizeof(char)*strlen(token));
      strcpy(ep_nic_name, token);
    }
    
    if(line_index == 1) {
      token = strtok(NULL, "\n");
      ep_ip = (char*)malloc(sizeof(char)*strlen(token));
      strcpy(ep_ip, token);
    }
    
    if(line_index == 2) {
      token = strtok(NULL, "\n");
      ep_frequency = atoi(token);
    }
    
    if(line_index == 3) {
      token = strtok(NULL, "\n");
      ep_bandwidth = atoi(token);
    }

    if(line_index == 4) {
      token = strtok(NULL, "\n");
      ep_txpower = atoi(token);
    }

    if(line_index == 5) {
      token = strtok(NULL, "\n");
      ep_bitrate = atoi(token);
    }
    
    line_index++;
  }  
  
  fclose(fptr);

  return NO_ERROR;
}

char* get_11p_nic_name() {
  return ep_nic_name;
}

char* get_11p_ip() {
  return ep_ip;
}

int get_11p_frequency() {
  return ep_frequency;
}

int get_11p_bandwidth() {
  return ep_bandwidth;
}

int get_11p_txpower() {
  return ep_txpower;
}

int get_11p_bitrate() {
  return ep_bitrate;
}


void lock_memory (void){
  if(mlockall(MCL_CURRENT|MCL_FUTURE) == -1) {
    perror("ERROR / mlockall failed");
    exit(ERROR_MLOCKALL);
  }
}

void stack_prefault(void) {
  unsigned char dummy[MAX_SAFE_STACK];
  memset(dummy, 0, MAX_SAFE_STACK);
}
