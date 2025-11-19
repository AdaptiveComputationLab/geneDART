add_executable(geneDART geneDART.cpp options.cpp geneDARTFuncs.cpp data.cpp ../../core/src/networks.cpp ../../core/src/algorithm.cpp ../../core/src/parallel.cpp)
target_link_libraries(geneDART ${UPCXX_LIBRARIES})
