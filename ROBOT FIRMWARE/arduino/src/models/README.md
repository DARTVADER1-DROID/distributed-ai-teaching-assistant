# Models

Hardware-independent robot data and domain validation.

- `pose.h`: `Pose` and `ServoPosition`; contains no display, PCA9685, or NVS code.
- `pose_validator.h`: defines the `IPoseValidator` contract and `DefaultPoseValidator` implementation for pose and collection constraints. `PoseLimits::MAX_POSES` is the shared collection capacity.

Models validate their own data and do not perform hardware I/O. The validation contract lets services use domain rules without depending on a persistence or serialization component.
