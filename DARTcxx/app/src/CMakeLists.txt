add_executable(geneDART geneDART.cpp options.cpp gdApp.cpp data.cpp ../../core/src/networks.cpp ../../core/src/algorithm.cpp ../../core/src/parallel.cpp ../../core/src/rng.cpp)
target_link_libraries(geneDART ${UPCXX_LIBRARIES})

add_executable(cacheDAGs cacheDAGs.cpp options.cpp data.cpp ../../core/src/networks.cpp ../../core/src/algorithm.cpp ../../core/src/parallel.cpp ../../core/src/rng.cpp)
target_link_libraries(cacheDAGs ${UPCXX_LIBRARIES})

add_executable(scoreDART scoreDART.cpp options.cpp data.cpp ../../core/src/networks.cpp ../../core/src/algorithm.cpp ../../core/src/parallel.cpp ../../core/src/rng.cpp)
target_link_libraries(scoreDART ${UPCXX_LIBRARIES})

add_executable(GeneDartMultiMode GeneDartMultiMode.cpp MultiModeApp.cpp options.cpp data.cpp ../../core/src/networks.cpp ../../core/src/algorithm.cpp ../../core/src/parallel.cpp ../../core/src/rng.cpp)
target_link_libraries(GeneDartMultiMode ${UPCXX_LIBRARIES})
