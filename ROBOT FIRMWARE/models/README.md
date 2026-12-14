# Models

Hardware-independent data types used by the robot firmware.

- `pose.h`: `Pose` and `ServoPosition`; contains no LCD, PCA9685, or NVS code.

Models validate their own invariants and do not perform hardware I/O.
