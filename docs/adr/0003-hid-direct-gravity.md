# HID-direct gravity levelling

No Monado `xrt_device` exports lighthouse IMU (`vive_controller.c` consumes it
in `m_imu_3dof_update`, `survive` is pose-only), and `steamvr_lh` bakes
stations into poses. So leveling reads Watchman dongles over `hidraw`
(`0x23/0x24` + `lighthouse/<serial>/config.json`, same Kalman as the driver's
`gravity.cpp`) driver-independently, ported into `questlhsync-xr`, instead of
patching `vive`/`survive` or relying on headset gravity alone. Carried over
from the retired daemon stack; unchanged by the upstream base.
