// https://github.com/nfiniity/ros_etsi_its_msgs
                                                                         
#define MESSAGE_ID_DENM                                                  1
#define MESSAGE_ID_CAM                                                   2
#define MESSAGE_ID_CPM                                                   3
                                                                         
#define TERMINATION_CANCELLATION                                         0
#define TERMINATION_NEGATION                                             1
#define TERMINATION_UNAVAILABLE                                          255
                                                                         
#define TRANSMISSION_INTERVAL_ONE_MILLISECOND                            1
#define TRANSMISSION_INTERVAL_TEN_SECONDS                                10000
#define TRANSMISSION_INTERVAL_UNAVAILABLE                                0
                                                                         
#define VALIDITY_DURATION_DEFAULT                                        600
#define VALIDITY_DURATION_TIME_OF_DETECTION                              0
#define VALIDITY_DURATION_ONE_SECOND_AFTER_DETECTION                     1

// related to reference position
#define LATITUDE_UNAVAILABLE                                             900000001
#define LONGITUDE_UNAVAILABLE                                            1800000001
                                                                         
#define SEMI_AXIS_LENGTH_OUT_OF_RANGE                                    4094
#define SEMI_AXIS_LENGTH_UNAVAILABLE                                     4095
                                                                         
#define CONFIDENCE_1CM                                                   0
#define CONFIDENCE_2CM                                                   1
#define CONFIDENCE_5CM                                                   2
#define CONFIDENCE_10CM                                                  3
#define CONFIDENCE_20CM                                                  4
#define CONFIDENCE_50CM                                                  5
#define CONFIDENCE_1M                                                    6
#define CONFIDENCE_2M                                                    7
#define CONFIDENCE_5M                                                    8
#define CONFIDENCE_10M                                                   9
#define CONFIDENCE_20M                                                   10
#define CONFIDENCE_50M                                                   11
#define CONFIDENCE_100M                                                  12
#define CONFIDENCE_200M                                                  13
#define CONFIDENCE_OUT_OF_RANGE                                          14
#define CONFIDENCE_UNAVAILABLE                                           15
                                                                         
#define VALUE_REFERENCE_ELLIPSOID_SURFACE                                0
#define VALUE_ONE_CENTIMETER                                             1
#define VALUE_UNAVAILABLE                                                800001
                                                                         
// relevance distance                                                    
#define RELEVANCE_DISTANCE_LESS_THAN_50M                                 0
#define RELEVANCE_DISTANCE_LESS_THAN_100M                                1
#define RELEVANCE_DISTANCE_LESS_THAN_200M                                2
#define RELEVANCE_DISTANCE_LESS_THAN_500M                                3
#define RELEVANCE_DISTANCE_LESS_THAN_1000M                               4
#define RELEVANCE_DISTANCE_LESS_THAN_5KM                                 5
#define RELEVANCE_DISTANCE_LESS_THAN_10KM                                6
#define RELEVANCE_DISTANCE_OVER_10KM                                     7
#define RELEVANCE_DISTANCE_UNAVAILABLE                                   255
                                                                         
// relevance traffic direction                                           
#define RELEVANCE_TRAFFIC_DIRECTION_ALL_TRAFFIC_DIRECTIONS               0
#define RELEVANCE_TRAFFIC_DIRECTION_UPSTREAM_TRAFFIC                     1
#define RELEVANCE_TRAFFIC_DIRECTION_DOWNSTREAM_TRAFFIC                   2
#define RELEVANCE_TRAFFIC_DIRECTION_OPPOSITE_TRAFFIC                     3
#define RELEVANCE_TRAFFIC_DIRECTION_UNAVAILABLE                          255 
                                                                         
// station type                                                          
#define STATION_TYPE_UNKNOWN                                             0
#define STATION_TYPE_PEDESTRIAN                                          1
#define STATION_TYPE_CYCLIST                                             2
#define STATION_TYPE_MOPED                                               3
#define STATION_TYPE_MOTORCYCLE                                          4
#define STATION_TYPE_PASSENGER_CAR                                       5
#define STATION_TYPE_BUS                                                 6
#define STATION_TYPE_LIGHT_TRUCK                                         7
#define STATION_TYPE_HEAVY_TRUCK                                         8
#define STATION_TYPE_TRAILER                                             9
#define STATION_TYPE_SPECIAL_VEHICLE                                     10
#define STATION_TYPE_TRAM                                                11
#define STATION_TYPE_ROAD_SIDE_UNIT                                      15
                                                                         
