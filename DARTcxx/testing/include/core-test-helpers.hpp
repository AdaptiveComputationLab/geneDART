#pragma once
#include "algorithm.hpp"

using DeltaTable = std::unordered_map<DART::Edge, float>;
using DistDeltaTable = upcxx::dist_object<DeltaTable>;
using NodeVec        = std::vector<uint32_t>;
using DistNodeVec = upcxx::dist_object<NodeVec>;

DART::ObsRecord   reduce_obs_records();
DART::ObsRecordMM reduce_obs_records_mm();
std::expected<DeltaTable, DART::Error> test_compute_deltas(std::vector<uint32_t> &local_sources);
std::unordered_map<DART::Edge, DART::ObsRecord> test_count_observations(
    DART::AsyncMap<DART::Edge, DART::ObsRecord> &edge_obs,
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecord> &buff_inc
);
std::unordered_map<DART::Edge, DART::ObsRecordMM> test_count_observations_mm(
    DART::AsyncMap<DART::Edge, DART::ObsRecordMM> &edge_obs_mm,
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecordMM> &buff_inc_mm
);
std::unordered_map<uint32_t, double> test_compute_centr();
