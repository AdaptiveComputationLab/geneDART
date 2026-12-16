#pragma once
#include <vector>
#include <string>
#include <upcxx/upcxx.hpp>
#include <unordered_map>
#include <unordered_set>
#include <expected>

namespace DART {

    enum class NtError {
        UNLOCKED,
        LOCKED,
        DUPLICATE,
        MISSING
    };
    class NodeTable {
        public:
        const std::vector<std::string>&     ViewNodeNames() const;
        std::expected<uint32_t, NtError>    LookupByName(const std::string& NodeName) const;
        std::expected<std::string, NtError> LookupById(uint32_t NodeId) const;
        std::expected<bool, NtError>        Insert(const std::string& NodeName);
        std::expected<bool, NtError>        Lock();
        private:
        bool                                      m_Locked;
        std::vector<std::string>                  m_NodeNames;
        std::unordered_map<std::string, uint32_t> m_NameToId;
    };

    struct Edge {
        std::string NodeA;
        std::string NodeB;
        bool operator==(const Edge& other) const{
            return((NodeA == other.NodeA && NodeB == other.NodeB));
        }
        Edge(std::string n1, std::string n2){
            if(n1 < n2){
                NodeA = n1;
                NodeB = n2;
            } else {
                NodeA = n2;
                NodeB = n1;
            }
        }
        UPCXX_SERIALIZED_VALUES(NodeA, NodeB);
    };

    typedef std::unordered_set<std::string> NodeSet;
    typedef std::unordered_map<std::string, NodeSet> AdjMap;

    class Network {
        public:
            void Clear();
            bool HasNode(const std::string& NodeName) const;
            bool HasEdge(const std::string& NodeAName,
                         const std::string& NodeBName) const;
            void AddNode(const std::string& NodeName);
            void AddNodeIfMissing(const std::string& NodeName);
            void AddEdge(const std::string& NodeAName,
                         const std::string& NodeBName);
            std::vector<std::string> GetNodeVector() const;
            std::vector<Edge> GetEdgeVector() const;
            const NodeSet& GetNeighbors(const std::string& NodeName) const;

        private:
            NodeSet m_Nodes;
            std::vector<std::string> m_NodeVector;
            AdjMap m_Adjacencies;
    };

}

//std specialization hash functions
template<>
struct std::hash<DART::Edge> {
    std::size_t operator()(const DART::Edge& e) const{
        std::size_t hA = std::hash<std::string>()(e.NodeA);
        std::size_t hB = std::hash<std::string>()(e.NodeB);
        return hA ^ (hB << 1);
    }
};
