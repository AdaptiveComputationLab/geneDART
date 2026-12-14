#pragma once
#include "algorithm.hpp"

using DeltaTable = std::unordered_map<DART::Edge, float>;
using DistDeltaTable = upcxx::dist_object<DeltaTable>;
using StrVec      = std::vector<std::string>;
using DistStrVec = upcxx::dist_object<StrVec>;

DART::ObsRecord   reduce_obs_records();
DART::ObsRecordMM reduce_obs_records_mm();
DeltaTable test_compute_deltas(std::vector<std::string> &local_sources);
std::unordered_map<DART::Edge, DART::ObsRecord> test_count_observations(
    DART::AsyncMap<DART::Edge, DART::ObsRecord> &edge_obs,
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecord> &buff_inc
);
std::unordered_map<DART::Edge, DART::ObsRecordMM> test_count_observations_mm(
    DART::AsyncMap<DART::Edge, DART::ObsRecordMM> &edge_obs_mm,
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecordMM> &buff_inc_mm
);
std::unordered_map<std::string, double> test_compute_centr();
