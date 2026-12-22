#pragma once
#include <QMetaType>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace contracts {
struct BoundingBox final {
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;
};
struct Detection final {
    int classId = -1;
    std::string className;
    float confidence = 0.0F;
    BoundingBox bounds; // Pixel coordinates relative to the source frame.
};
struct DetectionBatch final {
    std::uint64_t frameSequence = 0;
    std::uint64_t timestampNs = 0;
    std::uint32_t frameWidth = 0;
    std::uint32_t frameHeight = 0;
    std::vector<Detection> detections;
};
using DetectionBatchPtr = std::shared_ptr<const DetectionBatch>;
}
Q_DECLARE_METATYPE(contracts::DetectionBatchPtr)
