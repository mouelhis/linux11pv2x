#!/bin/bash

#modprobe -r ath9k
#modprobe ath9k nohwcrypt=1 blink=1 btcoex_enable=1 bt_ant_diversity=1
#modprobe -r ath9k
#modprobe ath9k nohwcrypt=0 blink=0 btcoex_enable=0 bt_ant_diversity=0
pid_ath9k=`ps -eLo pid,cls,rtprio,pri,cmd | grep -i "irq" | grep -i ath9k | sed -e 's/ \+/:/g' | cut -d: -f2`
taskset -p 8 $pid_ath9k
chrt --fifo -p 99 $pid_ath9k

./setup -i wlp4s0 -a 192.168.0.200 -f 5890 -b 10 -t 30 -r 24
