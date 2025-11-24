#pragma once
#include <vector>
#include <string>
#include <upcxx/upcxx.hpp>
#include <unordered_map>
#include <unordered_set>

namespace DART {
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
