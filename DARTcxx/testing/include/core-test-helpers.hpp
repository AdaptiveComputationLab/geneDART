#pragma once
#include "algorithm.hpp"

using DeltaTable = std::unordered_map<DART::Edge, float>;
using DistDeltaTable = upcxx::dist_object<DeltaTable>;
using StrVec      = std::vector<std::string>;
using DistStrVec = upcxx::dist_object<StrVec>;

DART::ObsRecord   reduce_obs_records();
DART::ObsRecordMM reduce_obs_records_mm();
DeltaTable test_compute_deltas(std::vector<std::string> &local_sources);
