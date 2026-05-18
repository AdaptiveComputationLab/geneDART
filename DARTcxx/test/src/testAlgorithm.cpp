#include <upcxx/upcxx.hpp>
#include <algorithm>
#include "networks.hpp"
#include "parallel.hpp"
#include "testing.hpp"
#include "algorithm.hpp"

bool TestComputeDeltas(){
    const size_t NUMNODES = 5;
    const std::array<std::string, NUMNODES> NODENAMES = {"A", "B", "C", "D", "E"};
    const float Eps = 1e-6f;

    DART::ExprMap ExprA;
    DART::ExprMap ExprB;
    std::vector<std::string> NodeVector;

    for(size_t i = 0; i < NUMNODES; i++){
        ExprA[NODENAMES[i]] = std::vector({1.0});
        ExprB[NODENAMES[i]] = std::vector({1.0});
        NodeVector.push_back(NODENAMES[i]);
    }
    ExprB["C"][0] = 2.0;
    upcxx::barrier();

    std::vector<std::string> LocalSources;
    std::unordered_map<DART::Edge, float> Deltas = DART::ComputeDeltas(
            ExprA,
            ExprB,
            NodeVector,
            LocalSources,
            true);
    upcxx::barrier();

    // Each rank only has a subset of edges, so check if edge exists locally
    auto ABIter = Deltas.find(DART::Edge("A", "B"));
    if(ABIter != Deltas.end()){
        float AB = ABIter->second;
        if(AB > Eps){
            LogMsg("Rank " + std::to_string(upcxx::rank_me()) +
                    " expected Deltas[{\"A\", \"B\"}] to be 0.0(eps) but got " +
                    std::to_string(AB));
            return false;
        }
    }

    auto ACIter = Deltas.find(DART::Edge("A", "C"));
    if(ACIter != Deltas.end()){
        float AC = ACIter->second;
        if(std::abs(1.0f - AC) > Eps){
            LogMsg("Rank " + std::to_string(upcxx::rank_me()) +
                    " expected Deltas[{\"A\", \"C\"}] to be 2.0(eps) but got " +
                    std::to_string(AC));
            return false;
        }
    }
    return true;
}

bool TestBFS(){
    //         C--\
    // A---B--|   E--F
    //        D--/
    DART::Network Net;
    Net.AddNode("A");
    Net.AddNode("B");
    Net.AddNode("C");
    Net.AddNode("D");
    Net.AddNode("E");
    Net.AddNode("F");
    Net.AddEdge("A","B");
    Net.AddEdge("B","C");
    Net.AddEdge("B","D");
    Net.AddEdge("C","E");
    Net.AddEdge("D","E");
    Net.AddEdge("E","F");

    DART::DAG Paths = DART::BFS(Net, "A");

    auto CheckEdge = [](const DART::DAG& l_Paths,
            const std::string& l_Target,
            const std::string& l_Prev) -> bool {
        DART::NodeSet Steps = l_Paths.at(l_Target);
        if(Steps.find(l_Prev) != Steps.end()) return true;
        return false;
    };

    if(!CheckEdge(Paths, "F", "E")){
        LogMsg("Expected the path from A->F to include a hop from E->F");
        return false;
    }
    if(!CheckEdge(Paths, "E", "C")){
        LogMsg("Expected the path from A->F to include a hop from C->E");
        return false;
    }
    if(!CheckEdge(Paths, "E", "D")){
        LogMsg("Expected the path from A->F to include a hop from D->E");
        return false;
    }

    return true;
}

