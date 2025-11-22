#include "algorithm.hpp"
#include "parallel.hpp"
#include <queue>

namespace DART {

    ObsRecord& ObsRecord::operator+=(const ObsRecord& Other){
        ChangeCount += Other.ChangeCount;
        SameCount += Other.SameCount;
        return *this;
    }

    void ComputeDeltas(AsyncMap<Edge, double>& Deltas,
            const ExprMap& ExprA,
            const ExprMap& ExprB,
            const std::vector<std::string>& NodeVector,
            const bool& Verbose){
        size_t NumNodes = ExprA.size();

        if(NumNodes != ExprB.size()){
            throw std::invalid_argument("the provided expression maps have unequal numbers of nodes");
        }
        if(NumNodes != NodeVector.size()){
            throw std::invalid_argument("NumNodes does not match NodeVector size");
        }


        LinearDomain Domain(NumNodes);
        upcxx::future<> RootFuture = upcxx::make_future<>();

        for(size_t i = Domain.LocalOffset; i < Domain.LocalSize + Domain.LocalOffset; i++){
            if(upcxx::rank_me() == 0 && Verbose){
                if(i % 100 == 0){
                    double Progress = static_cast<double>(i);
                    double Total = static_cast<double>(Domain.LocalSize + Domain.LocalOffset);
                    std::cout << "[PROGRESS]: " <<
                        100.0 * Progress/Total << std::endl;
                }
            }
            for(size_t j = i+1; j < Domain.TotalSize; j++){
                Edge EdgeK(NodeVector[i], NodeVector[j]);
                double MeanAI = VectorMean(ExprA.at(NodeVector[i]));
                double MeanAJ = VectorMean(ExprA.at(NodeVector[j]));
                double MeanBI = VectorMean(ExprB.at(NodeVector[i]));
                double MeanBJ = VectorMean(ExprB.at(NodeVector[j]));

                double ChangeA = MeanAI - MeanAJ;
                double ChangeB = MeanBI - MeanBJ;
                double Delta = std::abs(ChangeA - ChangeB);
                
                auto Future = Deltas.Insert(EdgeK, Delta);
                RootFuture = upcxx::when_all(RootFuture, Future);
                upcxx::progress();
            }
        }
        RootFuture.wait();
        upcxx::barrier();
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

    upcxx::future<> NodeCentralityExpand(const std::string& CurrentNode,
            const DAG& Prev,
            AsyncMap<std::string, double>& Centrality,
            NodeSet& Expanded){
        upcxx::future<> RootFuture = upcxx::make_future();

        Expanded.insert(CurrentNode);
        NodeSet PrevNodes = Prev.at(CurrentNode);        
        for(const auto& Nbr : PrevNodes){
            auto Future = Centrality.Inc(Nbr, 1.0);
            RootFuture = upcxx::when_all(RootFuture, Future);
            if(Expanded.find(Nbr) == Expanded.end()){
                auto SubFuture = NodeCentralityExpand(Nbr, Prev, Centrality, Expanded);
                RootFuture = upcxx::when_all(RootFuture, SubFuture);
            }
        }
        return RootFuture;
    }

    upcxx::future<> NodeCentrality(const DAG &Prev,
            const std::string &Target,
            AsyncMap<std::string, double> &Centrality){
        if(Prev.find(Target) == Prev.end()){
            throw std::invalid_argument("attempted to traverse with non-existent source");
        }
        NodeSet Expanded;
        auto Future = Centrality.Inc(Target, 1.0);
        auto SubFuture = NodeCentralityExpand(Target, Prev, Centrality, Expanded);
        return upcxx::when_all(Future, SubFuture);
    }

}
