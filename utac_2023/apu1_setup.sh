#!/bin/bash

#modprobe -r ath9k
#modprobe ath9k nohwcrypt=0 blink=0 btcoex_enable=0 bt_ant_diversity=0
pid_ath9k=`ps -eLo pid,cls,rtprio,pri,cmd | grep -i "irq" | grep -i ath9k | sed -e 's/ \+/:/g' | cut -d: -f2`
taskset -p 8 $pid_ath9k
chrt --fifo -p 99 $pid_ath9k

./nic_eth_setup -i enp1s0 -a 193.169.50.200
./nic_11p_setup -i wlp4s0 -a 192.168.0.100 -f 5890 -b 10 -t 30 -r 24
