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

    std::unordered_map<Edge, double> ComputeDeltas(const ExprMap& ExprA,
                                                   const ExprMap& ExprB,
                                                   const std::vector<std::string>& NodeVector,
                                                   std::vector<std::string>& LocalSources,
                                                   const bool& Verbose){

        std::unordered_map<Edge, double> ResultDeltas;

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
                double MeanAI = VectorMean(ExprA.at(NodeVector[i]));
                double MeanAJ = VectorMean(ExprA.at(NodeVector[j]));
                double MeanBI = VectorMean(ExprB.at(NodeVector[i]));
                double MeanBJ = VectorMean(ExprB.at(NodeVector[j]));

                double ChangeA = MeanAI - MeanAJ;
                double ChangeB = MeanBI - MeanBJ;
                double Delta = std::abs(ChangeA - ChangeB);
                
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

    upcxx::future<> ExpandAndInc(const std::string& CurrentNode,
            const DAG& Prev,
            const ObsRecord& RecordUpdate,
            AsyncMap<Edge, ObsRecord>& EdgeObs,
            NodeSet& Expanded){
        upcxx::future<> RootFuture = upcxx::make_future();

        Expanded.insert(CurrentNode);
        NodeSet PrevNodes = Prev.at(CurrentNode);
        
        for(const auto& Nbr : PrevNodes){
            Edge EdgeK(CurrentNode, Nbr);
            auto IncFuture = EdgeObs.Inc(EdgeK, RecordUpdate);
            RootFuture = upcxx::when_all(RootFuture, IncFuture);
        
            if(Expanded.find(Nbr) == Expanded.end()){
                auto SubFuture = ExpandAndInc(Nbr, Prev, RecordUpdate, EdgeObs, Expanded);
                RootFuture = upcxx::when_all(RootFuture, SubFuture);
            }
        }
        return RootFuture;
    }

    upcxx::future<> CountObservations(const DAG& Prev,
            const std::string& Target,
            const ObsRecord& RecordUpdate,
            AsyncMap<Edge, ObsRecord>& EdgeObs){

        if(Prev.find(Target) == Prev.end()){
            throw std::invalid_argument("attempted to traverse with non-existent source");
        }

        NodeSet Expanded;
        return ExpandAndInc(Target, Prev, RecordUpdate, EdgeObs, Expanded);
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
            const double& Tau,
            DART::ObsRecord Update,
            const std::unordered_map<Edge, double>& DeltaMap,
            DART::AsyncMap<DART::Edge, DART::ObsRecord>& EdgeObs,
            RNG& Rand,
            size_t MaxExpand){
        upcxx::future<> Fut = upcxx::make_future();
        if(Current == Source) return Fut;
        double Delta = 0.0;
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
            const double& Tau,
            const std::unordered_map<Edge, double>& DeltaMap,
            DART::AsyncMap<DART::Edge, DART::ObsRecord>& EdgeObs,
            RNG& Rand,
            size_t MaxExpand){
        DART::ObsRecord Update{0,0};
        return RootExapnd(G, Root, Source, Tau, Update,
                DeltaMap, EdgeObs, Rand, MaxExpand);
    }

    upcxx::future<> BFSCentrality(const Network& Net,
            const std::string& Source,
            DART::AsyncMap<std::string, double>& CentrMap){
        if(!Net.HasNode(Source)){
            throw std::invalid_argument("tried to run BFS on non-existent node");
        }

        upcxx::future<> RootFuture = upcxx::make_future();
        std::queue<std::string> Frontier;
        std::unordered_set<std::string> Visited;
        std::unordered_map<std::string, int> Dist;
        std::unordered_map<std::string, double> PathsTo;

        Visited.insert(Source);
        PathsTo[Source] = 1.0;
        Frontier.push(Source);
        int NodeCount = Net.GetNodeVector().size();
        for(const auto& NodeName : Net.GetNodeVector()){
            Dist[NodeName] = NodeCount;
        }
        Dist[Source] = 0;

        while(!Frontier.empty()){
            std::string Current = Frontier.front();
            RootFuture = upcxx::when_all(RootFuture, CentrMap.Inc(Current, PathsTo.at(Current)));
            Frontier.pop();
            std::unordered_set<std::string> Neighbors = Net.GetNeighbors(Current);
            for(const auto& Nbr : Neighbors){
                bool Seen = (Visited.find(Nbr) != Visited.end());
                if(Seen && Dist.at(Nbr) == Dist.at(Current) + 1){
                    PathsTo[Nbr] += PathsTo[Current];
                }
                if(!Seen){
                    PathsTo[Nbr] = PathsTo.at(Current);
                    Dist[Nbr] = Dist[Current] + 1;
                    Visited.insert(Nbr);
                    Frontier.push(Nbr);
                }
            }
        }
        return RootFuture;
    }

}
