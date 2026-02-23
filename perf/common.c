#include <errno.h>
#include "common.h"

int get_config(){
  
  FILE *fptr = NULL;
  fptr = fopen("config", "r");
  
  int line_index = 0;

  if (fptr == NULL) {
    perror("ERROR / erroneous config format");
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
      nic_name = (char*)malloc(sizeof(char)*strlen(token));
      strcpy(nic_name, token);
    }
    
    if(line_index == 1) {
      token = strtok(NULL, "\n");
      ip = (char*)malloc(sizeof(char)*strlen(token));
      strcpy(ip, token);
    }
    
    if(line_index == 2) {
      token = strtok(NULL, "\n");
      frequency = atoi(token);
    }
    
    if(line_index == 3) {
      token = strtok(NULL, "\n");
      bandwidth = atoi(token);
    }

    if(line_index == 4) {
      token = strtok(NULL, "\n");
      txpower = atoi(token);
    }

    if(line_index == 5) {
      token = strtok(NULL, "\n");
      bitrate = atoi(token);
    }
    
    line_index++;
  }  
  
  fclose(fptr);

  return NO_ERROR;
}

char* get_nic_name() {
  return nic_name;
}

char* get_ip() {
  return ip;
}

int get_frequency() {
  return frequency;
}

int get_bandwidth() {
  return bandwidth;
}

int get_txpower() {
  return txpower;
}

int get_bitrate() {
  return bitrate;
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
