add_executable(testParallel testParallel.cpp ../../core/src/parallel.cpp)
target_link_libraries(testParallel ${UPCXX_LIBRARIES})

add_executable(testNetworks testNetworks.cpp ../../core/src/networks.cpp)
target_link_libraries(testNetworks ${UPCXX_LIBRARIES})

add_executable(testAlgorithm testAlgorithm.cpp ../../core/src/algorithm.cpp ../../core/src/parallel.cpp ../../core/src/networks.cpp ../../core/src/rng.cpp)
target_link_libraries(testAlgorithm ${UPCXX_LIBRARIES})

add_executable(testData testData.cpp ../../app/src/data.cpp ../../core/src/networks.cpp)
target_link_libraries(testData ${UPCXX_LIBRARIES})
