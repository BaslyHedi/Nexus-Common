/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drive/tests/messages_tests.cpp
 * @brief     The messages that drive, against payloads worked out by hand from docs/can-matrix.md.
 */

#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <vector>

#include "nexus/drive/messages.hpp"

using namespace nexus::drive;
using Vector = std::vector<std::uint8_t>;

namespace {

template <class Message>
Vector bytesOf(const Message& message)
{
    const auto out = serialize(message);
    return Vector(out.data(), out.data() + out.size());
}

nexus::cyphal::Bytes view(const Vector& data) { return nexus::cyphal::Bytes{data.data(), data.size()}; }

constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
constexpr float infinite = std::numeric_limits<float>::infinity();

}  /* namespace */

TEST_CASE("motion request")
{
    /* 0.5 m/s = 500 = 01F4, a radius of 0.5 m to the right = -2 per m = -2000 = F830 */
    const Vector payload{0xF4, 0x01, 0x30, 0xF8};
    CHECK(bytesOf(MotionRequest{0.5F, -2.0F}) == payload);
    const MotionRequest read = deserializeMotionRequest(view(payload));
    CHECK(read.speedMps == doctest::Approx(0.5));
    CHECK(read.curvaturePerM == doctest::Approx(-2.0));

    CHECK(bytesOf(MotionRequest{}) == Vector{0, 0, 0, 0});
    CHECK(bytesOf(MotionRequest{-0.0006F, 0.0004F}) == Vector{0xFF, 0xFF, 0, 0});  /* rounded to the nearest */
}

TEST_CASE("motion request: a value out of range is limited, never wrapped")
{
    CHECK(bytesOf(MotionRequest{40.0F, -40.0F}) == Vector{0xFF, 0x7F, 0x00, 0x80});
    CHECK(bytesOf(MotionRequest{infinite, -infinite}) == Vector{0xFF, 0x7F, 0x00, 0x80});
    CHECK(bytesOf(MotionRequest{notANumber, notANumber}) == Vector{0, 0, 0, 0});
}

TEST_CASE("motion request: missing bytes are zero")
{
    const MotionRequest read = deserializeMotionRequest(view(Vector{0xF4, 0x01}));
    CHECK(read.speedMps == doctest::Approx(0.5));
    CHECK(read.curvaturePerM == 0.0F);
}

TEST_CASE("each raw value survives the way to physical and back")
{
    for (int raw = -32768; raw <= 32767; ++raw) {
        const auto bits = static_cast<std::uint16_t>(raw);
        const auto low = static_cast<std::uint8_t>(bits & 0xFFU);
        const auto high = static_cast<std::uint8_t>(bits >> 8U);
        const Vector payload{low, high, low, high};
        REQUIRE(bytesOf(deserializeMotionRequest(view(payload))) == payload);
        const Vector state{low, high, low, high, static_cast<std::uint8_t>(bits & 0xFFU), 0, 0};
        REQUIRE(bytesOf(deserializeMotionState(view(state))) == state);
    }
}

TEST_CASE("motion state")
{
    MotionState state;
    state.speedMps = -0.25F;         /* -250 = FF06 */
    state.steeringAngleDeg = 36.0F;  /* 3600 = 0E10 */
    state.packVoltageV = 11.1F;      /* (11.1 - 5) / 0.05 = 122 = 7A */
    state.packVoltageValid = true;
    state.mode = Mode::manual;       /* bits 0 and 1 of byte 5 */
    state.lowPack = true;            /* bit 2 */
    state.emptyPack = true;          /* bit 3 */
    state.stopReason = StopReason::reset;  /* the low half of byte 6 */
    state.stopCounter = 15U;               /* the high half */
    const Vector payload{0x06, 0xFF, 0x10, 0x0E, 0x7A, 0x0D, 0xF6};
    CHECK(bytesOf(state) == payload);

    const MotionState read = deserializeMotionState(view(payload));
    CHECK(read.speedMps == doctest::Approx(-0.25));
    CHECK(read.steeringAngleDeg == doctest::Approx(36.0));
    CHECK(read.packVoltageV == doctest::Approx(11.1));
    CHECK(read.packVoltageValid);
    CHECK(read.mode == Mode::manual);
    CHECK(read.lowPack);
    CHECK(read.emptyPack);
    CHECK(read.stopReason == StopReason::reset);
    CHECK(read.stopCounter == 15U);

    /* The counter goes on after 15 without a change of the reason. */
    state.stopCounter = 16U;
    CHECK(bytesOf(state)[6] == 0x06U);
}

TEST_CASE("motion state: the pack voltage without a measurement, and at its limits")
{
    MotionState state;
    CHECK(bytesOf(state)[4] == 0xFFU);
    CHECK_FALSE(deserializeMotionState(view(bytesOf(state))).packVoltageValid);

    state.packVoltageValid = true;
    state.packVoltageV = notANumber;
    CHECK(bytesOf(state)[4] == 0xFFU);
    state.packVoltageV = 20.0F;  /* the highest one, not "no measurement" */
    CHECK(bytesOf(state)[4] == 0xFEU);
    state.packVoltageV = 0.0F;
    CHECK(bytesOf(state)[4] == 0x00U);
}

TEST_CASE("fault state")
{
    FaultState faults;
    faults.present = 1U << NEXUS_CAN_FAULT_WHEEL_STALLED_BIT;
    faults.stored = faults.present | (1U << NEXUS_CAN_FAULT_PACK_MEASUREMENT_BIT) | (1U << 23U);
    const Vector payload{0x02, 0, 0, 0x06, 0, 0x80};
    CHECK(bytesOf(faults) == payload);
    const FaultState read = deserializeFaultState(view(payload));
    CHECK(read.present == faults.present);
    CHECK(read.stored == faults.stored);

    /* A bit that the signal does not have reaches no other signal. */
    CHECK(bytesOf(FaultState{1U << 24U, 0U}) == Vector{0, 0, 0, 0, 0, 0});
}
