#include "algorithm.hpp"
#include "parallel.hpp"
#include <queue>
#include <algorithm>

namespace DART {

    ObsRecord& ObsRecord::operator+=(const ObsRecord& Other){
        ChangeCount += Other.ChangeCount;
        SameCount += Other.SameCount;
        return *this;
    }

    ObsRecordMM& ObsRecordMM::operator+=(const ObsRecordMM& Other){
        std::vector<uint64_t> ResultChangeCount(ChangeCount.size());
        std::vector<uint64_t> ResultSameCount(SameCount.size());
        std::transform(
                ChangeCount.begin(),
                ChangeCount.end(),
                Other.ChangeCount.begin(), 
                ResultChangeCount.begin(),
                std::plus<uint64_t>{}
        );
        std::transform(
                SameCount.begin(),
                SameCount.end(),
                Other.SameCount.begin(), 
                ResultSameCount.begin(),
                std::plus<uint64_t>{}
        );
        ChangeCount = ResultChangeCount;
        SameCount = ResultSameCount;
        return *this;
    }
    std::string ObsRecordMM::AsString() const {
        std::string Result = "change: (";
        for(const auto& Val : ChangeCount){
            Result += std::to_string(Val) + ",";
        }
        Result += "), same: (";
        for(const auto& Val : SameCount){
            Result += std::to_string(Val) + ",";
        }
        Result += ")";
        return Result;
    }

    void PermuteExpr(ExprMap& ExprA, ExprMap& ExprB, RNG& Rand){
        for(auto& [Key, VecA] : ExprA){
            if(!ExprB.contains(Key)){
                throw std::runtime_error("cannot permute unless each ExprMap has equivalent keys");
            }

            auto& VecB = ExprB.at(Key);
            size_t nA = VecA.size();
            size_t Total = nA + VecB.size();

            std::vector<double> Combined;
            Combined.reserve(Total);
            Combined.insert(Combined.end(), VecA.begin(), VecA.end());
            Combined.insert(Combined.end(), VecB.begin(), VecB.end());

            for(size_t i = Total - 1; i > 0; --i){
                size_t j = static_cast<size_t>(Rand.RandInt(0, static_cast<int>(i)));
                std::swap(Combined[i], Combined[j]);
            }

            std::copy(Combined.begin(), Combined.begin() + nA, VecA.begin());
            std::copy(Combined.begin() + nA, Combined.end(), VecB.begin());
        }
    }

    std::unordered_map<Edge, float> ComputeDeltas(const ExprMap& ExprA,
            const ExprMap& ExprB,
            const std::vector<std::string>& NodeVector,
            std::vector<std::string>& LocalSources,
            const bool& Verbose){

        std::unordered_map<Edge, float> ResultDeltas;

        size_t NumNodes = ExprA.size();

        if(NumNodes != ExprB.size()){
            throw std::invalid_argument("the provided expression maps have unequal numbers of nodes");
        }
        if(NumNodes != NodeVector.size()){
            throw std::invalid_argument("NumNodes does not match NodeVector size");
        }


        LinearDomain Domain(NumNodes);

        for(size_t i = Domain.LocalOffset; i < Domain.LocalSize + Domain.LocalOffset; i++){
            if(upcxx::rank_me() == 0 && Verbose){
                if(i % 100 == 0){
                    double Progress = static_cast<double>(i);
                    double Total = static_cast<double>(Domain.LocalSize + Domain.LocalOffset);
                    std::cout << "[PROGRESS]: " <<
                        100.0 * Progress/Total << std::endl;
                }
            }
            LocalSources.push_back(NodeVector[i]);
            for(size_t j = 0; j < Domain.TotalSize; j++){
                if(i == j) continue;
                Edge EdgeK(NodeVector[i], NodeVector[j]);
                float MeanAI = static_cast<float>(VectorMean(ExprA.at(NodeVector[i])));
                float MeanAJ = static_cast<float>(VectorMean(ExprA.at(NodeVector[j])));
                float MeanBI = static_cast<float>(VectorMean(ExprB.at(NodeVector[i])));
                float MeanBJ = static_cast<float>(VectorMean(ExprB.at(NodeVector[j])));

                float ChangeA = MeanAI - MeanAJ;
                float ChangeB = MeanBI - MeanBJ;
                float Delta = std::abs(ChangeA - ChangeB);

                ResultDeltas.insert({EdgeK, Delta});
            }
        }
        upcxx::barrier();

        return ResultDeltas;
    }

