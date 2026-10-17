# Station steadiness over lighthousedb.json re-reads

Upstream's driver averages SteamVR's repeated measurements of station
placement and detects moved stations (`Relations::Average`); its XR app instead
reads station poses once from SteamVR's `lighthousedb.json`, so steadiness is
missing there. We re-read the file periodically while SteamVR runs — SteamVR
keeps re-averaging it — and apply our steadiness layer to successive readings:
absorb one outlier, treat a repeated outlier as a moved station and rebuild,
persist the averaged frame as `stations.json`. Chose this over deriving
station poses from raw sightings (new solver math, research project) and over
sampling runtime-published station devices (Monado's `steamvr_lh` doesn't make
base stations devices; that path was only ever proven against scripted poses).

## Considered Options

- Self-derived station poses from sightings: the only SteamVR-independent
  source, but new math in the solver for a parity feature.
- Runtime station devices via `XR_MNDX_xdev_space`: unproven live; the
  retired daemon stack's `PoseSampler` fed stations this way from simulation
  only.
