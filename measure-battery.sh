#!/usr/bin/env bash
# Sample the phone over one SSH connection without changing device settings.
set -euo pipefail
if (( $# < 1 || $# > 3 )); then
  printf 'Usage: %s [USER@]PHONE [INTERVAL_SECONDS] [SAMPLE_COUNT]\n' "$0" >&2
  exit 2
fi
phone=$1
interval=${2:-30}
count=${3:-60}
if [[ ! "$phone" =~ ^[[:alnum:]][[:alnum:].:@_-]*$ ||
      ! "$interval" =~ ^[1-9][0-9]{0,3}$ || ! "$count" =~ ^[1-9][0-9]{0,3}$ ]]; then
  printf 'Enter a phone hostname or address and positive sample numbers.\n' >&2
  exit 2
fi
[[ "$phone" == *@* ]] || phone="defaultuser@$phone"

ssh -T "$phone" sh -s -- "$interval" "$count" <<'PHONE'
interval=$1
remaining=$2
ticks_per_second=$(getconf CLK_TCK 2>/dev/null || true)
read_counter() {
    value=
    if [ -r "$1" ]; then
        IFS= read -r value < "$1" || true
    fi
    case "$value" in
        ''|*[!0-9-]*) ;;
        *) printf '%s' "$value" ;;
    esac
}

printf '%s\n' 'epoch,pids,start_ticks,cpu_ticks,ticks_per_second,rss_kib,battery_percent,current_ua,voltage_uv,temperature_decicelsius'
while [ "$remaining" -gt 0 ]; do
    pids=
    starts=
    ticks=0
    rss=0
    for pid in $(pidof atlasfish atlasfish-voice-player atlasfish-neural-tts 2>/dev/null | tr ' ' '\n' | sort -un); do
        # /proc/PID/stat includes a process name in parentheses before its numeric fields.
        fields=$(awk '{sub(/^.*\) /, ""); printf "%.0f %s\n", $12 + $13, $20}' "/proc/$pid/stat" 2>/dev/null) || continue
        set -- $fields
        [ "$#" -eq 2 ] || continue
        memory=$(awk '/^VmRSS:/ { print $2 }' "/proc/$pid/status" 2>/dev/null) || continue
        pids="${pids:+$pids:}$pid"
        starts="${starts:+$starts:}$2"
        ticks=$((ticks + $1))
        rss=$((rss + ${memory:-0}))
    done
    battery=
    for supply in /sys/class/power_supply/*; do
        if [ -r "$supply/type" ] && [ "$(cat "$supply/type" 2>/dev/null)" = Battery ]; then
            battery=$supply
            break
        fi
    done
    capacity= current= voltage= temperature=
    if [ -n "$battery" ]; then
        capacity=$(read_counter "$battery/capacity")
        current=$(read_counter "$battery/current_now")
        voltage=$(read_counter "$battery/voltage_now")
        temperature=$(read_counter "$battery/temp")
    fi
    printf '%s,%s,%s,%s,%s,%s,%s,%s,%s,%s\n' "$(date +%s)" "$pids" "$starts" "$ticks" "$ticks_per_second" "$rss" \
        "$capacity" "$current" "$voltage" "$temperature"
    remaining=$((remaining - 1))
    [ "$remaining" -eq 0 ] || sleep "$interval"
done
PHONE