    DAG BFS(const Network& Topology, const std::string& Source){
        if(!Topology.HasNode(Source)){
            throw std::invalid_argument("tried to run BFS on non-existent node");
        }

        DAG Prev;
        std::queue<std::string> Frontier;
        std::unordered_set<std::string> Visited;
        std::unordered_map<std::string, int> Dist;

        Visited.insert(Source);
        Frontier.push(Source);
        int NodeCount = Topology.GetNodeVector().size();
        for(const auto& NodeName : Topology.GetNodeVector()){
            Dist[NodeName] = NodeCount;
            Prev.insert({NodeName, std::unordered_set<std::string>()});
        }
        Dist[Source] = 0;

        while(!Frontier.empty()){
            std::string Current = Frontier.front();
            Frontier.pop();
            std::unordered_set<std::string> Neighbors = Topology.GetNeighbors(Current);
            for(const auto& Nbr : Neighbors){
                bool Seen = (Visited.find(Nbr) != Visited.end());
                if(Seen && Dist.at(Nbr) == Dist.at(Current) + 1){
                    Prev[Nbr].insert(Current);
                }
                if(!Seen){
                    Prev[Nbr].insert(Current);
                    Dist[Nbr] = Dist[Current] + 1;
                    Visited.insert(Nbr);
                    Frontier.push(Nbr);
                }
            }
        }
        return Prev;
    }

    void ExpandAndInc(const std::string& CurrentNode,
            const DAG& Prev,
            const ObsRecord& RecordUpdate,
            BufferedIncrementer<Edge, ObsRecord>& BuffInc,
            NodeSet& Expanded,
            std::unordered_set<Edge>& Traversed){
        Expanded.insert(CurrentNode);
        NodeSet PrevNodes = Prev.at(CurrentNode);
        
        for(const auto& Nbr : PrevNodes){
            Edge EdgeK(CurrentNode, Nbr);
            if(Traversed.find(EdgeK) == Traversed.end()){
                BuffInc.Inc(EdgeK, RecordUpdate);
                Traversed.insert(EdgeK);
            }
            if(Expanded.find(Nbr) == Expanded.end()){
                ExpandAndInc(Nbr, Prev, RecordUpdate,
                    BuffInc, Expanded, Traversed);
            }
        }
    }

    void CountObservations(const DAG& Prev,
            const std::string& Target,
            const ObsRecord& RecordUpdate,
            AsyncMap<Edge, ObsRecord>& EdgeObs,
            BufferedIncrementer<Edge,ObsRecord>& BuffInc){

        if(Prev.find(Target) == Prev.end()){
            throw std::invalid_argument("attempted to traverse with non-existent source");
        }
        NodeSet Expanded;
        std::unordered_set<Edge> Traversed;
        ExpandAndInc(Target, Prev, RecordUpdate, BuffInc, Expanded, Traversed);
    }

    void ExpandAndIncMM(
            const std::string& CurrentNode,
            const DAG& Prev,
            const ObsRecordMM& RecordUpdate,
            BufferedIncrementer<Edge, ObsRecordMM>& BuffInc,
            NodeSet& Expanded,
            std::unordered_set<Edge>& Traversed){
        Expanded.insert(CurrentNode);
        NodeSet PrevNodes = Prev.at(CurrentNode);
        
        for(const auto& Nbr : PrevNodes){
            Edge EdgeK(CurrentNode, Nbr);
            if(Traversed.find(EdgeK) == Traversed.end()){
                BuffInc.Inc(EdgeK, RecordUpdate);
                Traversed.insert(EdgeK);
            }
            if(Expanded.find(Nbr) == Expanded.end()){
                ExpandAndIncMM(
                    Nbr,
                    Prev,
                    RecordUpdate,
                    BuffInc,
                    Expanded,
                    Traversed
                );
            }
        }
    }

    void CountObservationsMM(
            const DAG& Prev,
            const std::string& Target,
            const ObsRecordMM& RecordUpdate,
            AsyncMap<Edge, ObsRecordMM>& EdgeObs,
            BufferedIncrementer<Edge, ObsRecordMM>& BuffInc){
        if(Prev.find(Target) == Prev.end()){
            throw std::invalid_argument(
                "attempted to traverse with non-existent source"
            );
        }
        NodeSet Expanded;
        std::unordered_set<Edge> Traversed;
        ExpandAndIncMM(
            Target,
            Prev,
            RecordUpdate,
            BuffInc,
            Expanded,
            Traversed
        );
    }



    void CentrExpand(const DAG& Prev,
            const std::string& Current,
            std::unordered_map<std::string,double>& Result,
            double& NumPaths){
        Result[Current] += 1.0;
        auto PrevNodes = Prev.at(Current);
        for(const auto& PrevNode : PrevNodes){
            NumPaths++;
            CentrExpand(Prev,
                    PrevNode,
                    Result,
                    NumPaths);
        }
    }
    std::unordered_map<std::string, double> ComputeCentrTerm(const DAG& Prev,
            const std::string& Source,
            const std::string& Target){
        if(Prev.find(Source) == Prev.end()){
            throw std::invalid_argument("DAG did not have Source");
        }
        std::unordered_map<std::string, double> Result;
        if(Prev.find(Target) == Prev.end()){
            return Result;
        }
        double NumPaths = 1.0;
        CentrExpand(Prev, Target, Result, NumPaths);
        for(auto& [Node, Centr] : Result){
            Result[Node] = Result[Node] / NumPaths;
        }

        return Result;
    }

