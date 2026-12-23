# Battery and performance testing

Compare the candidate and baseline on the same device, OS, map data, voice and
route. Keep screen brightness, radio settings, network quality, starting charge
and temperature comparable. Repeat measurements and record both performance and
navigation behaviour.

## Scenarios

| Scenario | Observe |
|---|---|
| Idle map | Responsiveness, repeated provider requests, and unnecessary updates |
| Walking | Position updates, route progress, voice timing, and power use |
| Public transport | Waiting, walking, boarding, transfers, and replacement prompts |
| Screen locked | Guidance continuity and recovery after unlock |
| Background | Timer activity and correct state after resume |
| Map or voice download | CPU, storage, temperature, progress, and cancellation |

## Read-only sampler

Run `bash measure-battery.sh PHONE_IP 30` from the source kit to sample over the
existing SSH connection every 30 seconds. The helper collects aggregate process
CPU ticks, RSS, and available battery counters without installing software or
changing phone settings.

CPU ticks are cumulative; discard intervals spanning process restarts. RSS can
count shared pages more than once. Battery fields and current sign conventions
vary by device. SSH sampling adds overhead, so use identical conditions for both
builds and include uninstrumented trials.

Record the elapsed time, starting/ending charge, temperature, navigation state and
screen state. Charge percentage alone is a coarse measure. Report measured
results rather than a promised saving, and check for stale guidance, delayed
updates or missed prompts. Run tests while stationary, as a passenger, or with
appropriate replay data.
