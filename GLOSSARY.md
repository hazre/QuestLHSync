# QuestLHSync

Runtime alignment of lighthouse-tracked devices to a streaming headset's own tracking, without anything mounted on the headset.

## Language

**Headset part**:
Serves base-station laser sightings seen by the tracking cameras over the LAN.
_Avoid_: headset module, lhsyncd daemon (implementation), capture reader

**Solver**:
Computes the 4-DOF (yaw + translation) lighthouse-to-headset transform from sightings plus HMD poses.
_Avoid_: calibrator, sync, estimator

**Applier**:
Applies the solver transform to lighthouse device poses each frame.
_Avoid_: driver hook, offset setter (mechanism, not role)

**Reference frame**:
The pinned lighthouse layout (`stations.json`) the solver aligns to across runs.
_Avoid_: universe, origin (overloaded), stage

**Steadiness**:
Base-station placement averaged over repeated measurements, rebuilt only when a station provably moved.
_Avoid_: smoothing, filter, chasing

**Tracking origin**:
Monado's grouping of devices by tracking technology (e.g. WiVRn HMD vs lighthouse).
_Avoid_: tracking system, space

**Sighting**:
One base-station laser flash seen as a bright spot, with camera, pixel and time.
_Avoid_: blob, dot, observation, sample

**Dashboard**:
The status page and controls (pause, record) reading the shared status.
_Avoid_: overlay (mechanism), app, UI
