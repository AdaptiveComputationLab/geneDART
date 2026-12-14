find_package(Catch2 3 REQUIRED)

add_executable(dart-core-tests src/dart-core-tests.cpp src/core-test-helpers.cpp)
target_include_directories(dart-core-tests
    PRIVATE
    include
)
target_link_libraries(dart-core-tests
    PRIVATE
    "${UPCXX_LIBRARIES}"
    Catch2::Catch2
    dart-core
)
