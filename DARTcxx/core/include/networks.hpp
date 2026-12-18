#pragma once
#include <vector>
#include <string>
#include <upcxx/upcxx.hpp>
#include <unordered_map>
#include <unordered_set>
#include <expected>
#include "darterror.hpp"

namespace DART {

    class NodeTable {
        public:
        const std::vector<std::string>&     ViewNodeNames() const;
        std::expected<uint32_t, Error>    LookupByName(const std::string& NodeName) const;
        std::expected<std::string, Error> LookupById(uint32_t NodeId) const;
        std::optional<Error>        Insert(const std::string& NodeName);
        std::optional<Error>        Lock();
        private:
        bool                                      m_Locked;
        std::vector<std::string>                  m_NodeNames;
        std::unordered_map<std::string, uint32_t> m_NameToId;
    };

    struct Edge {
        uint32_t    NodeAId;
        uint32_t    NodeBId;
        bool operator==(const Edge& other) const{
            return((NodeAId == other.NodeAId && NodeBId == other.NodeBId));
        }
        Edge(uint32_t n1, uint32_t n2){
            if(n1 < n2){
                NodeAId = n1;
                NodeBId = n2;
            } else {
                NodeAId = n2;
                NodeBId = n1;
            }
        }
        UPCXX_SERIALIZED_VALUES(NodeAId, NodeBId);
    };

    using NodeSet = std::unordered_set<uint32_t>;
    using AdjMap  = std::unordered_map<uint32_t, NodeSet>;

    class Network {
        public:
            void Clear();
            bool HasNode(uint32_t NodeId) const;
            bool HasEdge(uint32_t NodeAId,
                         uint32_t NodeBId) const;
            void AddNode(uint32_t NodeId);
            void AddNodeIfMissing(uint32_t NodeId);
            void AddEdge(uint32_t NodeAId,
                         uint32_t NodeBId);
            const std::vector<uint32_t>& ViewNodeVector() const;
            std::vector<Edge> BuildEdgeVector() const;
            const NodeSet& ViewNeighbors(uint32_t NodeId) const;

        private:
            NodeSet m_Nodes;
            std::vector<uint32_t> m_NodeVector;
            AdjMap m_Adjacencies;
    };

}

//std specialization hash functions
template<>
struct std::hash<DART::Edge> {
    std::size_t operator()(const DART::Edge& e) const{
        std::size_t hA = std::hash<uint32_t>()(e.NodeAId);
        std::size_t hB = std::hash<uint32_t>()(e.NodeBId);
        return hA ^ (hB << 1);
    }
};
