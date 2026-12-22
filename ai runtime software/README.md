# Teaching Assistant Desktop Runtime

Qt 6 Widgets application with camera capture and YOLOv8 ONNX inference.

## Requirements

- CMake 3.21+
- C++17 compiler (MSVC, GCC, or Clang)
- Qt 6.2+ modules: Widgets and Multimedia
- OpenCV 4.x with core, imgproc, and dnn modules
- YOLOv8 detection model exported to ONNX

## Build

    cmake -S . -B build
    cmake --build build --config Release

For non-standard installations, provide Qt6_DIR and/or OpenCV_DIR during CMake configuration.

## Run

Launch the application, turn the camera on, select a YOLOv8 ONNX model, then press Start YOLOv8. Starting YOLOv8 also requests camera startup.

Export a compatible model with Ultralytics:

    yolo export model=yolov8n.pt format=onnx imgsz=640

The initial adapter targets standard YOLOv8 detection outputs [1,84,8400] or [1,8400,84] for the COCO 80-class model at 640 input. It uses OpenCV DNN CPU inference, RGB input, 1/255 scaling, 640x640 letterboxing, confidence threshold 0.25, and class-wise NMS threshold 0.45.

Not supported yet: segmentation, pose, OBB, end-to-end/NMS-exported outputs, or custom output layouts. The ONNX model is not bundled.

## Architecture

- contracts/VideoFrame: owned RGB24 pixels, dimensions, stride, sequence, and monotonic timestamp. No Qt Multimedia or OpenCV types.
- contracts/DetectionBatch: frame identity/dimensions and structured class IDs, labels, confidence scores, and source-frame pixel bounding boxes.
- CameraService: Qt Multimedia capture; publishes the framework-independent frame and preview image.
- YoloService: loads ONNX and performs preprocessing, inference, and postprocessing on its own worker thread. A one-slot latest-frame queue prevents inference backlog. It publishes structured detection batches for backend consumers and a human-readable summary for the current UI.
- ApplicationCoordinator: connects camera frames to YOLO and coordinates startup/shutdown.
- CameraPanel and MainWindow: presentation and user interaction only.

Frames and detection batches are immutable shared_ptr values so consumers can share data without copying large buffers. Future model services should own their own bounded input policy.

## Limitations

- OpenCV DNN CPU backend only.
- First available camera is selected; device selection/resolution controls are not implemented.
- YOLO can load before camera startup completes; it waits for incoming frames.
- Stopping YOLO currently stops the camera. Multiple future camera consumers will require shared camera-demand coordination.
- Results are summarized in the status label; drawing bounding boxes is not yet implemented.
- Build and runtime validation must be performed against the target machine's Qt/OpenCV installation.
