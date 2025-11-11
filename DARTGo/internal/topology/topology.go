package topology

import (
	"errors"
)

type Node struct {
	Name string
}

func NewNode(name string) *Node {
	return &Node{Name: name}
}

//helpful alias
type SetOfNodes map[Node]struct{}

type Network struct {
	Nodes   []Node
	Adj     map[Node]SetOfNodes
	NodeSet SetOfNodes
	NameToNodeAddr map[string]*Node
	EdgeCount int
}

func NewNetwork() *Network {
	return &Network{Adj: make(map[Node]SetOfNodes),
		NodeSet: make(map[Node]struct{}),
		NameToNodeAddr: make(map[string]*Node),
	}
}

func (n *Network) HasNode(name string) bool {
	_, exists := n.NameToNodeAddr[name]
	return exists
}

func (n *Network) Clear() {
	n.Nodes = make([]Node, 0)
	n.Adj = make(map[Node]SetOfNodes)
	n.NodeSet = make(map[Node]struct{})
	n.NameToNodeAddr = make(map[string]*Node)
}

func (n *Network) AddNode(name string) error {
	if n.HasNode(name) {
		return errors.New("added duplicate node")
	}

	node := NewNode(name)
	n.Nodes = append(n.Nodes, *node)
	n.Adj[*node] = make(map[Node]struct{})
	n.NodeSet[*node] = struct{}{}
	n.NameToNodeAddr[name] = &n.Nodes[len(n.Nodes)-1]

	return nil
}

func (n *Network) AddEdge(nameA string, nameB string) error {
	if(!n.HasNode(nameA)){
		return errors.New("cannot add edge with missing node " + nameA)
	}
	if(!n.HasNode(nameB)){
		return errors.New("cannot add edge with missing node " + nameB)
	}
	if(n.HasEdge(nameA, nameB)){
		return errors.New("added duplicate edge")
	}

	nodeA := n.NameToNodeAddr[nameA]
	nodeB := n.NameToNodeAddr[nameB]
	n.Adj[*nodeA][*nodeB] = struct{}{}
	n.Adj[*nodeB][*nodeA] = struct{}{}
	n.EdgeCount++
	return nil
}

func (n *Network) HasEdge(nameA, nameB string) bool {
	if(!n.HasNode(nameA) || !n.HasNode(nameB)){
		return false
	}
	nodeA := n.NameToNodeAddr[nameA]
	nodeB := n.NameToNodeAddr[nameB]
	_, hasA := n.Adj[*nodeA][*nodeB]
	_, hasB := n.Adj[*nodeB][*nodeA]
	if(hasA && hasB){
		return true;
	}
	return false
}

func (n *Network) GetNodeCount() int {
	return len(n.Nodes)
}

func (n *Network) GetEdgeCount() int {
	return n.EdgeCount
}



