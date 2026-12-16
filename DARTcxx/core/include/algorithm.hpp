#pragma once
#include "parallel.hpp"
#include "networks.hpp"
#include "rng.hpp"
#include <unordered_map>
#include <unordered_set>

namespace DART {
    using ExprData = std::vector<std::vector<double>>;
    using DAG      = std::unordered_map<uint32_t, std::unordered_set<uint32_t>>;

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

    //Permutes the ExprData in place so we can do permutation testing
    void PermuteExpr(ExprData& ExprA, ExprData& ExprB, RNG& Rand);

    std::unordered_map<Edge, float> ComputeDeltas(const ExprData& ExprA,
                                          const ExprData& ExprB,
                                          const NodeTable& Nodes,
                                          std::vector<uint32_t>& LocalSources,
                                          const bool& Verbose);

    DAG BFS(const Network& Topology, uint32_t Source);

    void CountObservations(const DAG& Prev,
            uint32_t Target,
            const ObsRecord& RecordUpdate,
            AsyncMap<Edge, ObsRecord>& EdgeObs,
            BufferedIncrementer<Edge, ObsRecord>& BuffInc);

    void CountObservationsMM(
            const DAG& Prev,
            uint32_t Target,
            const ObsRecordMM& RecordUpdate,
            AsyncMap<Edge, ObsRecordMM>& EdgeObs,
            BufferedIncrementer<Edge, ObsRecordMM>& BuffInc);
    
    void BFSCentrality(const Network& Net,
            uint32_t Source,
            std::unordered_map<uint32_t, int>& PathsTo,
            DAG& Prev);

    void TravCentr(const DAG& BFSDag,
            uint32_t Target,
            const std::unordered_map<uint32_t, int>& PathsTo,
            BufferedIncrementer<uint32_t, double>& BuffInc);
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
