CC = gcc -fcommon
LIBS = -lm -lncurses -lrt -lpthread
FLAGS = -O3 -march=native -mtune=native -Wall 
RM = rm -rf
DBG =
PROFILE =


all: library nic_11p_setup nic_eth_setup apu_rx apu_tx

library: common.c spatem.c
	$(CC) $(DBG) -c $(FLAGS) $(PROFILE) common.c
	$(CC) $(DBG) -c $(FLAGS) $(PROFILE) spatem.c 

nic_11p_setup: nic_11p_setup.c
	$(CC) $(DBG) -o nic_11p_setup nic_11p_setup.c common.o $(LIBS)

nic_eth_setup: nic_eth_setup.c
	$(CC) $(DBG) -o nic_eth_setup nic_eth_setup.c common.o $(LIBS)

apu_rx: apu_rx.c
	$(CC) $(DBG) -c $(FLAGS) $(PROFILE) apu_rx.c $(LIBS)
	$(CC) $(DBG) $(FLAGS) $(PROFILE) -o apu_rx apu_rx.o common.o spatem.o $(LIBS)

apu_tx: apu_tx.c
	$(CC) $(DBG) -c $(FLAGS) $(PROFILE) apu_tx.c $(LIBS)
	$(CC) $(DBG) $(FLAGS) $(PROFILE) -o apu_tx apu_tx.o common.o spatem.o $(LIBS)


clean:
	$(RM) *.o *~ \#*\# nic_11p_setup nic_eth_setup apu_rx apu_tx gmon.out