bool TestCountObservations(){
    //       < - b<-\
    // a <- |        -- d
    //      < - c<-/
    //
    DART::DAG PrevDAG;

    std::unordered_set<std::string> APrev;
    std::unordered_set<std::string> BPrev = {"A"};
    std::unordered_set<std::string> CPrev = {"A"};
    std::unordered_set<std::string> DPrev = {"B", "C"};
    PrevDAG.insert({"A", APrev});
    PrevDAG.insert({"B", BPrev});
    PrevDAG.insert({"C", CPrev});
    PrevDAG.insert({"D", DPrev});

    DART::ObsRecord RecordInc = {0, 1};
    DART::AsyncMap<DART::Edge, DART::ObsRecord> EdgeObs;
    EdgeObs.Activate();
    DART::BufferedIncrementer<DART::Edge, DART::ObsRecord> BuffInc(EdgeObs, 1);

    upcxx::barrier();

    if(upcxx::rank_me() == 0){
        DART::CountObservations(PrevDAG,"D", RecordInc, EdgeObs, BuffInc);
    }
    BuffInc.FlushAll();
    BuffInc.Wait();
    upcxx::barrier();

    //Stacking barriers here just so that if the test is run with a small
    //number of processors, deadlock is avoided by ranks getting user level progress
    DART::ObsRecord DB = EdgeObs.AtDef(DART::Edge("D", "B"), DART::ObsRecord{0,0}).wait();
    upcxx::barrier();
    DART::ObsRecord DC = EdgeObs.AtDef(DART::Edge("D", "C"), DART::ObsRecord{0,0}).wait();
    upcxx::barrier();
    DART::ObsRecord BA = EdgeObs.AtDef(DART::Edge("B", "A"), DART::ObsRecord{0,0}).wait();
    upcxx::barrier();
    DART::ObsRecord CA = EdgeObs.AtDef(DART::Edge("C", "A"), DART::ObsRecord{0,0}).wait();
    upcxx::barrier();
    
    if(DB.SameCount != 1 || DB.ChangeCount != 0){
        LogMsg("Rank " +
                std::to_string(upcxx::rank_me()) +
                " expected DB.SameCount = 1 and DB.ChangeCount = 0, but got: " +
                std::to_string(DB.SameCount) + ", " + std::to_string(DB.ChangeCount));
        return false;
    }
    if(DC.SameCount != 1 || DC.ChangeCount != 0){
        LogMsg("Rank " +
                std::to_string(upcxx::rank_me()) +
                " expected DC.SameCount = 1 and DC.ChangeCount = 0, but got: " +
                std::to_string(DC.SameCount) + ", " + std::to_string(DC.ChangeCount));
        return false;
    }
    if(BA.SameCount != 1 || BA.ChangeCount != 0){
        LogMsg("Rank " +
                std::to_string(upcxx::rank_me()) +
                " expected BA.SameCount = 1 and BA.ChangeCount = 0, but got: " +
                std::to_string(BA.SameCount) + ", " + std::to_string(BA.ChangeCount));
        return false;
    }
    if(CA.SameCount != 1 || CA.ChangeCount != 0){
        LogMsg("Rank " +
                std::to_string(upcxx::rank_me()) +
                " expected CA.SameCount = 1 and CA.ChangeCount = 0, but got: " +
                std::to_string(CA.SameCount) + ", " + std::to_string(CA.ChangeCount));
        return false;
    }
    return true;
}

bool TestCentrality(){
    DART::Network Net;
    Net.AddNode("A");
    Net.AddNode("B");
    Net.AddNode("C");
    Net.AddNode("D");
    Net.AddNode("E");
    Net.AddNode("F");
    Net.AddNode("G");
    Net.AddEdge("A", "B");
    Net.AddEdge("B", "C");
    Net.AddEdge("B", "D");
    Net.AddEdge("D", "E");
    Net.AddEdge("E", "F");
    Net.AddEdge("E", "G");

    DART::AsyncMap<std::string, double> Centrality;
    Centrality.Activate();

    // Compute centrality for all nodes in the network using AsyncTaskQueue
    const std::vector<std::string>& Nodes = Net.GetNodeVector();
    size_t TaskCount = Nodes.size();
    DART::AsyncTaskQueue Tasks(0, TaskCount);

    upcxx::barrier();
    auto RootFuture = upcxx::make_future();
    while(true){
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= TaskCount) break;

        std::string Source = Nodes[MyTask];
        DART::DAG NodeDAG = DART::BFS(Net, Source);

        for(size_t j = MyTask + 1; j < TaskCount; j++){
            std::string Target = Nodes[j];
            std::unordered_map<std::string, double> CentrTerm = DART::ComputeCentrTerm(NodeDAG,
                    Source, Target);
            for(const auto& [Node, Centr] : CentrTerm){
                RootFuture = upcxx::when_all(RootFuture, Centrality.Inc(Node, Centr));
            }
        }
    }
    RootFuture.wait();
    Tasks.Deactivate();
    upcxx::barrier();

    std::unordered_map<std::string, double> CollapsedCentrality = Centrality.Collapse();
    if(upcxx::rank_me() == 0){
        for(const auto& [Node, Centr] : CollapsedCentrality){
            LogMsg("Centrality(" + Node + ") = " + std::to_string(Centr));
        }
    }

    upcxx::barrier();
    return true;
}

