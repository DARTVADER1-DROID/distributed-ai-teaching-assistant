#include "hand_raise/hand_raise_service.h"

#include <cmath>

namespace {
constexpr std::size_t kLeftShoulder = 5;
constexpr std::size_t kRightShoulder = 6;
constexpr std::size_t kLeftWrist = 9;
constexpr std::size_t kRightWrist = 10;

bool isReliable(const contracts::Keypoint &point, float threshold) {
    return std::isfinite(point.x) &&
           std::isfinite(point.y) &&
           std::isfinite(point.confidence) &&
           point.confidence >= threshold;
}

bool isRaised(const contracts::Keypoint &wrist,
              const contracts::Keypoint &shoulder,
              float margin) {
    return wrist.y + margin < shoulder.y;
}

bool sameResult(const contracts::HandRaiseResult &left,
                const contracts::HandRaiseResult &right) {
    return left.status == right.status && left.handSide == right.handSide;
}
} // namespace

HandRaiseService::HandRaiseService(QObject *parent)
    : QObject(parent) {
}

void HandRaiseService::process(contracts::DetectionBatchPtr batch) {
    if (!enabled_ || !batch) {
        return;
    }

    publishWhenStable(analyze(*batch));
}

void HandRaiseService::setEnabled(bool enabled) {
    enabled_ = enabled;
    candidateResult_ = {};
    consecutiveFrames_ = 0;
    hasPublishedResult_ = false;
    publishedResult_ = {};
}

contracts::HandRaiseResult HandRaiseService::analyze(
    const contracts::DetectionBatch &batch) const {
    contracts::HandRaiseResult result;
    result.frameSequence = batch.frameSequence;

    if (batch.detections.empty()) {
        result.status = contracts::HandRaiseStatus::NoPerson;
        return result;
    }

    if (batch.detections.size() > 1) {
        result.status = contracts::HandRaiseStatus::MultiplePeople;
        return result;
    }

    const auto &keypoints = batch.detections.front().keypoints;
    if (keypoints.size() <= kRightWrist || batch.frameHeight == 0) {
        result.status = contracts::HandRaiseStatus::KeypointsUnavailable;
        return result;
    }

    const auto &leftShoulder = keypoints[kLeftShoulder];
    const auto &rightShoulder = keypoints[kRightShoulder];
    const auto &leftWrist = keypoints[kLeftWrist];
    const auto &rightWrist = keypoints[kRightWrist];

    // Both arm pairs must be reliable so a second raised hand is not missed
    // when one side is occluded or poorly detected.
    if (!isReliable(leftShoulder, kKeypointConfidenceThreshold) ||
        !isReliable(rightShoulder, kKeypointConfidenceThreshold) ||
        !isReliable(leftWrist, kKeypointConfidenceThreshold) ||
        !isReliable(rightWrist, kKeypointConfidenceThreshold)) {
        result.status = contracts::HandRaiseStatus::KeypointsUnavailable;
        return result;
    }

    const float margin = static_cast<float>(batch.frameHeight) *
                         kRaisedHandMarginRatio;
    const bool leftRaised = isRaised(leftWrist, leftShoulder, margin);
    const bool rightRaised = isRaised(rightWrist, rightShoulder, margin);

    if (leftRaised && rightRaised) {
        result.status = contracts::HandRaiseStatus::MultipleHandsRaised;
        result.handSide = contracts::HandSide::Both;
    } else if (leftRaised) {
        result.status = contracts::HandRaiseStatus::HandRaised;
        result.handSide = contracts::HandSide::Left;
    } else if (rightRaised) {
        result.status = contracts::HandRaiseStatus::HandRaised;
        result.handSide = contracts::HandSide::Right;
    } else {
        result.status = contracts::HandRaiseStatus::NoHandRaised;
    }

    return result;
}

void HandRaiseService::publishWhenStable(
    const contracts::HandRaiseResult &result) {
    if (consecutiveFrames_ == 0 || !sameResult(candidateResult_, result)) {
        candidateResult_ = result;
        consecutiveFrames_ = 1;
    } else {
        candidateResult_.frameSequence = result.frameSequence;
        ++consecutiveFrames_;
    }

    if (consecutiveFrames_ < kStableFrameCount) {
        return;
    }

    if (!hasPublishedResult_ || !sameResult(publishedResult_, candidateResult_)) {
        publishedResult_ = candidateResult_;
        hasPublishedResult_ = true;
        emit resultReady(publishedResult_);
    }
}
