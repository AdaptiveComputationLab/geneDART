#pragma once
#include "parallel.hpp"
#include "networks.hpp"
#include <unordered_map>

namespace DART {
    typedef std::unordered_map<std::string, std::vector<double>> ExprMap;
    //TODO: Add a verbose option to get feedback to algorithms that take a while

    /**
     *@brief compute the deltas of all node pairs given their expression vectors
     *@param ExprA a map of nodename -> expr vector
     *@param ExprB a map of nodename -> expr vector
     *@return a map of edges -> delta as an AsyncMap<Edge, double>
     */
    AsyncMap<Edge, double> ComputeDeltas(const ExprMap& ExprA,
                                         const ExprMap& ExprB,
                                         const std::vector<std::string>& NodeVector);

    /**
     *@brief perform BFS on the input topology starting from the source node
     *@param Topology a network
     *@param Source the name of the node where the BFS starts
     *@return a DAG (as a Network) containing all the shortest paths from source to reachable targets
     */
    Network BFS(const Network& Topology, const std::string Source);

    // TODO: CountEdges(); <- should be able to cache DAGs
}
