# Linux Real-Time Testbed for Low-Latency Vehicular Connectivity

This repository contains the source code, kernel patches, raw data, and statistics scripts of the study **"Linux Real-Time Testbed for Low-Latency Vehicular Connectivity: A Comprehensive Empirical Study"** (under review).

The testbed runs IEEE 802.11p (ITS-G5) on low-cost embedded boards with a patched Linux kernel. It is used to measure how kernel preemption, scheduling policies, and interrupt priorities affect the Round-Trip Time (RTT) of V2X messages, with and without CPU stress, under radio jamming, and in outdoor V2V and V2I trials. It was also used in the **UTAC Challenge** in 2023 and 2024.

## Contents

- [Main results](#main-results)
- [Repository structure](#repository-structure)
- [Hardware and software](#hardware-and-software)
- [Kernel preparation](#kernel-preparation)
- [Compilation](#compilation)
- [Running the RTT benchmarks](#running-the-rtt-benchmarks)
- [Data and statistics](#data-and-statistics)
- [UTAC Challenge applications](#utac-challenge-applications)
- [Videos](#videos)
- [Troubleshooting](#troubleshooting)
- [Citation](#citation)
- [License](#license)

## Main results

RTTs measured with one request every 10 ms. The median and 99th percentile (P99) cover **all iterations**: unaccounted observations, lost or received after 10 ms, count as more than 10 ms.

| Experiment | Kernel | `ath9k` IRQ | Median (ms) | P99 (ms) | Within 2 ms | Within 10 ms |
|---|---|---|---|---|---|---|
| No CPU stress | Voluntary | Hard IRQ | 1.45 | 1.51 | 99.9% | 100% |
| No CPU stress | `PREEMPT_RT` | FIFO 50 | 1.51 | 1.53 | 100% | 100% |
| Extreme CPU stress | Voluntary | Hard IRQ | 2.06 | >10 | 21.2% | 96.0% |
| Extreme CPU stress | `PREEMPT_RT` | FIFO 50 | 1.91 | >10 | 66.7% | 98.3% |
| Extreme CPU stress | `PREEMPT_RT` | FIFO 99 | 1.69 | 2.19 | 98.3% | 100% |
| Outdoor V2V (platoon) | `PREEMPT_RT` | FIFO 50 | 1.34 | 1.39 | 99.84% | 100% |
| Outdoor V2I | `PREEMPT_RT` | FIFO 99 | 1.45 | >10 | 95.05% | 97.41% |

Under extreme CPU stress, `PREEMPT_RT` alone is not enough: the low P99 is obtained when the `ath9k` threaded IRQs also run at priority 99. These values describe the tested configurations and are not worst-case guarantees.

## Repository structure

```text
.
├── patches/                 Kernel, CRDA, and regulatory database patches
├── perf/
│   ├── rtt_ping.c           Sends the requests and measures the RTT
│   ├── rtt_pong.c           Replies to the requests
│   ├── setup.c              Configures the 802.11p interface
│   ├── apu1_setup.sh        Setup of the board running rtt_ping
│   ├── apu2_setup.sh        Setup of the board running rtt_pong
│   ├── rtt_ping_launch.sh
│   ├── rtt_pong_launch.sh
│   ├── benchmarks/
│   │   ├── indoor/          Tests with and without CPU stress
│   │   ├── gnuradio/        Bitrate and SDR jamming tests
│   │   ├── outdoor/         V2V and V2I trials
│   │   └── ping/            Trace of the standard ping command
│   └── stats/
│       ├── extreme/         Table 1
│       ├── regular/         Table 2
│       ├── modulation/      Table 3
│       └── v2v_v2i/         Table 4
├── utac_2023/               DENM application and RTMaps diagrams
└── utac_2024/               SPATEM application and RTMaps diagrams
```

## Hardware and software

| Component | Used in the study |
|---|---|
| Boards | Two PC Engines APU.3D4 (AMD GX-412TC, 4 cores at 1 GHz, 4 GB RAM) |
| Wireless card | Compex WLE200NX, `ath9k` driver |
| Kernel | Linux 4.9.258, voluntary preemption or `PREEMPT_RT` (rt172) |
| Jamming and monitoring | USRP B210 with GNU Radio |
| CPU stress | `hackbench` (from `rt-tests`) |

You also need `gcc`, `make`, the `ncurses` development files, `iw`, `iproute2`, and Python 3 for the statistics.

> **Warning:** the 5.9 GHz band is regulated. Check that you are allowed to transmit in your country before using these tools.

## Kernel preparation

Download and extract the sources of Linux 4.9.258, then run the following commands from the kernel source directory. Replace `/path/to/linux11pv2x` with the location of this repository.

For the fully preemptible kernel only, apply the `PREEMPT_RT` patch:

```bash
zcat /path/to/linux11pv2x/patches/patch-4.9.258-rt172.patch.gz | patch -p1
```

For both kernels, apply the IEEE 802.11p patch:

```bash
patch -p1 < /path/to/linux11pv2x/patches/linux_v4.9.258_ieee_80211p.patch
```

Select the preemption model in the kernel configuration, then compile and install the kernel as usual:

- `CONFIG_PREEMPT_VOLUNTARY` for the voluntary kernel
- `CONFIG_PREEMPT_RT_FULL` for the fully preemptible kernel

The other patches are:

- `80211p_wregdb.patch`: allows OCB mode from 5850 to 5925 MHz in the `wireless-regdb` sources
- `80211p_crda.patch`: the matching changes for the `crda` sources
- `80211p_v4.19.0-rc8.patch`: the 802.11p patch for kernel 4.19.0-rc8, not used in the study

After rebooting, check which kernel is running:

```bash
gcc -o ifpreempt patches/ifpreempt.c
./ifpreempt
```

## Compilation

Each directory has its own `Makefile`. On both boards:

```bash
git clone https://github.com/mouelhis/linux11pv2x.git
cd linux11pv2x
make -C perf all
make -C utac_2023 all
make -C utac_2024 all
```

## Running the RTT benchmarks

The setup and launch scripts need root privileges.

**1. Configure the interfaces.** On the first board (`192.168.0.100`):

```bash
cd perf
sudo ./apu1_setup.sh
```

On the second board (`192.168.0.200`):

```bash
cd perf
sudo ./apu2_setup.sh
```

The scripts join the 5890 MHz channel (10 MHz wide) in OCB mode at 24 Mb/s. They also move the `ath9k` threaded IRQs to CPU 3 with `SCHED_FIFO` priority 99. To reproduce the tests at the default priority, replace 99 with 50 in the `chrt` line. The voluntary kernel handles `ath9k` with hard IRQs, so the `taskset` and `chrt` lines do not apply to it.

**2. Start the replies** on the second board:

```bash
sudo ./rtt_pong_launch.sh
```

**3. Start the requests** on the first board. The `plot` directory receives the histograms and must exist:

```bash
mkdir -p plot
sudo ./rtt_ping_launch.sh
```

**4. Optional: add CPU stress** on both boards during the test.

Extreme stress:

```bash
sudo chrt --fifo 50 hackbench -l 1000000 -g 1
```

Regular stress:

```bash
hackbench -l 1000000
```

### Main options

| Option | Tool | Meaning |
|---|---|---|
| `-d` | ping, pong | IP address of the other board |
| `-r` | ping, pong | UDP port |
| `-s` | ping, pong | Frame size in bytes, including 42 bytes of headers |
| `-a` | ping, pong | CPU of the main thread |
| `-b` | ping | CPU of the thread that receives the replies |
| `-y` | ping, pong | Scheduling policy: `fifo`, `rr`, or `other` |
| `-p` | ping, pong | Real-time priority |
| `-i` | ping | Number of requests |
| `-t` | ping | Period between requests in ms (10 by default) |
| `-o` | ping | Maximum duration of the test in seconds, longer than period × requests |
| `-g` | ping | Output files: 1 for samples, 2 for CDF, 3 for both |

The `setup` tool sets the interface (`-i`), IP address (`-a`), frequency in MHz (`-f`), bandwidth in MHz (`-b`), bitrate (`-r`), and transmit power (`-t`):

- **Bitrate:** values are the `iw` labels for 20 MHz channels. On a 10 MHz channel, the on-air rate is halved: 24 Mb/s means 12 Mb/s on air.
- **Transmit power:** the value is in mBm, as in `iw` (100 mBm = 1 dBm), and must be a multiple of 100. Otherwise the kernel rejects it and the power is left unchanged. The WLE200NX is limited to 17 dBm.

## Data and statistics

### Histogram files

The `smp_*.dat` files are RTT histograms with 1,000 bins of 10 µs, from 0 to 10 ms. Each line contains the bin number and the number of RTTs in that bin. For example, bin 145 is 1.45 ms. RTTs of 10 ms or more are not stored. The `cdf_*.dat` files contain the corresponding cumulative percentages.

### File names

Example: `smp_rtt_fifo_pi-po_p_99_ath_p_50_s_342_i_1000_stress_fifo_p_50_pi-po.dat`

| Part | Meaning |
|---|---|
| `smp`, `cdf` | Histogram or cumulative distribution |
| `fifo_pi-po_p_99` | Ping and pong tasks under `SCHED_FIFO` at priority 99 |
| `oth_pi-po` | Ping and pong tasks under `SCHED_OTHER` |
| `pi-po-ath_p_99` | Ping, pong, and `ath9k` threaded IRQs, all at priority 99 |
| `ath_p_50` | `ath9k` threaded IRQs at priority 50 |
| `ath_int` | `ath9k` hard IRQs (voluntary kernel) |
| `s_342` | Frame size in bytes |
| `i_1000` | Number of requests |
| `nostress` | No CPU stress |
| `stress_fifo_p_50_pi-po` | Extreme stress at priority 50 on both boards |
| `stress_oth_pi-po` | Regular stress on both boards |
| `stress_…_po` | Stress on the pong board only |
| `f_5890_b_10_r_24_tx_17` | Frequency (MHz), bandwidth (MHz), bitrate (Mb/s), and transmit power (dBm) |
| `gr_tx_jam` | SDR jamming with GNU Radio |

### Reproducing the tables

The scripts only need the Python 3 standard library. Each one reads the histograms in its own directory and writes a CSV file:

```bash
python3 perf/stats/extreme/extreme_stats.py
python3 perf/stats/regular/regular_stats.py
python3 perf/stats/modulation/mod_stats.py
python3 perf/stats/v2v_v2i/v2vi_stats.py
```

| Table | Figure | Output |
|---|---|---|
| Table 1: extreme CPU stress | Figure 4 | `extreme_stats.csv` |
| Table 2: regular CPU stress | Figure 5 | `regular_stats.csv` |
| Table 3: bitrates and SDR jamming | Figure 6 | `mod_stats.csv` |
| Table 4: outdoor V2V and V2I | Figure 8 | `v2vi_stats.csv` |

The median, P99, and percentages within 2, 5, and 10 ms are computed over all iterations. The largest bin and the standard deviation cover the recorded RTTs only.

## UTAC Challenge applications

| Edition | Scenario | Message | 802.11p frame |
|---|---|---|---|
| 2023 (V2V) | A vehicle detects a pedestrian and alerts the vehicle behind it | DENM | 180 bytes |
| 2024 (V2I) | A traffic light detects a pedestrian, turns red, and informs the approaching vehicle | SPATEM | 70 bytes |

While an event is active, messages are sent every 100 ms and acknowledged by the receiver. The boards exchange data with RTMaps over Ethernet. The RTMaps diagrams are in the `rtmaps` directories.

On the receiving board, for the 2023 edition:

```bash
cd utac_2023
sudo ./apu2_setup.sh
sudo ./apu_rx_launch.sh
```

On the transmitting board:

```bash
cd utac_2023
sudo ./apu1_setup.sh
sudo ./apu_tx_launch.sh
```

For the 2024 edition, use the same commands in `utac_2024`. Adapt the IP addresses and the interface names (`enp1s0` and `wlp4s0`) in the scripts to your hardware.

## Videos

| Topic | Link |
|---|---|
| Ping-pong at 18 Mb/s | https://youtu.be/3PObOOacunM |
| Ping-pong at 36 Mb/s | https://youtu.be/Kr5XyVMe-WA |
| Ping-pong at 24 Mb/s, constellation | https://youtu.be/3EOCiN5GDeA |
| Ping-pong at 24 Mb/s, spectrum | https://youtu.be/YJve5lW4CLE |
| 24 Mb/s under SDR jamming (run of Table 3) | https://youtu.be/H4kcQzdVn0c |
| Outdoor V2V platoon | https://youtu.be/KfESxG8DeuE |
| UTAC 2023 scenario, indoor emulation | https://youtu.be/xOFPliQD7mU |
| UTAC 2024 scenario, indoor emulation | https://youtu.be/sC4yHP_-ocA |

## Troubleshooting

**The `ath9k` driver is not loaded**

```bash
lspci | grep -i wireless
sudo modprobe ath9k
dmesg | grep ath9k
```

**The interface does not join the channel**

```bash
iw dev wlp4s0 info
iw reg get
```

Check that the patched kernel is running and that the regulatory rules allow 5850 to 5925 MHz.

**The RTTs are unexpectedly high**

Check the policy and priority of the `ath9k` threaded IRQs (`PREEMPT_RT` only):

```bash
ps -eLo pid,cls,rtprio,psr,cmd | grep -i irq | grep -i ath9k
```

Then look for other processes using the CPU, and for other transmitters on the channel.

**No histogram is written**

Create the `plot` directory in `perf` before starting `rtt_ping`.

## Citation

If you use this work, please cite:

```bibtex
@unpublished{mouelhi2026linux11pv2x,
  author = {Mouelhi, Sebti and Zitouni, Rafik and Benterki, Abdelmoudjib and Mcharek, Mehdi and Judalet, Vincent and Tshibangu-Muabila, Jean and Ramdane-Cherif, Amar and Tafazolli, Rahim},
  title  = {{Linux Real-Time Testbed for Low-Latency Vehicular Connectivity: A Comprehensive Empirical Study}},
  note   = {Manuscript under review},
  year   = {2026}
}
```

## License

This project is distributed under the GNU General Public License v2.0. See [LICENSE](LICENSE).