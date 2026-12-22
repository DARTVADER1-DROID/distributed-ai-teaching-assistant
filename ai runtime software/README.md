# Teaching Assistant Desktop Runtime

Qt 6 Widgets application with camera capture, YOLOv8 Pose ONNX inference, and rule-based hand-raise detection.

## Requirements
- CMake 3.21+
- C++17 compiler (MSVC, GCC, or Clang)
- Qt 6.2+ modules: Widgets and Multimedia
- OpenCV 4.x with core, imgproc, and dnn modules
- YOLOv8 Pose model exported to ONNX

## Build
    cmake -S . -B build
    cmake --build build --config Release

For non-standard installations, provide Qt6_DIR and/or OpenCV_DIR during CMake configuration.

## Run
Launch the application, select a YOLOv8 Pose ONNX model, then press Start YOLOv8 Pose. Starting inference also requests camera startup.

Export the standard COCO 17-keypoint model:
    yolo export model=yolov8n-pose.pt format=onnx imgsz=640

The adapter targets raw standard YOLOv8 Pose output [1,56,N] or [1,N,56]. Each candidate contains box center-x, center-y, width, height, person confidence, then 17 COCO keypoint triples (x, y, confidence). Preprocessing uses RGB, 1/255 scaling and 640x640 letterboxing; confidence threshold is 0.25 and NMS threshold is 0.45.

Unsupported: detection-only, segmentation, OBB, end-to-end/NMS-exported outputs, custom keypoint counts and custom output layouts. Model weights are not bundled.

## Architecture
- VideoFrame: owned RGB24 pixels, dimensions, stride, sequence and monotonic timestamp; no Qt Multimedia or OpenCV types.
- DetectionBatch: frame identity/dimensions and person detections with source-frame pixel bounding boxes and 17 COCO-order keypoints.
- CameraService: captures and publishes framework-independent frames.
- YoloService: dedicated inference worker with a one-slot latest-frame queue; publishes immutable structured pose batches and a UI summary.
- HandRaiseService: consumes pose batches and applies classroom hand-raise rules. It runs in the application thread and does not create another AI worker.
- ApplicationCoordinator: connects camera, YOLO and hand-raise services and coordinates lifecycle.
- CameraPanel and MainWindow: presentation and user interaction only.

## Hand-raise rules
- Zero detected people: No person detected.
- More than one detected person: Only one person is allowed in the frame. This rule takes priority over gesture evaluation.
- Exactly one person: both wrist/shoulder pairs must have keypoint confidence >= 0.50; otherwise the result is Unable to determine hand position.
- A wrist counts as raised when it is at least 5% of the frame height above its corresponding shoulder.
- Neither hand raised: No hand raised.
- Exactly one hand raised: Left hand raised or Right hand raised.
- Both hands raised: Multiple hand raises are not allowed.
- A result must be observed in three consecutive processed pose batches before the displayed status changes. The filter applies to all statuses.

The service uses COCO keypoint indices: left/right shoulders 5/6 and left/right wrists 9/10. Keypoint confidence and the 5% vertical margin are initial fixed defaults, not calibrated values. The three-frame filter counts processed inference batches (the YOLO worker may drop camera frames by design).

## Limitations
- OpenCV DNN CPU backend only.
- First available camera is selected.
- Stopping YOLO currently stops the camera; multiple camera consumers need shared demand coordination.
- Pose skeleton overlay is not implemented.
- Build and runtime validation against the target Qt/OpenCV installation and exact ONNX model remain outstanding.
