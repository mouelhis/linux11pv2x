#include "common.h"
#include "denm.h"

DENM* create_denm_message() {
  
  DENM* denm = (DENM*)malloc(sizeof(DENM));
  if (denm == NULL) {
    perror("Failed to allocate memory for DENM");
    return NULL;
  }
  
  memset(denm, 0, sizeof(DENM)); 
  
  return denm;
}

