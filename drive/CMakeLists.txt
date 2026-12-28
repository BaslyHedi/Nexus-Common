# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# The messages that drive as the target nexus_drive (SW-25). Header-only. Include as nexus/drive/messages.hpp.
# The program that links it also provides nexus_can_matrix.h, generated from the matrix of the same commit.

add_library(nexus_drive INTERFACE)
target_compile_features(nexus_drive INTERFACE cxx_std_17)
target_include_directories(nexus_drive INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)
target_link_libraries(nexus_drive INTERFACE nexus_cyphal)
