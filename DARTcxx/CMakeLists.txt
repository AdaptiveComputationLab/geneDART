cmake_minimum_required(VERSION 3.18 FATAL_ERROR)
project(DARTcxx VERSION 1.1.5)

find_package(UPCXX REQUIRED)
if (DEFINED UPCXX_LIBRARIES)
    message(STATUS "UPCXX_LIBRARIES: ${UPCXX_LIBRARIES}")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_EXPORT_COMPILE_COMMANDS True)

add_subdirectory(app)
add_subdirectory(test)
