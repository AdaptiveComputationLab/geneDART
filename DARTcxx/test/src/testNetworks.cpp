#include "networks.hpp"
#include <array>
#include <algorithm>
#include "testing.hpp"

bool TestEdges(){
    
    DART::Edge e1{"A", "B"};
    DART::Edge e2{"G", "A"};
    if(e1 == e2){
        LogMsg("different edges are equal");
        return false;
    }

    std::size_t h1 = std::hash<DART::Edge>()(e1);
    std::size_t h2 = std::hash<DART::Edge>()(e2);
    if(h1 == h2){
        LogMsg("the hashes of two different edges are equal");
        return false;
    }

    e1 = DART::Edge("A", "B");
    e2 = DART::Edge("B", "A");
    if(!(e1 == e2)){
        LogMsg("two edges with the same nodes are not equal");
        return false;
    }

    h1 = std::hash<DART::Edge>()(e1);
    h2 = std::hash<DART::Edge>()(e2);
    if(h1 != h2){
        LogMsg("the hashes of two equal edges are not equal");
        return false;
    }
 
    return true;
}

bool TestNetworks(){
    DART::Network Net;
    Net.AddNode("A");
    if(!Net.HasNode("A")){
        LogMsg("expected Net.HasNode(A) to return true, but returned false");
        return false;
    }

    if(Net.HasNode("B")){
        LogMsg("expected Net.HasNode(B) to return false, but returned true");
        return false;
    }

    // A----B----C
    Net.AddNode("B");
    Net.AddNode("C");
    Net.AddEdge("A", "B");
    Net.AddEdge("B", "C");

    if(!Net.HasEdge("A", "B")){
        LogMsg("expected Net.HasEdge(A,B) to return true, but returned false");
        return false;
    }
    if(Net.HasEdge("A", "C")){
        LogMsg("expected Net.HasEdge(A,C) to return false, but returned true");
        return false;
    }

    std::array<std::string, 3> TestNodes = {"A", "B", "C"};
    auto NodeVec = Net.GetNodeVector();
    for(const auto& NodeName : NodeVec){
        if(std::find(NodeVec.begin(),
                    NodeVec.end(),
                    NodeName) == NodeVec.end()){
            LogMsg("expected to find node " + NodeName + " in NodeVec");
            return false;
        }
    }

    std::array<DART::Edge, 2> TestEdges = {DART::Edge("A", "B"), DART::Edge("B", "C")};
    for(const auto& NodePair : TestEdges){
        auto N1 = Net.GetNeighbors(NodePair.NodeA);
        auto N2 = Net.GetNeighbors(NodePair.NodeB);
        if(N1.find(NodePair.NodeB) == N1.end()){
            LogMsg("expected to find " + NodePair.NodeB + " as a neighbor of " + NodePair.NodeA);
            return false;
        }
        if(N2.find(NodePair.NodeA) == N2.end()){
            LogMsg("expected to find " + NodePair.NodeA + " as a neighbor of " + NodePair.NodeB);
            return false;
        }
    }



    return true;
}

int main(int argc, char** argv){
    auto Result = TestEdges();
    std::cout << "TestEdges() Result = " << ResultString(Result) << std::endl;
    Result = TestNetworks();
    std::cout << "TestNetworks() Result = " << ResultString(Result) << std::endl;
    return 0;
}
