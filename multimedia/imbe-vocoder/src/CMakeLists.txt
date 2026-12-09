# SPDX-License-Identifier: GPL-2.0-only
# Builds imbe-vocoder as one static binary from the dvmvocoder sources, so
# no shared library needs to be shipped alongside it.
cmake_minimum_required(VERSION 3.16)
project(imbe-vocoder C CXX)

set(DVMVOCODER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dvmvocoder" CACHE PATH "dvmvocoder source tree")

file(GLOB vocoder_SRC
    "${DVMVOCODER_DIR}/vocoder/imbe/*.cpp"
    "${DVMVOCODER_DIR}/vocoder/*.cpp"
    "${DVMVOCODER_DIR}/vocoder/*.c"
)

add_executable(imbe-vocoder imbe-vocoder.c ${vocoder_SRC})
target_include_directories(imbe-vocoder PRIVATE "${DVMVOCODER_DIR}/vocoder")
target_link_libraries(imbe-vocoder PRIVATE m ${CMAKE_DL_LIBS})

install(TARGETS imbe-vocoder RUNTIME DESTINATION bin)
