#include <upcxx/upcxx.hpp>
#include "networks.hpp"
#include "parallel.hpp"
#include "testing.hpp"
#include "algorithm.hpp"

bool TestComputeDeltas(){
    const size_t NUMNODES = 5;
    const std::array<std::string, NUMNODES> NODENAMES = {"A", "B", "C", "D", "E"};
    const double Eps = 1e-12;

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
    
    DART::AsyncMap<DART::Edge, double> Deltas;
    Deltas.Activate();
    DART::ComputeDeltas(Deltas,
            ExprA,
            ExprB,
            NodeVector,
            true);
    upcxx::barrier();

    double AB = Deltas.At(DART::Edge("A", "B")).wait();
    upcxx::barrier();
    if(AB > Eps){
        LogMsg("Rank " + std::to_string(upcxx::rank_me()) +
                " expected Deltas[{\"A\", \"B\"}] to be 0.0(eps) but got " +
                std::to_string(AB));
        return false;
    }

    double AC = Deltas.At(DART::Edge("A", "C")).wait();
    upcxx::barrier();
    if(std::abs(1.0 - AC) > Eps){
        LogMsg("Rank " + std::to_string(upcxx::rank_me()) +
                " expected Deltas[{\"A\", \"C\"}] to be 2.0(eps) but got " +
                std::to_string(AC));
        return false;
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

    if(upcxx::rank_me() == 0){
        DART::CountObservations(PrevDAG,"D", RecordInc, EdgeObs).wait();
    }
    upcxx::barrier();

    //Stacking barriers here just so that if the test is run with a small
    //number of processors, deadlock is avoided by ranks getting user level progress
    DART::ObsRecord DB = EdgeObs.At(DART::Edge("D", "B")).wait();
    upcxx::barrier();
    DART::ObsRecord DC = EdgeObs.At(DART::Edge("D", "C")).wait();
    upcxx::barrier();
    DART::ObsRecord BA = EdgeObs.At(DART::Edge("B", "A")).wait();
    upcxx::barrier();
    DART::ObsRecord CA = EdgeObs.At(DART::Edge("C", "A")).wait();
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

    DART::AsyncMap<std::string, double> Centrality;
    Centrality.Activate();

    if(upcxx::rank_me() == 0){
        DART::NodeCentrality(PrevDAG, "D", Centrality).wait();
    }
    upcxx::barrier();

    if(upcxx::rank_me() == 0){
        double ACentr = Centrality.At("A").wait();
        double BCentr = Centrality.At("B").wait();
        double CCentr = Centrality.At("C").wait();
        double DCentr = Centrality.At("D").wait();
        std::cout << "cent(A) = " << ACentr << std::endl;
        std::cout << "cent(B) = " << BCentr << std::endl;
        std::cout << "cent(C) = " << CCentr << std::endl;
        std::cout << "cent(D) = " << DCentr << std::endl;
    }

    upcxx::barrier();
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
