#include "networks.hpp"
#include <ranges>
#include <cassert>
#include <stdexcept>

bool NodeSetContains(const DART::NodeSet& NSet, uint32_t NodeId){
    return (NSet.find(NodeId) != NSet.end());
}

void DART::Network::Clear(){
    //clear the network data, which also
    //calls the destructors for the data objects
    //which in this case is just the sets for neighbor sets
    m_Nodes.clear();
    m_NodeVector.clear();
    m_Adjacencies.clear();
}

bool DART::Network::HasNode(uint32_t NodeId) const {
    if( m_Nodes.find(NodeId) != m_Nodes.end()){
        return true;
    }
    return false;
}

bool DART::Network::HasEdge(uint32_t NodeAId,
                            uint32_t NodeBId) const {
    if(!HasNode(NodeAId) || !HasNode(NodeBId)){
        return false;
    }

    //The network class represents an undirected network,
    //so we should never reach this point if node A is a neighbor of node B
    //but node B is not a neighbor of node A
    assert(NodeSetContains(ViewNeighbors(NodeAId), NodeBId) ==
            NodeSetContains(ViewNeighbors(NodeBId), NodeAId));

    DART::NodeSet Neighbors = ViewNeighbors(NodeAId);
    if(!NodeSetContains(Neighbors, NodeBId)){
        return false;
    }
    return true;
}

void DART::Network::AddNode(uint32_t NodeId){
    if(HasNode(NodeId)){
        throw std::invalid_argument("tried to add duplicate node");
    }
    m_Nodes.insert(NodeId);
    m_NodeVector.push_back(NodeId);
    m_Adjacencies[NodeId] = DART::NodeSet{};
}

void DART::Network::AddNodeIfMissing(uint32_t NodeId){
   if(!HasNode(NodeId)){
       m_Nodes.insert(NodeId);
       m_NodeVector.push_back(NodeId);
       m_Adjacencies[NodeId] = DART::NodeSet{};
   }
}

void DART::Network::AddEdge(uint32_t NodeAId,
                            uint32_t NodeBId){
    if(!HasNode(NodeAId) || !HasNode(NodeBId)){
        throw std::invalid_argument("tried to add an edge between nonexistent nodes");
    }
    if(HasEdge(NodeAId, NodeBId)){
        throw std::invalid_argument("tried to add duplicate edge");
    }

    m_Adjacencies[NodeAId].insert(NodeBId);
    m_Adjacencies[NodeBId].insert(NodeAId);
}

const std::vector<uint32_t>& DART::Network::ViewNodeVector() const {
    return m_NodeVector;
}

std::vector<DART::Edge> DART::Network::BuildEdgeVector() const {
    std::vector<DART::Edge> Result{};
    for(size_t i = 0; i < m_NodeVector.size(); i++){
        for(size_t j = i+1; j < m_NodeVector.size(); j++){
            if(HasEdge(m_NodeVector[i], m_NodeVector[j]))
                Result.emplace_back(m_NodeVector[i], m_NodeVector[j]);
        }
    }
    return Result;
}

const DART::NodeSet& DART::Network::ViewNeighbors(uint32_t NodeId) const {
    if(!HasNode(NodeId)){
        throw std::invalid_argument("tried to get neighbors for a nonexistent node");
    }
    return m_Adjacencies.at(NodeId);
}

// begin NodeTable functions
const std::vector<std::string>& DART::NodeTable::ViewNodeNames() const {
    return m_NodeNames;
}
std::expected<uint32_t, DART::Error> DART::NodeTable::LookupByName(
    const std::string& NodeName) const {
    if(!m_Locked){
        DART::Error Err{DART::ErrorType::NODETABLE, "tried to lookup before lock"};
        return std::unexpected(Err);
    }
    if(m_NameToId.find(NodeName) == m_NameToId.end()){
        DART::Error Err{DART::ErrorType::NODETABLE, "tried to lookup missing node"};
        return std::unexpected(Err);
    }
    return m_NameToId.at(NodeName);
}
std::expected<std::string, DART::Error> DART::NodeTable::LookupById(
    uint32_t Id) const {
    if(!m_Locked){
        DART::Error Err{DART::ErrorType::NODETABLE, "tried to lookup before lock"};
        return std::unexpected(Err);
    }
    if(m_NodeNames.size() <= Id){
        DART::Error Err{DART::ErrorType::NODETABLE, "tried to lookup missing node"};
        return std::unexpected(Err);
    }
    return m_NodeNames[Id];
}
std::optional<DART::Error> DART::NodeTable::Insert(const std::string& NodeName){
    if(m_Locked){
        DART::Error Err{DART::ErrorType::NODETABLE, "tried to insert into locked node table"};
        return Err;
    }
    if(m_NameToId.find(NodeName) != m_NameToId.end()){
        DART::Error Err{DART::ErrorType::NODETABLE, "tried to insert duplicate node"};
        return Err;
    }
    m_NodeNames.push_back(NodeName);
    m_NameToId.insert({NodeName, 0});
    return {};
}
std::optional<DART::Error> DART::NodeTable::Lock(){
    if(m_Locked){
        DART::Error Err{DART::ErrorType::NODETABLE, "tried double lock"};
        return Err;
    }
    std::ranges::sort(m_NodeNames);
    for(const auto& [Idx, Name] : std::ranges::views::enumerate(m_NodeNames)){
        m_NameToId[Name] = Idx;
    }

    m_Locked = true;
    return {};
}
// end   NodeTable functions
