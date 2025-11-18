#include "parallel.hpp"
DART::LinearDomain::LinearDomain(size_t _TotalSize){
    TotalSize = _TotalSize;
    upcxx::intrank_t RankN = upcxx::rank_n();
    upcxx::intrank_t RankMe = upcxx::rank_me();
    bool FinalRank = (RankMe == RankN - 1);

    size_t SizePerRank = TotalSize / RankN;
    size_t Rem = TotalSize % RankN;

    LocalOffset = SizePerRank*RankMe;
    LocalSize = SizePerRank;
    if(FinalRank) LocalSize += Rem;
}
