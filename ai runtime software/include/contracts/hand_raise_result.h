#pragma once

#include <QMetaType>
#include <cstdint>

namespace contracts {

enum class HandRaiseStatus {
    NoPerson,
    MultiplePeople,
    KeypointsUnavailable,
    NoHandRaised,
    HandRaised,
    MultipleHandsRaised
};

enum class HandSide {
    None,
    Left,
    Right,
    Both
};

struct HandRaiseResult final {
    HandRaiseStatus status = HandRaiseStatus::NoPerson;
    HandSide handSide = HandSide::None;
    std::uint64_t frameSequence = 0;
};

} // namespace contracts

Q_DECLARE_METATYPE(contracts::HandRaiseResult)
