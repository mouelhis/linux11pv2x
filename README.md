# Linux Real-Time Testbed for Low-Latency Vehicular Connectivity

This repository contains the experimental framework and network orchestration tools developed for the study **"Linux Real-Time Testbed for Low-Latency Vehicular Connectivity: A Comprehensive Empirical Study."** Originally designed and validated for the **UTAC Challenge (2023 & 2024 versions)**, these tools enable the deployment of a deterministic V2X stack on embedded hardware, bridging the gap between wireless protocol efficiency and operating system scheduling.

## Overview

Achieving the sub-100 ms latency required for safety-critical CAV (Connected and Autonomous Vehicle) applications requires more than just a wireless link; it requires a real-time software execution platform. This project provides the necessary components to transform a general-purpose embedded system into a high-performance V2X node.

### Core Capabilities

* **Real-Time Kernel Orchestration:** Tools to configure and validate the `PREEMPT_RT` patchset, enabling deterministic task execution and threaded IRQ prioritization.
* **802.11p Stack Optimization:** Scripts for configuring `ath9k` drivers in OCB mode at 5.9 GHz, bypassing standard Wi-Fi constraints for direct V2V/V2I communication.
* **Deterministic Benchmarking:** Integrated RTT (Round-Trip Time) testing applications designed to measure latency and jitter under extreme CPU stress and RF interference.
* **UTAC-Specific Deployments:** Version-controlled configurations tailored for Advanced Processing Units (APUs) used in the 2023 and 2024 autonomous driving challenges.

Unlike standard networking setups, this framework allows the evaluation of the interaction between **kernel preemption models** (Voluntary vs. Fully Preemptible) and **scheduling policies** (`SCHED_OTHER` vs. `SCHED_FIFO`). By using these tools, you can ensure that critical V2X message processing preempts non-essential system activity, delivering safety-grade reliability in vehicular environments.

## Repository Structure

The project is organized into three primary modules to support both research and competition-grade deployment:

1. **Performance Testing Suite:** Applications for conducting comprehensive empirical studies, including `SCHED_FIFO` priority testing and latency distribution analysis.
2. **UTAC 2023/2024 Toolsets:** Specific setup scripts for APU hardware, including network interface configuration and automated application launching.
3. **Kernel & Driver Patches:** Essential modifications for the Linux kernel and regulatory databases to enable IEEE 802.11p at 5.9 GHz with real-time preemption.

```
│
├── patches/
│   ├── 80211p_crda.patch
│   ├── 80211p_v4.19.0-rc8.patch 
│   ├── 80211p_wregdb.patch
│   ├── linux_v4.9.258_ieee_80211p.patch
│   └── patch-4.9.258-rt172.patch.gz
├── perf/
│   ├── apu1_setup.sh
│   ├── apu2_setup.sh
│   ├── common.c
│   ├── common.h
│   ├── rtt_ping_launch.sh
│   ├── rtt_ping.c
│   ├── rtt_pong_launch.sh
│   ├── rtt_pong.c
│   └── setup.c
├── utac_2023/
│   ├── apu_rx_launch.sh
│   ├── apu_rx.c
│   ├── apu_tx_launch.sh
│   ├── apu_tx.c
│   ├── apu1_setup.sh
│   ├── apu2_setup.sh
│   ├── common.c
│   ├── common.h
│   ├── denm.c
│   ├── denm.h
│   ├── nic_11p_setup.c
│   └── nic_eth_setup.c
└── utac_2024/
    ├── apu_rx_launch.sh
    ├── apu_rx.c
    ├── apu_tx_launch.sh
    ├── apu_tx.c
    ├── apu1_setup.sh
    ├── apu2_setup.sh
    ├── common.c
    ├── common.h
    ├── nic_11p_setup.c
    ├── nic_eth_setup.c
    ├── spatem.c
    └── spatem.h
```

### Key Files:
- `patches/`: Includes the kernel and regulatory modifications necessary to enable IEEE 802.11p (OCB mode) in the 5.9 GHz band. This directory features the `PREEMPT_RT` patchset for real-time determinism, alongside specific fixes for `crda` and `wireless-regdb` to bypass standard Wi-Fi restrictions and allow dedicated vehicular communication.
- `perf/`: Contains performance testing tools and scripts.
- `utac_2023/`: Contains UTAC 2023 specific tools and scripts.
- `utac_2024/`: Contains UTAC 2024 specific tools and scripts.
- `*_setup.sh`: Network interface and driver setup scripts.
- `*_launch.sh`: Application launch scripts.
- `*.c` and `*.h`: Source code files for various components.

## Usage Instructions

### Installation

Prerequisites:
- Linux operating system
- ath9k wireless driver
- gcc compiler

To install the project, clone the repository and compile the source files:

```bash
git clone <repository_url>
cd <repository_name>
make all
```

### Network Setup

1. For APU1 setup (UTAC 2023):

```bash
cd utac_2023
./apu1_setup.sh
```

2. For APU2 setup (UTAC 2023):

```bash
cd utac_2023
./apu2_setup.sh
```

These scripts configure the network interfaces and optimize the ath9k wireless driver performance.

### Running performance tests

To run RTT ping:

```bash
cd perf
./rtt_ping_launch.sh
```

To run RTT pong:

```bash
cd perf
./rtt_pong_launch.sh
```

### UTAC 2023 Application Launch

To launch the RX application:

```bash
cd utac_2023
./apu_rx_launch.sh
```

To launch the TX application:

```bash
cd utac_2023
./apu_tx_launch.sh
```

### UTAC 2024 Application Launch

To launch the RX application:

```bash
cd utac_2024
./apu_rx_launch.sh
```

To launch the TX application:

```bash
cd utac_2024
./apu_tx_launch.sh
```

### Configuration Options

The launch scripts contain various configuration options that can be modified:

- IP addresses
- Port numbers
- Frequencies
- Bandwidths
- Transmit/Receive power levels
- Scheduling policies and priorities

Refer to the individual script files for detailed configuration options.

### Troubleshooting

1. If the ath9k driver is not loading properly:
   - Check if the module is blacklisted: `cat /etc/modprobe.d/blacklist.conf`
   - Try manually loading the module: `sudo modprobe ath9k`
   - Check kernel logs for errors: `dmesg | grep ath9k`

2. If network interfaces are not appearing:
   - Verify hardware detection: `lspci | grep -i wireless`
   - Check if the interface is down: `ip link show`
   - Bring the interface up: `sudo ip link set wlp4s0 up`

3. For performance issues:
   - Ensure the ath9k process is set to the correct CPU core and priority
   - Check for interference on the chosen frequency
   - Monitor system resources: `top`, `htop`, or `iotop`

## Data Flow

The data flow in this system involves the following steps:

1. Network Interface Setup: The setup scripts configure the Ethernet (enp1s0) and 802.11p wireless (wlp4s0) interfaces with specific IP addresses and parameters.

2. Driver Optimization: The ath9k wireless driver is optimized by setting CPU affinity and real-time priority.

3. Application Launch: The TX application sends data packets, while the RX application receives them.

4. Performance Measurement: RTT tests measure the round-trip time of packets between nodes.

```
[APU1] ---(Ethernet/802.11p)---> [APU2]
   ^                               |
   |                               |
   +-------(RTT measurement)-------+
```

Note: The exact data flow may vary depending on the specific UTAC version (2023 or 2024) and the application being used (TX or RX).
