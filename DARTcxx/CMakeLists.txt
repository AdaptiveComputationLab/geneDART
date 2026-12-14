cmake_minimum_required(VERSION 4.5 FATAL_ERROR)
project(DARTcxx VERSION 1.1.6)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_EXPORT_COMPILE_COMMANDS True)

find_package(UPCXX REQUIRED)
if (DEFINED UPCXX_LIBRARIES)
    message(STATUS "UPCXX_LIBRARIES: ${UPCXX_LIBRARIES}")
endif()

include_directories("app/include")
include_directories("core/include")

add_library(dart-core STATIC)
target_sources(dart-core
    PRIVATE
    core/src/algorithm.cpp
    core/src/networks.cpp
    core/src/parallel.cpp
    core/src/rng.cpp
)
target_link_libraries(dart-core
    "${UPCXX_LIBRARIES}"
)

add_executable(geneDART
    app/src/gdApp.cpp
    app/src/geneDART.cpp
    app/src/data.cpp
    app/src/options.cpp
)
target_link_libraries(geneDART
    PRIVATE
    "${UPCXX_LIBARIES}"
    dart-core)

add_executable(cacheDAGs
    app/src/cacheDAGs.cpp
    app/src/data.cpp
    app/src/options.cpp
)
target_link_libraries(cacheDAGs
    PRIVATE
    "${UPCXX_LIBARIES}"
    dart-core)

add_executable(geneDART-mm
    app/src/GeneDartMultiMode.cpp
    app/src/MultiModeApp.cpp
    app/src/data.cpp
    app/src/options.cpp
)
target_link_libraries(geneDART-mm
    PRIVATE
    "${UPCXX_LIBARIES}"
    dart-core)

add_executable(scoreDART
    app/src/scoreDART.cpp
    app/src/data.cpp
    app/src/options.cpp
)
target_link_libraries(scoreDART
    PRIVATE
    "${UPCXX_LIBARIES}"
    dart-core)

add_subdirectory(testing)
