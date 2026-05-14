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
#include <fstream>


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
            std::function<int(const K&)> m_KeyToRankFunc;
            static int DefaultKeyToRank(const K& Key){
                return std::hash<K>{}(Key) % upcxx::rank_n();
            }
        public:

            AsyncMap() :
                m_DistMap(),
                m_KeyToRankFunc(DefaultKeyToRank){}

            AsyncMap(std::function<int(const K&)> KeyToRankFunc) :
                m_DistMap(),
                m_KeyToRankFunc(KeyToRankFunc){}

            int KeyToRank(const K& Key){
                return m_KeyToRankFunc(Key);
            }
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

            upcxx::future<> MultiInc(const int& TargetRank,
                    const std::unordered_map<K,V>& Data){
                auto Work = [](DistObjMap<K,V>& r_Map,
                        const std::unordered_map<K,V>& r_Data){
                    for(const auto& [Key, Val] : r_Data){
                        if(r_Map->find(Key) == r_Map->end()){
                            r_Map->insert({Key, Val});
                        } else {
                            (*r_Map)[Key] += Val;
                        }
                    }
                };
                return upcxx::rpc(TargetRank, Work, m_DistMap, Data);
            }

            std::unordered_map<K, V> Collapse(){

                typedef upcxx::dist_object<std::vector<K>> DistObjKeys;
                typedef upcxx::dist_object<std::vector<V>> DistObjValues;

                DistObjKeys DKeys({});
                DistObjValues DValues({});
                for(const auto& [Key, Value] : GetLocalMap() ){
                    DKeys->push_back(Key);
                    DValues->push_back(Value);
                }
                int RankN = upcxx::rank_n();
                double Ranks = static_cast<double>(RankN);
                int Rounds = static_cast<int>(ceil(log2(Ranks)));
                int Me = upcxx::rank_me();
                int Div = 2;
                int Offset = 1;
                for(int i = 0; i < Rounds; i++){
                    upcxx::barrier();
                    auto WorkKeys = [](const DistObjKeys& r_DKeys) -> std::vector<K> {
                        return *r_DKeys;
                    };
                    auto WorkVals = [](const DistObjValues& r_DVals) -> std::vector<V> {
                        return *r_DVals;
                    };
                    if(Me % Div == 0 && Me + Offset < RankN){
                        if(Me == 0){
                            std::cout << "[INFO]: Rank " << Me <<
                            " Got Data From " <<
                            Me + Offset << std::endl;
                        }
                        std::vector<K> OtherKeys = upcxx::rpc(Me + Offset, WorkKeys, DKeys).wait();
                        std::vector<V> OtherVals = upcxx::rpc(Me + Offset, WorkVals, DValues).wait();
                        for(int j = 0; j < OtherKeys.size(); j++){
                            DKeys->push_back(OtherKeys[j]);
                            DValues->push_back(OtherVals[j]);
                        }
                    }
                    Div *= 2;
                    Offset *= 2;
                }
                upcxx::barrier();
                std::unordered_map<K, V> result;
                if(upcxx::rank_me() != 0){
                    return result;
                }
                for(int i = 0; i < DKeys->size(); i++){
                    result[(*DKeys)[i]] = (*DValues)[i];
                }
                return result;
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

    template<typename K, typename V>
    class BufferedIncrementer{
        public:
            BufferedIncrementer(AsyncMap<K,V>& MapRef, const size_t& MaxSize) :
            m_MapRef(MapRef), m_MaxSize(MaxSize) {
                m_RootFuture = upcxx::make_future();
            }
            void Flush1(const int& TargetRank){
                if(m_BufferedIncs.find(TargetRank) == m_BufferedIncs.end()){
                    return;
                }
                if(m_BufferedIncs.at(TargetRank).size() == 0){
                    return;
                }
                m_RootFuture = upcxx::when_all(m_RootFuture,
                        m_MapRef.MultiInc(TargetRank, m_BufferedIncs.at(TargetRank)));
                m_BufferedIncs.at(TargetRank).clear();
            }
            void FlushAll(){
                for(const auto& [TargetRank, RankMap] : m_BufferedIncs){
                    Flush1(TargetRank);
                }
            }
            void Inc(const K& Key, const V& IncVal){
                int TargetRank = m_MapRef.KeyToRank(Key);
                if(m_BufferedIncs.find(TargetRank) == m_BufferedIncs.end()){
                    m_BufferedIncs.insert({TargetRank, std::unordered_map<K,V>{}});
                }
                auto& RankMap = m_BufferedIncs.at(TargetRank);
                if(RankMap.find(Key) == RankMap.end()){
                    RankMap.insert({Key, IncVal});
                } else {
                    RankMap[Key] += IncVal;
                }
                if(RankMap.size() > m_MaxSize){
                    Flush1(TargetRank);
                }
            }
            void Wait(){
                m_RootFuture.wait();
            }
        private:
            AsyncMap<K,V>& m_MapRef;
            size_t m_MaxSize;
            std::unordered_map<int, std::unordered_map<K, V>> m_BufferedIncs;
            upcxx::future<> m_RootFuture;
    };

    struct LinearDomain {
        size_t TotalSize;
        size_t LocalSize;
        size_t LocalOffset;
        LinearDomain(size_t _TotalSize);
    };

    //This is a function used for diagnostic purposes
    //to dump a map to disk when that map is distributed across ranks.
    //NOTE: This is not for AsyncMap, but just std::unordered_map.
    template<typename K, typename V>
    void WriteMapParallel(std::string FName,
                          const std::unordered_map<K, V>& Map,
                          std::function<std::string(const K&)> StringifyKey,
                          std::function<std::string(const V&)> StringifyVal){
        //Note: KL (2026-05-04) this can be made much more efficient,
        //      but it is mainly for diagnostic purposes so for simplicity
        //      each rank just writes to the file atomicly
        
        //Set up the file on rank 0
        if(upcxx::rank_me() == 0){
            std::ofstream CreateF(FName);
            CreateF.close();
        }
        upcxx::barrier();

        for(int Rank = 0; Rank < upcxx::rank_n(); Rank++){
            if(Rank == upcxx::rank_me()){
                std::ofstream WriteF(FName, std::ios::app);
                for(const auto& [Key, Val] : Map){
                    WriteF << StringifyKey(Key) << "," << StringifyVal(Val) << "\n";
                }
                WriteF.close();
            }
            upcxx::barrier();
        }
    }

}