// information quality                                                   
#define INFORMATION_QUALITY_UNAVAILABLE                                  0
#define INFORMATION_QUALITY_LOWEST                                       1
#define INFORMATION_QUALITY_HIGHEST                                      7
                                                                         
// cause code                                                            
#define CAUSE_RESERVED                                                   0
#define CAUSE_TRAFFIC_CONDITION                                          1
#define CAUSE_ACCIDENT                                                   2
#define CAUSE_ROADWORKS                                                  3
#define CAUSE_ADVERSE_WEATHER_CONDITIONS_ADHESION                        4
#define CAUSE_HAZARDOUS_LOCATION_SURFACE_CONDITION                       9
#define CAUSE_HAZARDOUS_LOCATION_OBSTACLE_ON_THE_ROAD                    10
#define CAUSE_HAZARDOUS_LOCATION_ANIMAL_ON_THE_ROAD                      11
#define CAUSE_HUMAN_PRESENCE_ON_THE_ROAD                                 12
#define CAUSE_WRONG_WAY_DRIVING                                          14
#define CAUSE_RESCUE_AND_RECOVERY_WORK_IN_PROGRESS                       15
#define CAUSE_ADVERSE_WEATHER_CONDITIONS_EXTREME_WEATHER_CONDITION       17
#define CAUSE_ADVERSE_WEATHER_CONDITIONS_VISIBILITY                      18
#define CAUSE_ADVERSE_WEATHER_CONDITIONS_PRECIPITATION                   19
#define CAUSE_SLOW_VEHICLE                                               26
#define CAUSE_DANGEROUS_END_OF_QUEUE                                     27
#define CAUSE_VEHICLE_BREAKDOWN                                          91
#define CAUSE_POST_CRASH                                                 92
#define CAUSE_HUMAN_PROBLEM                                              93
#define CAUSE_STATIONARY_VEHICLE                                         94
#define CAUSE_EMERGENCY_VEHICLE_APPROACHING                              95
#define CAUSE_HAZARDOUS_LOCATION_DANGEROUS_CURVE                         96
#define CAUSE_COLLISION_RISK                                             97
#define CAUSE_SIGNAL_VIOLATION                                           98
#define CAUSE_DANGEROUS_SITUATION                                        99
                                                                         
// "human presence on the road" cause sub-causes                         
#define SUBCAUSE_PEOPLE_ON_ROADWAY                                       0
#define SUBCAUSE_CHILDREN_ON_ROADWAY                                     1
#define SUBCAUSE_CYCLISTS_ON_ROADWAY                                     2
// list to be completed ...

// delta reference position : latitude, longitude, and altitude
#define DELTA_REFERENCE_POSITION_ONE_MICRODEGREE_NORTH                   10
#define DELTA_REFERENCE_POSITION_ONE_MICRODEGREE_SOUTH                  -10
#define DELTA_REFERENCE_POSITION_ONE_MICRODEGREE_EAST                    10
#define DELTA_REFERENCE_POSITION_ONE_MICRODEGREE_WEST                   -10
#define DELTA_REFERENCE_POSITION_ONE_CENTIMETER_UP                       1
#define DELTA_REFERENCE_POSITION_ONE_CENTIMETER_DOWN                    -1
#define DELTA_REFERENCE_POSITION_LATITUDE_UNAVAILABLE                    131072
#define DELTA_REFERENCE_POSITION_LONGITUDE_UNAVAILABLE                   131072
#define DELTA_REFERENCE_POSITION_ALTITUDE_UNAVAILABLE                    12800
                                                                  
// event delta time                                               
#define EVENT_DELTA_TIME_UNAVAILABLE                                     0
#define EVENT_DELTA_TIME_TEN_MILLISECONDS_IN_PAST                        1

// road types
#define ROAD_TYPE_URBAN_NO_STRUCTURAL_SEPARATION_TO_OPPOSITE_LANES       0
#define ROAD_TYPE_URBAN_WITH_STRUCTURAL_SEPARATION_TO_OPPOSITE_LANES     1
#define ROAD_TYPE_NON_URBAN_NO_STRUCTURAL_SEPARATION_TO_OPPOSITE_LANES   2
#define ROAD_TYPE_NON_URBAN_WITH_STRUCTURAL_SEPARATION_TO_OPPOSITE_LANES 3
#define ROAD_TYPE_UNAVAILABLE                                            255

