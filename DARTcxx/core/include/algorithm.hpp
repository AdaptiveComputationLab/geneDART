#pragma once
#include "parallel.hpp"
#include "networks.hpp"
#include <unordered_map>

namespace DART {
    typedef std::unordered_map<std::string, std::vector<double>> ExprMap;
    AsyncMap<Edge, double> ComputeDeltas(const ExprMap& ExprA,
                                         const ExprMap& ExprB,
                                         const std::vector<std::string>& NodeVector);
}
