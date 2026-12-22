#pragma once
#include <QMetaType>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>
namespace contracts {
enum class PixelFormat { RGB24 };
struct VideoFrame final {
    std::vector<std::uint8_t> data;
    std::uint32_t width = 0, height = 0, stride = 0;
    PixelFormat format = PixelFormat::RGB24;
    std::uint64_t sequence = 0, timestampNs = 0;
    [[nodiscard]] bool isValid() const noexcept {
        if (width == 0 || height == 0 || width > std::numeric_limits<std::uint32_t>::max() / 3U) return false;
        if (format != PixelFormat::RGB24 || stride < width * 3U) return false;
        const auto required = static_cast<std::uint64_t>(stride) * height;
        return required <= data.size();
    }
};
using VideoFramePtr = std::shared_ptr<const VideoFrame>;
}
Q_DECLARE_METATYPE(contracts::VideoFramePtr)
