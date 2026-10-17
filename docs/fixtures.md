# Banked fixtures for the hardware-free harness

Every recording the harness replays, its calibration companion, and what each
proves. Fixtures stay outside the repo (too big, real hardware traces); this
list is the map. The harness takes fixture paths as arguments or `QLHS_*` env
and, when absent, skips with the path to re-bank named.

**Status:** none present — the 2026-10 captures were lost with the old
machine's `~/downloads`. Hardware day (ticket 05) re-banks them.

## Accelerometer capture + device calibrations (leveling)

- Capture: `QLHS_HID_BIN` — a Watchman capture in `src/tools/capture_hid.py`
  framing (mono_ns u64 LE + len u16 LE + raw report), rest-motion-rest phases
  spanning >600 s, three IMU streams (~193k samples each). Name it for what it
  is, e.g. `~/downloads/hid-rest-motion-rest.bin`.
- Calib companions: `QLHS_LH_CONFIG_DIR` — SteamVR's `lighthouse/` config
  backup: each device's `config.json` (`acc_bias`/`acc_scale` factory values on
  the leveling reference device, and at least one device without factory
  bias/scale, which must not be trusted), plus `lighthousedb.json`.
- Proves (tests/test_gravity.sh): the capture decodes sane through the live
  reader's decode path, `ReplayHidBin` reproduces it bit-for-bit through the
  same ingest seam and groups three coherent device-clock streams, and
  rest-first vs rest-last level agrees near 1 g once the factory calibration
  applies. Model truth for calibration: Windows' `gravity.json` (LHR-… offsets
  ~[0.045 0.054 0.069] sd 0.01172 — factory calibration already good, rest
  reads 1 g).

## Session recording + camera calibration (solver lock)

- Record: `~/downloads/qlhs-<date>.txt` — a Quest 3 session of F (sightings) +
  P (HMD) + S (stations) + B (worn bodies) + Q (clock round trips) lines
  (the app's pause → record).
- Calib companion: `qlhs-<date>.calib.json` — pulled live from the headset with
  `src/tools/pull_calib.py` (frozen protocol C-message). A camera calib file
  must ship with every session recording, or replay is meaningless.
- Seed companions: `state.json` + `stations.json` (the seeded reference frame).
- Proves: seeded replay locks and matches live; a cold start from an empty dir
  may not lock in a starved bright room — that is the honest caveat, not a
  failure.

Hardware day (ticket 05): bank the two captures, run `tests/test_gravity.sh`
and `tests/test_station_steadiness.sh`, and append the numbers the harness
printed as this file's ground truth.
