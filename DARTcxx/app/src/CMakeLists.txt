add_executable(geneDART geneDART.cpp options.cpp geneDARTFuncs.cpp data.cpp)
target_link_libraries(geneDART ${UPCXX_LIBRARIES})
