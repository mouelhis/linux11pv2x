#define SPATEM_MSG_TYPE_TIM_TRAFFIC_LIGHT  1
#define SPATEM_MSG_TYPE_TIM_STATION        2

#define SPATEM_TRAFFIC_LIGHT_STATE_RED     1
#define SPATEM_TRAFFIC_LIGHT_STATE_YELLOW  2
#define SPATEM_TRAFFIC_LIGHT_STATE_GREEN   3


// error messages
#define ERROR_SPATEM_MESSAGE_CREATION      1

// main DENM containers
typedef struct {
  uint8_t protocol_version;
  uint8_t message_id;
  uint32_t station_id;
} ITS_PDU_Header;



// Structure for a single movement state with time and speed
typedef struct {
  uint8_t event_state;
  uint16_t time_speed; 
} MovementState;

// Structure for a single intersection state
typedef struct {
  uint16_t id;
  uint8_t revision;
  uint16_t status; 
  MovementState state; 
} IntersectionState;

// Structure for the overall SPATEM message (assuming ItsPduHeader is defined elsewhere)
typedef struct {
  ITS_PDU_Header header; //6
  IntersectionState intersection; //8
} SPATEM;


SPATEM* create_spatem_message();

void display_spatem_message(const SPATEM *spatem);
