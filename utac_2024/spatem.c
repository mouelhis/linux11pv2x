#include "common.h"
#include "spatem.h"

SPATEM* create_spatem_message() {
  
  SPATEM* spatem = (SPATEM*)malloc(sizeof(SPATEM));
  if (spatem == NULL) {
    perror("Failed to allocate memory for SPATEM");
    return NULL;
  }
  
  memset(spatem, 0, sizeof(SPATEM)); 
  
  return spatem;
}