bool TestPermuteExpr(){
    DART::ExprMap ExprA;
    DART::ExprMap ExprB;

    ExprA["A"] = {1.0, 2.0, 3.0};
    ExprA["B"] = {4.0, 5.0};
    ExprA["C"] = {7.0, 8.0, 9.0, 10.0};

    ExprB["A"] = {4.0, 5.0};
    ExprB["B"] = {6.0, 7.0, 8.0};
    ExprB["C"] = {11.0};

    auto SortedCombined = [](const std::vector<double>& VA, const std::vector<double>& VB){
        std::vector<double> Combined(VA.begin(), VA.end());
        Combined.insert(Combined.end(), VB.begin(), VB.end());
        std::sort(Combined.begin(), Combined.end());
        return Combined;
    };

    std::unordered_map<std::string, size_t> OrigSizeA, OrigSizeB;
    std::unordered_map<std::string, std::vector<double>> OrigSorted;
    for(const auto& [Key, Vec] : ExprA){
        OrigSizeA[Key] = Vec.size();
        OrigSizeB[Key] = ExprB.at(Key).size();
        OrigSorted[Key] = SortedCombined(Vec, ExprB.at(Key));
    }

    RNG Rand(42);
    DART::PermuteExpr(ExprA, ExprB, Rand);

    for(const auto& [Key, Vec] : ExprA){
        if(Vec.size() != OrigSizeA.at(Key)){
            LogMsg("PermuteExpr changed ExprA vector size for key " + Key);
            return false;
        }
        if(ExprB.at(Key).size() != OrigSizeB.at(Key)){
            LogMsg("PermuteExpr changed ExprB vector size for key " + Key);
            return false;
        }
        std::vector<double> AfterSorted = SortedCombined(Vec, ExprB.at(Key));
        if(AfterSorted != OrigSorted.at(Key)){
            LogMsg("PermuteExpr changed the combined value set for key " + Key);
            return false;
        }
    }

    return true;
}

int main(){
    upcxx::init();
    bool Result;

    Result = TestComputeDeltas();
    upcxx::barrier();

    for(upcxx::intrank_t i = 0; i < upcxx::rank_n(); i++){
        if(upcxx::rank_me() == i){
            ReportResult(Result, "TestComputeDeltas()_"+std::to_string(i));
        }
        upcxx::barrier();
    }

    if(upcxx::rank_me() == 0){
        ReportResult(TestBFS(),"TestBFS()");
        ReportResult(TestPermuteExpr(), "TestPermuteExpr()");
    }

    upcxx::barrier();
    Result = TestCountObservations();
    for(upcxx::intrank_t i = 0; i < upcxx::rank_n(); i++){
        if(upcxx::rank_me() == i){
            ReportResult(Result, "TestCountObservations()_"+std::to_string(i));
        }
        upcxx::barrier();
    }

    upcxx::barrier();
    Result = TestCentrality();
    for(upcxx::intrank_t i = 0; i < upcxx::rank_n(); i++){
        if(upcxx::rank_me() == i){
            ReportResult(Result, "TestCentrality()_"+std::to_string(i));
        }
        upcxx::barrier();
    }

    upcxx::finalize();
    return 0;
}
