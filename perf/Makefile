CC = gcc -fcommon
LIBS = -lm -lncurses -lrt -lpthread
FLAGS = -O3 -march=native -mtune=native -Wall 
RM = rm -rf
DBG = 
PROFILE =


all: library setup rtt_ping rtt_pong

library: common.c
	$(CC) $(DBG) -c $(FLAGS) $(PROFILE) common.c

setup: setup.c
	$(CC) $(DBG) -o setup setup.c common.o $(LIBS)

rtt_ping: rtt_ping.c
	$(CC) $(DBG) -c $(FLAGS) $(PROFILE) rtt_ping.c $(LIBS)
	$(CC) $(DBG) $(FLAGS) $(PROFILE) -o rtt_ping rtt_ping.o common.o $(LIBS)

rtt_pong: rtt_pong.c
	$(CC) $(DBG) -c $(FLAGS) $(PROFILE) rtt_pong.c $(LIBS)
	$(CC) $(DBG) $(FLAGS) $(PROFILE) -o rtt_pong rtt_pong.o common.o $(LIBS)

clean:
	$(RM) *.o *~ \#*\# rtt_ping rtt_pong setup

# 
