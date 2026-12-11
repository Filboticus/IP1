# Fire Modes and Cycling

Semiautomatic fire attempts one shot per trigger press. Automatic fire keeps one request in flight per weapon and schedules the next attempt using the server acknowledgment. Trigger and interruption identifiers help keep delayed replies from restarting an interrupted firing loop.

A weapon with cycling enabled starts a server cycle on each accepted shot. Cycling and fire cooldown run concurrently. Firing resumes when both are clear. An interrupted cycle can remain owed and restart when the weapon becomes eligible.

## Blueprint and tuning

Use `StartFire()` on input Started and `StopFire()` on Completed and Canceled. Use `NeedsCycle()`, `IsCycling()`, and `OnCycleStateChanged` to drive cycle presentation. Compare `GetCycleEndServerTime()` with synchronized server world time for a countdown.

| Property | Default |
| --- | --- |
| Fire Mode | Semiautomatic |
| Requires Cycle After Shot | Off |
| Cycle Duration | 0.60 s |
| Fire Interval | 0.30 s |

## Manual multiplayer verification

1. Hold the trigger on a semiautomatic weapon, then release and press again. Check that each press attempts one shot.
2. Test automatic fire with network emulation. Release and re-press while a reply is pending. Verify that shots follow the server cadence without piling up.
3. Enable cycling and confirm that attempts during a cycle spend no ammunition. Interrupt automatic fire with reload or downing and confirm that a delayed reply does not resume it.
