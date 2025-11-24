/**
 * This file includes various parallel data structures and
 * algorithms used by DART, primarily driven with UPC++ for
 * multiprocessing.
 */

#pragma once
#include <functional>
#include <upcxx/allocate.hpp>
#include <upcxx/backend_fwd.hpp>
#include <upcxx/upcxx.hpp>
#include <numeric>
#include <stdexcept>
#include <upcxx/upcxx.hpp>
#include <cmath>
#include <vector>
#include <cassert>
#include <type_traits>


namespace DART {
    /**
     * Helpful utility functions for interacting with the upper
     * triangular portion (minus the diagnonal) of a matrix.
     * Practically useful for undirected graphs with no self-edges.
     */

    //2D coordinate in a matrix
    struct Coord2D{
        int x = 0;
        int y = 0;
    };

    /**
     * Compute the 2D coordinate of the given index Idx
     * in the upper triangular portion of an N by N matrix
     */
    Coord2D inline ToCoord2D(int Idx, int N){

        int MaxIdx = N*(N - 1)/2;
        if(Idx < 0 || Idx >= MaxIdx){
            throw std::out_of_range("Idx is out of range of upper-triangular matrix");
        }

        double ND = static_cast<double>(N);
        double IdxD = static_cast<double>(Idx);
        double A = (ND - 1.0/2.0)*(ND - 1.0/2.0) - 2.0*IdxD;
        double ID = std::floor(ND - 1.0/2.0 - std::sqrt(A));
        int I = static_cast<int>(ID);
        int J = (1 + Idx + (2 - N)*I + (I*(I-1))/2);
        return Coord2D{J, I};
    }

    /**
     * Compute the 1D index from the given 2D coordinate XY
     * in the upper triangular portion of an N by N matrix
     */
    int inline ToIdx(int N, Coord2D XY){
        if(XY.y >= XY.x || XY.x < 1 || XY.x >= N){
            throw std::out_of_range("Coord2D is not within upper-triangular matrix");
        }
        return (XY.y-1 + (N - 2)*XY.x - (XY.x*(XY.x - 1))/2);
    }

    // Compute the mean of a vector of doubles
    double inline VectorMean(const std::vector<double>& A){
        return std::accumulate(A.begin(), A.end(), 0.0) / static_cast<double>(A.size());
    }

    template <typename K, typename V>
    using DistObjMap = upcxx::dist_object<std::unordered_map<K, V>>;

    template <typename K, typename V>
    class AsyncMap {
        private:
            DistObjMap<K,V> m_DistMap;
            int KeyToRank(const K& Key){
                return std::hash<K>{}(Key) % upcxx::rank_n();
            }
        public:

            AsyncMap() :
                m_DistMap(){}

            bool IsActive(){
                return m_DistMap.is_active();
            }
            void Activate(){
                m_DistMap.emplace(std::unordered_map<K, V>());
                m_DistMap.activate(upcxx::world());
                upcxx::barrier();
            }

            std::unordered_map<K, V> GetLocalMap() const {
                return (*m_DistMap);
            }

            upcxx::future<bool> Contains(const K& Key){
                int TargetRank = KeyToRank(Key);
                auto Work = [](DistObjMap<K, V>& r_Map, const K& r_Key) -> bool {
                    return r_Map->find(r_Key) != r_Map->end();
                };
                auto Future = upcxx::rpc(TargetRank, Work, m_DistMap, Key);
                return Future;
            }

            upcxx::future<> Insert(const K& Key, const V& Value){
                int TargetRank = KeyToRank(Key);
                auto Work = [](DistObjMap<K, V>& r_Map, const K& r_Key, const V& r_Value){
                    r_Map->insert({r_Key, r_Value});
                };
                auto Future = upcxx::rpc(TargetRank, Work, m_DistMap, Key, Value);
                return Future;
            }

