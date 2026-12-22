#pragma once

#include "contracts/detection.h"
#include "contracts/hand_raise_result.h"

#include <QObject>
#include <cstddef>

class HandRaiseService final : public QObject {
    Q_OBJECT

public:
    explicit HandRaiseService(QObject *parent = nullptr);

    // Called in the service object's thread with each completed pose batch.
    void process(contracts::DetectionBatchPtr batch);
    void reset();

signals:
    void resultReady(const contracts::HandRaiseResult &result);

private:
    contracts::HandRaiseResult analyze(
        const contracts::DetectionBatch &batch) const;
    void publishWhenStable(const contracts::HandRaiseResult &result);

    static constexpr float kKeypointConfidenceThreshold = 0.50F;
    static constexpr float kRaisedHandMarginRatio = 0.05F;
    static constexpr std::size_t kStableFrameCount = 3;

    contracts::HandRaiseResult candidateResult_{};
    std::size_t consecutiveFrames_ = 0;
    bool hasPublishedResult_ = false;
    contracts::HandRaiseResult publishedResult_{};
};
