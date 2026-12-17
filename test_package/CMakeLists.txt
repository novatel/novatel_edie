cmake_minimum_required(VERSION 3.15)
project(test_package CXX)

find_package(novatel_edie REQUIRED CONFIG)

if(NOT EXISTS "${NOVATEL_EDIE_DATA_DIR}/novatel_edie/database.json")
    message(FATAL_ERROR "novatel_edie_DATA_DIR does not contain novatel_edie/database.json: '${NOVATEL_EDIE_DATA_DIR}'")
endif()

add_executable(CommandDecoding ${CMAKE_CURRENT_LIST_DIR}/../examples/novatel/command_decoding/command_decoding.cpp)
target_link_libraries(CommandDecoding novatel_edie::novatel_edie)
target_compile_features(CommandDecoding PRIVATE cxx_std_17)
