#pragma once

#include "contracts/detection.h"
#include "contracts/hand_raise_result.h"

#include <QObject>
#include <cstddef>

class HandRaiseService final : public QObject {
    Q_OBJECT

public:
    explicit HandRaiseService(QObject *parent = nullptr);

    // Called in this object's thread for each completed pose batch.
    void process(contracts::DetectionBatchPtr batch);
    void setEnabled(bool enabled);

signals:
    void resultReady(const contracts::HandRaiseResult &result);

private:
    contracts::HandRaiseResult analyze(
        const contracts::DetectionBatch &batch) const;
    void publishWhenStable(const contracts::HandRaiseResult &result);

    static constexpr float kKeypointConfidenceThreshold = 0.50F;
    static constexpr float kRaisedHandMarginRatio = 0.05F;
    static constexpr std::size_t kStableFrameCount = 3;

    bool enabled_ = false;
    contracts::HandRaiseResult candidateResult_{};
    std::size_t consecutiveFrames_ = 0;
    bool hasPublishedResult_ = false;
    contracts::HandRaiseResult publishedResult_{};
};
