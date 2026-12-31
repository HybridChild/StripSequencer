cmake_minimum_required(VERSION 3.20.0)

# This repository is the module, as in the samples.
list(APPEND ZEPHYR_EXTRA_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/../..)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(docs_on_zephyr)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stripseq_docs.cmake)

target_sources(app PRIVATE src/main.cpp)
stripseq_compile_docs(tests/docs_on_zephyr/src/main.cpp docs/FEATURES.md)
