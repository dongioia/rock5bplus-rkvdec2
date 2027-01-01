#!/bin/bash
# Performance profile for the ROCK 5B+. Started by rock5b-performance.service when the
# kernel command line has rock5b.profile=performance.
set -euo pipefail
cpu=/sys/devices/system/cpu
gpu=/sys/class/devfreq/fb000000.gpu

# CPU: highest operating point all the time. Short jobs take half the time they take with schedutil.
for p in "$cpu"/cpufreq/policy{0,4,6}; do
    echo performance > "$p/scaling_governor"
    [[ $(<"$p/scaling_governor") == performance ]]
done

# Keep the cores out of the deep sleep state: a wake-up then takes about 55 us instead of 165.
for s in "$cpu"/cpu[0-7]/cpuidle/state1; do
    [[ $(<"$s/name") == cpu-sleep ]] && echo 1 > "$s/disable"
done

# GPU: panthor only changes the clock while the device is active, so keep it active first.
for ((i=0; i<50; i++)); do [[ -e $gpu/governor ]] && break; sleep .2; done
echo on > "$gpu/device/power/control"
for ((i=0; i<20; i++)); do [[ $(<"$gpu/device/power/runtime_status") == active ]] && break; sleep .1; done
echo performance > "$gpu/governor"
# Firmware with TF-A 2.15 reports the measured clock (about 1060 MHz for 1000), older firmware the nominal one.
at_max() { (( $(<"$gpu/cur_freq") >= $(<"$gpu/max_freq") / 100 * 95 )); }
for ((i=0; i<20; i++)); do at_max && break; sleep .1; done
at_max
