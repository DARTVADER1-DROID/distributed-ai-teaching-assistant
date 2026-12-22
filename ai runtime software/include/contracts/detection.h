#pragma once
#include <QMetaType>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace contracts {
struct BoundingBox final { float x=0.0F; float y=0.0F; float width=0.0F; float height=0.0F; };
struct Keypoint final { float x=0.0F; float y=0.0F; float confidence=0.0F; };
struct Detection final {
 int classId=-1; std::string className; float confidence=0.0F; BoundingBox bounds;
 std::vector<Keypoint> keypoints; // COCO order: nose, eyes, ears, shoulders, elbows, wrists, hips, knees, ankles.
};
struct DetectionBatch final {
 std::uint64_t frameSequence=0; std::uint64_t timestampNs=0;
 std::uint32_t frameWidth=0; std::uint32_t frameHeight=0;
 std::vector<Detection> detections;
};
using DetectionBatchPtr=std::shared_ptr<const DetectionBatch>;
}
Q_DECLARE_METATYPE(contracts::DetectionBatchPtr)
