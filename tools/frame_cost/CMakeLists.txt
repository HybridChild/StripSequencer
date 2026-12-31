cmake_minimum_required(VERSION 3.20.0)

# As in the samples: this repository is the module, named here so the tool
# builds against any workspace without its west.yml knowing about this repo.
list(APPEND ZEPHYR_EXTRA_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/../..)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(frame_cost)

target_sources(app PRIVATE src/main.cpp)
