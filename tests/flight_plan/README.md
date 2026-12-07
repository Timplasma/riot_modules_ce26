# Flight plan host tests

These tests compile the real `apps/basic_mission/flight_plan.c` with a
single-threaded mutex stub and simulated sensor samples. They do not access the
board, I2C bus, GNSS receiver, or PEPS.

Run them from this directory:

```sh
make test
```

The scenarios cover the nominal flow, sensor failures and recovery, takeoff
thresholds, passivation timing, landing detection, and millisecond clock
wraparound. `test_all_phases` checks that the `PASSIVATION_SEQUENCE` phase is
actually entered. It is expected to expose the current implementation gap:
the state machine currently transitions directly from `ASCENT` to `DESCENT`.
The tests do not alter or stub the flight-plan logic itself.