    void EdgeExpand(const DAG& Prev,
            const std::string& Current,
            std::vector<Edge>& EdgesSeen){
        auto PrevNodes = Prev.at(Current);
        for(const auto& PrevNode : PrevNodes){
            EdgesSeen.emplace_back(Current, PrevNode);
            EdgeExpand(Prev, PrevNode, EdgesSeen);
        }
    }
    std::vector<Edge> TraverseAll(const DAG& Prev,
            const std::string& Target){
        std::vector<Edge> EdgesSeen;
        EdgeExpand(Prev, Target, EdgesSeen);
        return EdgesSeen;
    }

    

    upcxx::future<> RootExapnd(const DAG& G,
            const std::string& Current,
            const std::string& Source,
            const float& Tau,
            DART::ObsRecord Update,
            const std::unordered_map<Edge, float>& DeltaMap,
            DART::AsyncMap<DART::Edge, DART::ObsRecord>& EdgeObs,
            RNG& Rand,
            size_t MaxExpand){
        upcxx::future<> Fut = upcxx::make_future();
        if(Current == Source) return Fut;
        float Delta = 0.0f;
        if(DeltaMap.find(DART::Edge{Current, Source}) != DeltaMap.end()){
            Delta = DeltaMap.at(DART::Edge{Current, Source});
        }
        if(Delta > Tau){
            Update.ChangeCount++;
        } else if(Delta > 0.0) {
            Update.SameCount++;
        }

        std::unordered_set<std::string> NextNodes = G.at(Current);
        size_t SampleSize = std::min(NextNodes.size(), MaxExpand);
        std::vector<std::string> NextSample = Rand.NodeSample(NextNodes, SampleSize);
        
        for(const auto& Next : NextSample){
            DART::Edge EdgeK(Current, Next);
            Fut = upcxx::when_all(Fut,EdgeObs.Inc(EdgeK, Update));
            Fut = upcxx::when_all(Fut,
                    RootExapnd(G, Next, Source, Tau, Update,
                        DeltaMap, EdgeObs, Rand, MaxExpand));
        }
        return Fut;
    }

    upcxx::future<> TravFromRoot(const DAG& G,
            const std::string& Root,
            const std::string& Source,
            const float& Tau,
            const std::unordered_map<Edge, float>& DeltaMap,
            DART::AsyncMap<DART::Edge, DART::ObsRecord>& EdgeObs,
            RNG& Rand,
            size_t MaxExpand){
        DART::ObsRecord Update{0,0};
        return RootExapnd(G, Root, Source, Tau, Update,
                DeltaMap, EdgeObs, Rand, MaxExpand);
    }

    void BFSCentrality(const Network& Net,
            const std::string& Source,
            std::unordered_map<std::string, int>& PathsTo,
            DAG& Prev){
        if(!Net.HasNode(Source)){
            throw std::invalid_argument("tried to run BFS on non-existent node");
        }

        std::queue<std::string> Frontier;
        std::unordered_set<std::string> Visited;
        std::unordered_map<std::string, int> Dist;

        Visited.insert(Source);
        PathsTo[Source] = 1;
        Frontier.push(Source);
        int NodeCount = Net.GetNodeVector().size();
        for(const auto& NodeName : Net.GetNodeVector()){
            Dist[NodeName] = NodeCount;
            Prev.insert({NodeName, std::unordered_set<std::string>()});
        }
        Dist[Source] = 0;

        while(!Frontier.empty()){
            std::string Current = Frontier.front();
            Frontier.pop();
            std::unordered_set<std::string> Neighbors = Net.GetNeighbors(Current);
            for(const auto& Nbr : Neighbors){
                bool Seen = (Visited.find(Nbr) != Visited.end());
                if(Seen && Dist.at(Nbr) == Dist.at(Current) + 1){
                    PathsTo[Nbr] += PathsTo[Current];
                    Prev[Nbr].insert(Current);
                }
                if(!Seen){
                    Prev[Nbr].insert(Current);
                    PathsTo[Nbr] = PathsTo.at(Current);
                    Dist[Nbr] = Dist[Current] + 1;
                    Visited.insert(Nbr);
                    Frontier.push(Nbr);
                }
            }
        }
    }

    void TravCentr(const DAG& BFSDag,
            const std::string& Target,
            const std::unordered_map<std::string, int>& PathsTo,
            BufferedIncrementer<std::string, double>& BuffInc){
        BuffInc.Inc(Target, static_cast<double>(PathsTo.at(Target)));
        if(BFSDag.find(Target) == BFSDag.end()) return;
        for(const auto& Next : BFSDag.at(Target)){
            TravCentr(BFSDag, Next, PathsTo, BuffInc);
        }
    }

}
