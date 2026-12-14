#pragma once
#include "parallel.hpp"
#include "networks.hpp"
#include "rng.hpp"
#include <unordered_map>
#include <unordered_set>

namespace DART {
    typedef std::unordered_map<std::string, std::vector<double>> ExprMap;
    typedef std::unordered_map<std::string, std::unordered_set<std::string>> DAG;


    struct ObsRecord{
        uint64_t ChangeCount;
        uint64_t SameCount;
        ObsRecord& operator+=(const ObsRecord& Other);
        bool operator==(const ObsRecord& other) const{
            return((ChangeCount == other.ChangeCount) && (SameCount == other.SameCount));
        }

        UPCXX_SERIALIZED_FIELDS(ChangeCount, SameCount)
    };

    struct ObsRecordMM{
        std::vector<uint64_t> ChangeCount;
        std::vector<uint64_t> SameCount;
        std::string AsString() const;
        ObsRecordMM& operator+=(const ObsRecordMM& Other);
        bool operator==(const ObsRecordMM& Other) const {
            return (
                (ChangeCount == Other.ChangeCount) && (SameCount == Other.SameCount)
            );
        }
        UPCXX_SERIALIZED_FIELDS(ChangeCount, SameCount)
    };

    //Permutes the ExprData in place
    void PermuteExpr(ExprMap& ExprA, ExprMap& ExprB, RNG& Rand);

    /**
     *@brief compute the deltas of all node pairs given their expression vectors
     *@param Deltas a ref to AsyncMap<Edge, float> a map of edges -> delta as an AsyncMap<Edge, float>
     *@param ExprA a map of nodename -> expr vector
     *@param ExprB a map of nodename -> expr vector
     *@param LocalSources a vector passed by ref of node names
     *@param Verbose set to true to print progress from rank 0
     *@return std::unordered_map<Edge, float> map of local deltas
     */
    std::unordered_map<Edge, float> ComputeDeltas(const ExprMap& ExprA,
                                          const ExprMap& ExprB,
                                          const std::vector<std::string>& NodeVector,
                                          std::vector<std::string>& LocalSources,
                                          const bool& Verbose);

    /**
     *@brief perform BFS on the input topology starting from the source node
     *@param Topology a network
     *@param Source the name of the node where the BFS starts
     *@return a DAG containing all the shortest paths from source to reachable targets
     */
    DAG BFS(const Network& Topology, const std::string& Source);

    /**
     *@brief traverse a DAG starting from the Target node and accumulate edge observations
     *@param Prev the input DAG
     *@param Target the target node
     *@param RecordUpdate the ObsRecord used for accumulating on edges
     *@param EdgeObs the AsyncMap of edge -> observation records (passed by ref)
     *@param BuffInc the BufferedIncrementer of edge -> observation records (passed by ref)
     */
    void CountObservations(const DAG& Prev,
            const std::string& Target,
            const ObsRecord& RecordUpdate,
            AsyncMap<Edge, ObsRecord>& EdgeObs,
            BufferedIncrementer<Edge, ObsRecord>& BuffInc);

    void CountObservationsMM(
            const DAG& Prev,
            const std::string& Target,
            const ObsRecordMM& RecordUpdate,
            AsyncMap<Edge, ObsRecordMM>& EdgeObs,
            BufferedIncrementer<Edge, ObsRecordMM>& BuffInc);
    
    /**
     *@brief compute betweenness centrality using BFS
     */
    void BFSCentrality(const Network& Net,
            const std::string& Source,
            std::unordered_map<std::string, int>& PathsTo,
            DAG& Prev);

    void TravCentr(const DAG& BFSDag,
            const std::string& Target,
            const std::unordered_map<std::string, int>& PathsTo,
            BufferedIncrementer<std::string, double>& BuffInc);
}

//std specialization hash functions
template<>
struct std::hash<DART::ObsRecord> {
    std::size_t operator()(const DART::ObsRecord& Obs) const{
        std::size_t hA = std::hash<uint64_t>()(Obs.ChangeCount);
        std::size_t hB = std::hash<uint64_t>()(Obs.SameCount);
        return hA ^ (hB << 1);
    }
};

template<>
struct std::hash<DART::ObsRecordMM> {
    std::size_t operator()(const DART::ObsRecordMM& Obs) const{
        //hash rotation numbers credit:
        //stack overflow users See and Thomas Mueller
        //https://stackoverflow.com/questions/20511347/a-good-hash-function-for-a-vector/72073933#72073933 (note from KL 2026-05-23)
        std::size_t Result = Obs.ChangeCount.size() + Obs.SameCount.size();
        for(auto Val : Obs.ChangeCount){
            Val = ((Val >> 16) ^ Val) * 0x45b9f3b;
            Val = ((Val >> 16) ^ Val) * 0x45b9f3b;
            Val = (Val >> 16) ^ Val;
            Result ^= Val + 0x9e3779b9 + (Result << 6) + (Result >> 2);
        }
        for(auto Val : Obs.SameCount){
            Val = ((Val >> 16) ^ Val) * 0x45b9f3b;
            Val = ((Val >> 16) ^ Val) * 0x45b9f3b;
            Val = (Val >> 16) ^ Val;
            Result ^= Val + 0x9e3779b9 + (Result << 6) + (Result >> 2);
        }
        return Result;
    }
};
