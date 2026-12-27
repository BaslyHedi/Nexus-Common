/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/types/execute_command.hpp
 * @brief     uavcan.node.ExecuteCommand 1.3: the request and the response, read and written.
 *
 * Element:   none, shared by the bootloader, the application and the Linux programs
 * Decisions: SW-02, SW-03, SW-22
 *
 * Cyphal Specification v1.0, section 6.4.1.1. The optional output of the response is not used.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_EXECUTE_COMMAND_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_EXECUTE_COMMAND_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/serialization.hpp"

namespace nexus::cyphal::command {

inline constexpr std::uint16_t beginSoftwareUpdate = 65533U;

enum class Status : std::uint8_t {
    success = 0U,
    failure = 1U,
    notAuthorized = 2U,
    badCommand = 3U,
    badParameter = 4U,
    badState = 5U,
    internalError = 6U
};

struct Request {
    std::uint16_t command = 0U;
    Bytes parameter = {};  /* in the buffer it was read from */
};

constexpr Request deserialize(const Bytes& payload) noexcept
{
    Reader in(payload.data, payload.size);
    Request request;
    request.command = static_cast<std::uint16_t>(in.integer(2U));
    const std::size_t length = static_cast<std::size_t>(in.integer(1U));
    request.parameter = in.bytes(length);
    return request;
}

inline constexpr std::size_t parameterCapacity = 255U;
inline constexpr std::size_t requestCapacity = 2U + 1U + parameterCapacity;

/* A longer parameter is cut. */
constexpr Writer<requestCapacity> serialize(const Request& request) noexcept
{
    Writer<requestCapacity> out;
    const std::size_t length =
        (request.parameter.size < parameterCapacity) ? request.parameter.size : parameterCapacity;
    out.integer(request.command, 2U);
    out.byte(static_cast<std::uint8_t>(length));
    out.bytes(Bytes{request.parameter.data, length});
    return out;
}

inline constexpr std::size_t responseSize = 2U;

constexpr Writer<responseSize> serialize(Status status) noexcept
{
    Writer<responseSize> out;
    out.byte(static_cast<std::uint8_t>(status));
    out.byte(0U);  /* the length of the output */
    return out;
}

/* The status of a response. Its output is ignored. A status of a later version keeps its number. */
constexpr Status deserializeResponse(const Bytes& payload) noexcept
{
    Reader in(payload.data, payload.size);
    return static_cast<Status>(in.integer(1U));
}

}  /* namespace nexus::cyphal::command */

#endif