// speed constants
#define SPEED_VALUE_STANDSTILL                                           0
#define SPEED_VALUE_ONE_CENTIMETER_PER_SECOND                            1
#define SPEED_VALUE_UNAVAILABLE                                          16383
#define SPEED_CONFIDENCE_OUT_OF_RANGE                                    126
#define SPEED_CONFIDENCE_UNAVAILABLE                                     127

// heading constants
#define HEADING_VALUE_NORTH                                              0
#define HEADING_VALUE_EAST                                               900
#define HEADING_VALUE_SOUTH                                              1800
#define HEADING_VALUE_WEST                                               2700
#define HEADING_VALUE_UNAVAILABLE                                        3601
#define HEADING_CONFIDENCE_ZERO_POINT_ONE_DEGREE                         1
#define HEADING_CONFIDENCE_ONE_DEGREE                                    10
#define HEADING_CONFIDENCE_OUT_OF_RANGE                                  126
#define HEADING_CONFIDENCE_UNAVAILABLE                                   127

// path delta time
#define UNAVAILABLE                                                      0
#define TEN_MILLISECONDS_IN_PAST                                         1

// error messages
#define ERROR_DENM_MESSAGE_CREATION                                      11


typedef struct {
  uint32_t station_id;
  uint16_t sequence_number;
} Action_ID;

typedef struct {
  uint16_t semi_major_confidence; // cm
  uint16_t semi_minor_confidence; // cm
  uint16_t semi_major_orientation; // 0.1 degree
} Position_Confidence_Ellipse;

typedef struct {
  int32_t value; // 0.01 meter
  uint8_t confidence;
} Altitude;

typedef struct {
  int64_t latitude;
  int64_t longitude; // 0.1 micro degree
  Position_Confidence_Ellipse position_confidence;
  Altitude altitude;
} Reference_Position;

typedef struct {
  uint8_t cause_code;
  uint8_t sub_cause_code;
} Cause_Code;

typedef struct {
  int32_t delta_latitude;   // 0.1 micro degree
  int32_t delta_longitude;  // 0.1 micro degree
  int16_t delta_altitude;   // centimeter
} Delta_Reference_Position;

typedef struct {
  Delta_Reference_Position event_position;
  uint16_t event_delta_time;
  uint8_t information_quality;
} Event_Point;

typedef struct {
  uint16_t value;       // 0.01 m/s
  uint8_t confidence;   // 0.01 m/s
} Speed;

typedef struct {
  uint16_t value;       // 0.1 degree
  uint8_t confidence;   
} Heading;

typedef struct {
  Delta_Reference_Position path_position;
  uint16_t path_delta_time; // 10 ms
} Path_Point;


typedef struct {
  Path_Point* points; 
} Trace;

// main DENM containers
typedef struct {
  uint8_t protocol_version;
  uint8_t message_id;
  uint32_t station_id;
} ITS_PDU_Header;

typedef struct {
  Action_ID action_id;
  uint64_t detection_time;
  uint64_t reference_time;
  bool has_termination;
  uint8_t termination;
  Reference_Position event_position;
  bool has_relevance_distance;
  uint8_t relevance_distance;
  bool has_relevance_traffic_direction;
  uint8_t relevance_traffic_direction;
  uint32_t validity_duration;
  bool has_transmission_interval;
  uint32_t transmission_interval;
  uint8_t station_type;
} Management_Container;

typedef struct {
  uint8_t information_quality;
  Cause_Code event_type;
  bool has_linked_cause;
  Cause_Code linked_cause;
  bool has_event_history;
  Event_Point* event_history; 
} Situation_Container;


typedef struct {
  bool has_road_type;
  uint8_t road_type;
  bool has_event_speed;
  Speed event_speed;
  bool has_event_position_heading;
  Heading event_position_heading;
  Trace* traces;
} Location_Container;


typedef struct {
  ITS_PDU_Header header;
  Management_Container management;
  bool has_situation; 
  Situation_Container situation; 
  bool has_location;
  Location_Container* location;
  // ALaCarteContainer ...
} DENM;

DENM* create_denm_message();

void display_denm_message(const DENM *denm);