            upcxx::future<V> At(const K& Key){
                int TargetRank = KeyToRank(Key);
                auto Work = [](DistObjMap<K, V>& r_Map, const K& r_Key) -> V {
                    return r_Map->at(r_Key);
                };
                auto Future = upcxx::rpc(TargetRank, Work, m_DistMap, Key);
                return Future;
            }


            upcxx::future<V> AtDef(const K& Key, const V& Def){
                int TargetRank = KeyToRank(Key);
                auto Work = [](DistObjMap<K, V>& r_Map, const K& r_Key, const V& r_Def) -> V {
                    if(r_Map->find(r_Key) == r_Map->end()) return r_Def;
                    return r_Map->at(r_Key);
                };
                auto Future = upcxx::rpc(TargetRank, Work, m_DistMap, Key, Def);
                return Future;
            }

            upcxx::future<> Inc(const K& Key, const V& IncValue){
                int TargetRank = KeyToRank(Key);
                auto Work = [](DistObjMap<K, V>& r_Map, const K& r_Key, const V& r_Value){
                    if(r_Map->find(r_Key) == r_Map->end()) r_Map->insert({r_Key, r_Value});
                    else (*r_Map)[r_Key] += r_Value;
                };
                auto Future = upcxx::rpc(TargetRank, Work, m_DistMap, Key, IncValue);
                return Future;
            }

            std::unordered_map<K, V> Collapse(){
                std::unordered_map<K, V> Result;
                if(upcxx::rank_me() == 0){
                    std::unordered_set<K> AllKeys;
                    auto RootFuture = upcxx::make_future();
                    auto Work = [](DistObjMap<K, V>& r_Map) -> std::vector<K> {
                        std::vector<K> r_Keys;
                        r_Keys.reserve(r_Map->size());
                        for(const auto& [Key, Value] : (*r_Map)){
                            r_Keys.push_back(Key);
                        }
                        return r_Keys;
                    };
                    for(int ri = 0; ri < upcxx::rank_n(); ri++){
                        auto Future = upcxx::rpc(ri, Work, m_DistMap).then(
                            [&AllKeys](std::vector<K> r_Keys){
                                for(const auto& r_Key : r_Keys)
                                    AllKeys.insert(r_Key);
                            });
                        RootFuture = upcxx::when_all(RootFuture, Future);
                    }
                    RootFuture.wait();

                    for(const auto& Key : AllKeys){
                        auto Val = At(Key).wait();
                        Result.insert({Key, Val});
                    }
                }
                upcxx::barrier();
                return Result;
            }

    };

    typedef upcxx::dist_object<upcxx::global_ptr<size_t>> DistObjSize;
    class AsyncTaskQueue {
        private:
            upcxx::intrank_t m_MasterRank;
            size_t m_TaskCount;
            DistObjSize m_Next;
        public:
            AsyncTaskQueue(upcxx::intrank_t MasterRank, size_t TaskCount)
                : m_MasterRank(MasterRank),
                  m_TaskCount(TaskCount),
                  m_Next({upcxx::new_<size_t>(0)}){}

            size_t MasterCheck() {
                if(upcxx::rank_me() != m_MasterRank){
                    throw std::runtime_error("only the master rank can \
                            locally check task progress");
                }
                return (*m_Next->local());
            }

            upcxx::future<size_t> RequestNext(){
                auto Work = [](DistObjSize& r_Next) -> size_t {
                    size_t* l_Next = r_Next->local();
                    size_t NextTaskIdx = *l_Next;
                    (*l_Next)++;
                    return NextTaskIdx;
                };
                auto Future = upcxx::rpc(m_MasterRank,
                                         Work,
                                         m_Next);
                return Future;
            }

            void Deactivate(){
                upcxx::delete_(*m_Next);
            }

    };

    struct LinearDomain {
        size_t TotalSize;
        size_t LocalSize;
        size_t LocalOffset;
        LinearDomain(size_t _TotalSize);
    };
}
