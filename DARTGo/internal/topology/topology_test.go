package topology

import (
	"testing"
)

func TestNetworkFuncs(t *testing.T) {
	n := NewNetwork()
	//test adding nodes
	var err error
	err = n.AddNode("A")
	if err != nil || !n.HasNode("A") {
		t.Errorf("failed to add unique node to network")
	}

	err = n.AddNode("B")
	if err != nil || !n.HasNode("B") {
		t.Errorf("failed to add unique node to network")
	}

	err = n.AddNode("C")
	if err != nil || !n.HasNode("C") {
		t.Errorf("failed to add unique node to network")
	}

	numNodes := len(n.Nodes)
	if numNodes != 3 {
		t.Errorf("len(n.Nodes) == %v, wanted 3", numNodes)
	}

	//test adding duplicate
	err = n.AddNode("A")
	if err == nil || len(n.Nodes) != 3 {
		t.Errorf("was not prevented from adding a duplicate node")
	}

	//test adding edges
	err = n.AddEdge("A", "B")
	if err != nil {
		t.Errorf("There was an error when adding an edge: %v", err)
	}
	if !n.HasEdge("A","B"){
		t.Errorf("n.HasEdge(\"A\", \"B\") == false, expected true")
	}

	//test clear
	n.Clear()
	numNodes = len(n.Nodes)
	numAdjKeys := len(n.Adj)
	nodeSetSize := len(n.NodeSet)
	if numNodes != 0 ||
		numAdjKeys != 0 ||
		nodeSetSize != 0 ||
		n.HasNode("A") {
		t.Errorf("network is not empty after n.Clear()")
	}
}
