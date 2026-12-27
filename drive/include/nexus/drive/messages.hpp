/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drive/include/nexus/drive/messages.hpp
 * @brief     The messages that drive: physical values on one side, the payload of the CAN matrix on the other.
 *
 * Element:   none, shared by the application and the vehicle gateway
 * Decisions: SW-03, SW-14, SW-25
 *
 * Each payload fits one frame of at most 7 bytes, so it is built in one 64-bit word whose bit 0 is
 * the lowest bit of byte 0, the numbering of the matrix.
 */

#ifndef NEXUS_DRIVE_INCLUDE_NEXUS_DRIVE_MESSAGES_HPP
#define NEXUS_DRIVE_INCLUDE_NEXUS_DRIVE_MESSAGES_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/serialization.hpp"
#include "nexus_can_matrix.h"

namespace nexus::drive {

namespace detail {

struct Signal {
    unsigned start;
    unsigned bits;
    bool isSigned;
};

struct Scale {
    float factor;
    float offset;
};

constexpr std::uint64_t mask(const Signal& signal) noexcept { return (1ULL << signal.bits) - 1ULL; }

constexpr std::int64_t lowest(const Signal& signal) noexcept
{
    return signal.isSigned ? -static_cast<std::int64_t>(1ULL << (signal.bits - 1U)) : 0;
}

constexpr std::int64_t highest(const Signal& signal) noexcept
{
    return static_cast<std::int64_t>(signal.isSigned ? (mask(signal) >> 1U) : mask(signal));
}

/* Adds a raw value to the payload. Bits that the signal does not have are dropped. */
constexpr void put(std::uint64_t& word, const Signal& signal, std::int64_t raw) noexcept
{
    word |= (static_cast<std::uint64_t>(raw) & mask(signal)) << signal.start;
}

constexpr std::int64_t get(std::uint64_t word, const Signal& signal) noexcept
{
    const std::uint64_t bits = (word >> signal.start) & mask(signal);
    std::int64_t raw = static_cast<std::int64_t>(bits);
    if (raw > highest(signal)) {
        raw -= static_cast<std::int64_t>(1ULL << signal.bits);  /* negative */
    }
    return raw;
}

/* The nearest raw value from low to high. Zero for a value that is not a number. */
constexpr std::int64_t toRaw(float value, const Scale& scale, std::int64_t low, std::int64_t high) noexcept
{
    const float exact = (value - scale.offset) / scale.factor;
    std::int64_t raw = 0;
    if (exact >= static_cast<float>(high)) {
        raw = high;
    } else if (exact <= static_cast<float>(low)) {
        raw = low;
    } else if (exact >= 0.0F) {
        raw = static_cast<std::int64_t>(exact + 0.5F);
    } else if (exact < 0.0F) {
        raw = static_cast<std::int64_t>(exact - 0.5F);
    } else {
        raw = 0;  /* not a number */
    }
    return raw;
}

constexpr float toPhysical(std::int64_t raw, const Scale& scale) noexcept
{
    return (static_cast<float>(raw) * scale.factor) + scale.offset;
}

constexpr void putScaled(std::uint64_t& word, const Signal& signal, const Scale& scale, float value) noexcept
{
    put(word, signal, toRaw(value, scale, lowest(signal), highest(signal)));
}

constexpr float getScaled(std::uint64_t word, const Signal& signal, const Scale& scale) noexcept
{
    return toPhysical(get(word, signal), scale);
}

constexpr std::uint64_t wordOf(const cyphal::Bytes& payload, std::size_t size) noexcept
{
    cyphal::Reader in(payload.data, payload.size);
    return in.integer(size);
}

/* What the matrix says of a signal. */
#define NEXUS_DRIVE_SIGNAL(name) \
    Signal{NEXUS_CAN_SIGNAL_##name##_START, NEXUS_CAN_SIGNAL_##name##_BITS, NEXUS_CAN_SIGNAL_##name##_SIGNED != 0U}
#define NEXUS_DRIVE_SCALE(name) Scale{NEXUS_CAN_SIGNAL_##name##_FACTOR, NEXUS_CAN_SIGNAL_##name##_OFFSET}

inline constexpr Signal requestSpeed = NEXUS_DRIVE_SIGNAL(MOTION_REQUEST_SPEED);
inline constexpr Scale requestSpeedScale = NEXUS_DRIVE_SCALE(MOTION_REQUEST_SPEED);
inline constexpr Signal requestCurvature = NEXUS_DRIVE_SIGNAL(MOTION_REQUEST_CURVATURE);
inline constexpr Scale requestCurvatureScale = NEXUS_DRIVE_SCALE(MOTION_REQUEST_CURVATURE);

inline constexpr Signal stateSpeed = NEXUS_DRIVE_SIGNAL(MOTION_STATE_SPEED);
inline constexpr Scale stateSpeedScale = NEXUS_DRIVE_SCALE(MOTION_STATE_SPEED);
inline constexpr Signal stateSteering = NEXUS_DRIVE_SIGNAL(MOTION_STATE_STEERING_ANGLE);
inline constexpr Scale stateSteeringScale = NEXUS_DRIVE_SCALE(MOTION_STATE_STEERING_ANGLE);
inline constexpr Signal stateVoltage = NEXUS_DRIVE_SIGNAL(MOTION_STATE_PACK_VOLTAGE);
inline constexpr Scale stateVoltageScale = NEXUS_DRIVE_SCALE(MOTION_STATE_PACK_VOLTAGE);
inline constexpr Signal stateMode = NEXUS_DRIVE_SIGNAL(MOTION_STATE_MODE);
inline constexpr Signal stateLowPack = NEXUS_DRIVE_SIGNAL(MOTION_STATE_LOW_PACK);
inline constexpr Signal stateEmptyPack = NEXUS_DRIVE_SIGNAL(MOTION_STATE_EMPTY_PACK);
inline constexpr Signal stateStopReason = NEXUS_DRIVE_SIGNAL(MOTION_STATE_STOP_REASON);
inline constexpr Signal stateStopCounter = NEXUS_DRIVE_SIGNAL(MOTION_STATE_STOP_COUNTER);

inline constexpr Signal faultPresent = NEXUS_DRIVE_SIGNAL(FAULT_STATE_PRESENT);
inline constexpr Signal faultStored = NEXUS_DRIVE_SIGNAL(FAULT_STATE_STORED);

#undef NEXUS_DRIVE_SIGNAL
#undef NEXUS_DRIVE_SCALE

/* "No measurement" is the highest raw value, so a voltage stops one below it. */
inline constexpr std::int64_t voltageInvalid = NEXUS_CAN_SIGNAL_MOTION_STATE_PACK_VOLTAGE_INVALID;
static_assert(voltageInvalid == highest(stateVoltage), "the voltage is limited below its highest raw value");

}  /* namespace detail */

inline constexpr std::size_t motionRequestSize = NEXUS_CAN_SIZE_MOTION_REQUEST;
inline constexpr std::size_t motionStateSize = NEXUS_CAN_SIZE_MOTION_STATE;
inline constexpr std::size_t faultStateSize = NEXUS_CAN_SIZE_FAULT_STATE;

struct MotionRequest {
    float speedMps = 0.0F;        /* positive is forward */
    float curvaturePerM = 0.0F;   /* one over the turning radius, positive is to the left */
};

/* A receiver may read a number that is not named here: it counts as unknown. */
enum class Mode : std::uint8_t {
    standby = NEXUS_CAN_SIGNAL_MOTION_STATE_MODE_VALUE_STANDBY,
    manual = NEXUS_CAN_SIGNAL_MOTION_STATE_MODE_VALUE_MANUAL,
    fault = NEXUS_CAN_SIGNAL_MOTION_STATE_MODE_VALUE_FAULT
};

enum class StopReason : std::uint8_t {
    none = NEXUS_CAN_SIGNAL_MOTION_STATE_STOP_REASON_VALUE_NONE,
    motionRequestTimeout = NEXUS_CAN_SIGNAL_MOTION_STATE_STOP_REASON_VALUE_MOTION_REQUEST_TIMEOUT,
    emergencyStop = NEXUS_CAN_SIGNAL_MOTION_STATE_STOP_REASON_VALUE_EMERGENCY_STOP,
    standbyRequest = NEXUS_CAN_SIGNAL_MOTION_STATE_STOP_REASON_VALUE_STANDBY_REQUEST,
    fault = NEXUS_CAN_SIGNAL_MOTION_STATE_STOP_REASON_VALUE_FAULT,
    emptyPack = NEXUS_CAN_SIGNAL_MOTION_STATE_STOP_REASON_VALUE_EMPTY_PACK,
    reset = NEXUS_CAN_SIGNAL_MOTION_STATE_STOP_REASON_VALUE_RESET
};

struct MotionState {
    float speedMps = 0.0F;          /* measured, positive is forward */
    float steeringAngleDeg = 0.0F;  /* commanded, positive is to the left */
    float packVoltageV = 0.0F;      /* only while packVoltageValid */
    bool packVoltageValid = false;
    Mode mode = Mode::standby;
    bool lowPack = false;
    bool emptyPack = false;
    StopReason stopReason = StopReason::none;
    std::uint8_t stopCounter = 0U;  /* 0 follows 15 */
};

/* One bit for each fault: 1U << NEXUS_CAN_FAULT_<name>_BIT. */
struct FaultState {
    std::uint32_t present = 0U;
    std::uint32_t stored = 0U;
};

constexpr cyphal::Writer<motionRequestSize> serialize(const MotionRequest& request) noexcept
{
    std::uint64_t word = 0U;
    detail::putScaled(word, detail::requestSpeed, detail::requestSpeedScale, request.speedMps);
    detail::putScaled(word, detail::requestCurvature, detail::requestCurvatureScale, request.curvaturePerM);
    cyphal::Writer<motionRequestSize> out;
    out.integer(word, motionRequestSize);
    return out;
}

constexpr MotionRequest deserializeMotionRequest(const cyphal::Bytes& payload) noexcept
{
    const std::uint64_t word = detail::wordOf(payload, motionRequestSize);
    MotionRequest request;
    request.speedMps = detail::getScaled(word, detail::requestSpeed, detail::requestSpeedScale);
    request.curvaturePerM = detail::getScaled(word, detail::requestCurvature, detail::requestCurvatureScale);
    return request;
}

constexpr cyphal::Writer<motionStateSize> serialize(const MotionState& state) noexcept
{
    std::uint64_t word = 0U;
    detail::putScaled(word, detail::stateSpeed, detail::stateSpeedScale, state.speedMps);
    detail::putScaled(word, detail::stateSteering, detail::stateSteeringScale, state.steeringAngleDeg);
    /* A number equals itself, "not a number" does not. */
    const bool measured = state.packVoltageValid && (state.packVoltageV == state.packVoltageV);
    detail::put(word, detail::stateVoltage,
                measured ? detail::toRaw(state.packVoltageV, detail::stateVoltageScale,
                                         detail::lowest(detail::stateVoltage), detail::voltageInvalid - 1)
                         : detail::voltageInvalid);
    detail::put(word, detail::stateMode, static_cast<std::int64_t>(state.mode));
    detail::put(word, detail::stateLowPack, state.lowPack ? 1 : 0);
    detail::put(word, detail::stateEmptyPack, state.emptyPack ? 1 : 0);
    detail::put(word, detail::stateStopReason, static_cast<std::int64_t>(state.stopReason));
    detail::put(word, detail::stateStopCounter, state.stopCounter);
    cyphal::Writer<motionStateSize> out;
    out.integer(word, motionStateSize);
    return out;
}

constexpr MotionState deserializeMotionState(const cyphal::Bytes& payload) noexcept
{
    const std::uint64_t word = detail::wordOf(payload, motionStateSize);
    MotionState state;
    state.speedMps = detail::getScaled(word, detail::stateSpeed, detail::stateSpeedScale);
    state.steeringAngleDeg = detail::getScaled(word, detail::stateSteering, detail::stateSteeringScale);
    state.packVoltageValid = detail::get(word, detail::stateVoltage) != detail::voltageInvalid;
    if (state.packVoltageValid) {
        state.packVoltageV = detail::getScaled(word, detail::stateVoltage, detail::stateVoltageScale);
    }
    state.mode = static_cast<Mode>(detail::get(word, detail::stateMode));
    state.lowPack = detail::get(word, detail::stateLowPack) != 0;
    state.emptyPack = detail::get(word, detail::stateEmptyPack) != 0;
    state.stopReason = static_cast<StopReason>(detail::get(word, detail::stateStopReason));
    state.stopCounter = static_cast<std::uint8_t>(detail::get(word, detail::stateStopCounter));
    return state;
}

constexpr cyphal::Writer<faultStateSize> serialize(const FaultState& faults) noexcept
{
    std::uint64_t word = 0U;
    detail::put(word, detail::faultPresent, faults.present);
    detail::put(word, detail::faultStored, faults.stored);
    cyphal::Writer<faultStateSize> out;
    out.integer(word, faultStateSize);
    return out;
}

constexpr FaultState deserializeFaultState(const cyphal::Bytes& payload) noexcept
{
    const std::uint64_t word = detail::wordOf(payload, faultStateSize);
    FaultState faults;
    faults.present = static_cast<std::uint32_t>(detail::get(word, detail::faultPresent));
    faults.stored = static_cast<std::uint32_t>(detail::get(word, detail::faultStored));
    return faults;
}

}  /* namespace nexus::drive */

#endif
