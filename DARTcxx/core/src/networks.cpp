#include "networks.hpp"
#include <ranges>
#include <cassert>
#include <stdexcept>

bool NodeSetContains(const DART::NodeSet& NSet, const std::string& NodeName){
    return (NSet.find(NodeName) != NSet.end());
}

void DART::Network::Clear(){
    //clear the network data, which also
    //calls the destructors for the data objects
    //which in this case is just the sets for neighbor sets
    m_Nodes.clear();
    m_NodeVector.clear();
    m_Adjacencies.clear();
}

bool DART::Network::HasNode(const std::string& NodeName) const {
    if( m_Nodes.find(NodeName) != m_Nodes.end()){
        return true;
    }
    return false;
}

bool DART::Network::HasEdge(const std::string& NodeAName,
                            const std::string& NodeBName) const {
    if(!HasNode(NodeAName) || !HasNode(NodeBName)){
        return false;
    }

    //The network class represents an undirected network,
    //so we should never reach this point if node A is a neighbor of node B
    //but node B is not a neighbor of node A
    assert(NodeSetContains(GetNeighbors(NodeAName), NodeBName) ==
            NodeSetContains(GetNeighbors(NodeBName), NodeAName));

    DART::NodeSet Neighbors = GetNeighbors(NodeAName);
    if(!NodeSetContains(Neighbors, NodeBName)){
        return false;
    }
    return true;
}

void DART::Network::AddNode(const std::string& NodeName){
    if(HasNode(NodeName)){
        throw std::invalid_argument("tried to add duplicate node");
    }
    m_Nodes.insert(NodeName);
    m_NodeVector.push_back(NodeName);
    m_Adjacencies[NodeName] = DART::NodeSet{};
}

void DART::Network::AddNodeIfMissing(const std::string& NodeName){
   if(!HasNode(NodeName)){
       m_Nodes.insert(NodeName);
       m_NodeVector.push_back(NodeName);
       m_Adjacencies[NodeName] = DART::NodeSet{};
   }
}

void DART::Network::AddEdge(const std::string& NodeAName,
                            const std::string& NodeBName){
    if(!HasNode(NodeAName) || !HasNode(NodeBName)){
        throw std::invalid_argument("tried to add an edge between nonexistent nodes");
    }
    if(HasEdge(NodeAName, NodeBName)){
        throw std::invalid_argument("tried to add duplicate edge");
    }

    m_Adjacencies[NodeAName].insert(NodeBName);
    m_Adjacencies[NodeBName].insert(NodeAName);
}

std::vector<std::string> DART::Network::GetNodeVector() const {
    return m_NodeVector;
}

std::vector<DART::Edge> DART::Network::GetEdgeVector() const {
    std::vector<DART::Edge> Result;
    for(size_t i = 0; i < m_NodeVector.size(); i++){
        for(size_t j = i+1; j < m_NodeVector.size(); j++){
            if(HasEdge(m_NodeVector[i], m_NodeVector[j]))
                Result.emplace_back(m_NodeVector[i], m_NodeVector[j]);
        }
    }
    return Result;
}

const DART::NodeSet& DART::Network::GetNeighbors(const std::string& NodeName) const {
    if(!HasNode(NodeName)){
        throw std::invalid_argument("tried to get neighbors for a nonexistent node");
    }
    return m_Adjacencies.at(NodeName);
}

// begin NodeTable functions

const std::vector<std::string>& DART::NodeTable::ViewNodeNames() const {
    return m_NodeNames;
}
std::expected<uint32_t, DART::NtError> DART::NodeTable::LookupByName(
    const std::string& NodeName) const {
    if(!m_Locked){
        return std::unexpected(DART::NtError::UNLOCKED);
    }
    if(m_NameToId.find(NodeName) == m_NameToId.end()){
        return std::unexpected(DART::NtError::MISSING);
    }
    return m_NameToId.at(NodeName);
}
std::expected<std::string, DART::NtError> DART::NodeTable::LookupById(
    uint32_t Id) const {
    if(!m_Locked){
        return std::unexpected(DART::NtError::UNLOCKED);
    }
    if(m_NodeNames.size() <= Id){
        return std::unexpected(DART::NtError::MISSING);
    }
    return m_NodeNames[Id];
}
std::expected<bool, DART::NtError> DART::NodeTable::Insert(const std::string& NodeName){
    if(m_Locked){
        return std::unexpected(DART::NtError::LOCKED);
    }
    if(m_NameToId.find(NodeName) != m_NameToId.end()){
        return std::unexpected(DART::NtError::DUPLICATE);
    }
    m_NodeNames.push_back(NodeName);
    m_NameToId.insert({NodeName, 0});
    return true;
}
std::expected<bool, DART::NtError> DART::NodeTable::Lock(){
    if(m_Locked){
        return std::unexpected(DART::NtError::LOCKED);
    }

    std::ranges::sort(m_NodeNames);
    for(const auto& [Idx, Name] : std::ranges::views::enumerate(m_NodeNames)){
        m_NameToId[Name] = Idx;
    }

    m_Locked = true;
    return m_Locked;
}

// end   NodeTable functions
