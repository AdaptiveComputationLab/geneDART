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
    
    DART::AsyncMap<DART::Edge, double> Deltas = DART::ComputeDeltas(ExprA,
            ExprB, NodeVector);

    
    double AB = Deltas.At(DART::Edge("A", "B")).wait();
    double AC = Deltas.At(DART::Edge("A", "C")).wait();
    if(AB > Eps){
        LogMsg("Rank " + std::to_string(upcxx::rank_me()) +
                " expected Deltas[{\"A\", \"B\"}] to be 0.0(eps) but got " +
                std::to_string(AB));
        return false;
    }
    if(std::abs(1.0 - AC) > Eps){
        LogMsg("Rank " + std::to_string(upcxx::rank_me()) +
                " expected Deltas[{\"A\", \"C\"}] to be 2.0(eps) but got " +
                std::to_string(AC));
        return false;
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
    }

    upcxx::finalize();
    return 0;
}
