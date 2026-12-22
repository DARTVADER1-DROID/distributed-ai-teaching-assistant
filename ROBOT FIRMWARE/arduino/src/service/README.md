# Services

Application-level operations over robot models.

- `pose_service.h`: owns the in-memory pose collection and its CRUD operations. It receives an `IPoseValidator` reference through its constructor and does not depend on storage, serialization, LCD, or servo drivers.

The injected validator is non-owning. Its object must outlive the `PoseService` instance.

The Arduino application wires the default implementation in dependency order:

```cpp
DefaultPoseValidator poseValidator;
PoseService poseService(poseValidator);
```

Persistence is handled separately by `storage/pose_storage.h`. Hardware effects are performed by the application using data returned from the service.
