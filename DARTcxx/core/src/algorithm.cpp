#include "algorithm.hpp"
#include "parallel.hpp"
#include <upcxx/future/when_all.hpp>

namespace DART {
    AsyncMap<Edge, double> ComputeDeltas(const ExprMap& ExprA,
            const ExprMap& ExprB,
            const std::vector<std::string>& NodeVector){
        size_t NumNodes = ExprA.size();

        if(NumNodes != ExprB.size()){
            throw std::invalid_argument("the provided expression maps have unequal numbers of nodes");
        }
        if(NumNodes != NodeVector.size()){
            throw std::invalid_argument("NumNodes does not match NodeVector size");
        }

        AsyncMap<Edge, double> Deltas;
        LinearDomain Domain(NumNodes);
        upcxx::future<> RootFuture = upcxx::make_future<>();

        for(size_t i = Domain.LocalOffset; i < Domain.LocalSize + Domain.LocalOffset; i++){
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
        return Deltas;
    }
}
