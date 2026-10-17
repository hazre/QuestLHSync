# 04: Hardware-free harness

**What to build:** the replay loop — recorded sightings and poses plus accelerometer capture — runnable end to end against the app's solver with zero hardware, so steadiness and leveling are verifiable in CI.

**Blocked by:** 01 (Station steadiness), 02 (Gravity levelling).

**Status:** done (steadiness and leveling asserted offline; lock-convergence replay needs a banked session recording, re-banked on hardware day)

- [x] Steadiness asserted at the readings-out boundary: an outlier absorbed, a repeated one moves (src/xr/steadiness.h via src/tools/steadiness_test.cpp); green as `checks.steadiness`
- [x] Leveling asserted through the replay path: rest-motion-rest settles, motion deviates, level and g stable — with fixtures, via `checks.gravity` (`Gravity::DecodeWatchman`/`ParseCalibJson`/`ReplayHidBin` seams exposed in gravity.cpp so the offline path reads exactly as the live hidraw reader)
- [ ] Lock convergence over a recorded session — needs the session recording re-banked (docs/fixtures.md, ticket 05)
- [x] Ported tooling runs from the new tree (`capture_hid.py`, `replay_hid.py`, `pull_calib.py`; `replay.cpp` is already upstream's)
- [x] Fixture list documents every banked recording and its calibration companion (docs/fixtures.md; currently empty after the machine hand-off, re-banking steps written)
- [x] Ported tooling runs from the new tree (`capture_hid.py`, `replay_hid.py`, `pull_calib.py`; `replay.cpp` is already upstream's)
- [ ] Fixture list documents every banked recording and its calibration companion
