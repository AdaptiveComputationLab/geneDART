package algorithm

import (
	"testing"
	topo "github.com/KirtusLeyba/DART/DARTGo/internal/topology"
	"fmt"
)

func nodeInSlice(node topo.Node, nodeSlice []topo.Node) bool{
	for _, n := range nodeSlice {
		if(n.Name == node.Name){
			return true
		}
	}
	return false
}

func TestBFS(t *testing.T) {
	n := topo.NewNetwork()
	n.AddNode("A")
	n.AddNode("B")
	n.AddNode("C")
	n.AddNode("D")
	n.AddNode("E")

	n.AddEdge("A", "B")
	n.AddEdge("A", "C")
	n.AddEdge("B", "D")
	n.AddEdge("C", "D")
	n.AddEdge("D", "E")

	dag, err := BFS(n, "A")
	if(err != nil){
		t.Errorf("BFS resulted in error: %v", err)
	}

	var reachableNodes []topo.Node
	for node := range dag{
		reachableNodes = append(reachableNodes, node)
	}
	if(!nodeInSlice(*topo.NewNode("A"), reachableNodes)){
		t.Errorf("A not reachable")
	}
	if(!nodeInSlice(*topo.NewNode("B"), reachableNodes)){
		t.Errorf("B not reachable")
	}
	if(!nodeInSlice(*topo.NewNode("C"), reachableNodes)){
		t.Errorf("C not reachable")
	}
	if(!nodeInSlice(*topo.NewNode("D"), reachableNodes)){
		t.Errorf("D not reachable")
	}
	if(!nodeInSlice(*topo.NewNode("E"), reachableNodes)){
		t.Errorf("E not reachable")
	}

	var correctPrev DAG = make(DAG)
	correctPrev[*topo.NewNode("A")] = make([]topo.Node, 0)
	correctPrev[*topo.NewNode("B")] = make([]topo.Node, 0)
	correctPrev[*topo.NewNode("B")] = append(correctPrev[*topo.NewNode("B")], *topo.NewNode("A"))
	correctPrev[*topo.NewNode("C")] = make([]topo.Node, 0)
	correctPrev[*topo.NewNode("C")] = append(correctPrev[*topo.NewNode("C")], *topo.NewNode("A"))
	correctPrev[*topo.NewNode("D")] = make([]topo.Node, 0)
	correctPrev[*topo.NewNode("D")] = append(correctPrev[*topo.NewNode("D")], *topo.NewNode("B"))
	correctPrev[*topo.NewNode("D")] = append(correctPrev[*topo.NewNode("D")], *topo.NewNode("C"))
	correctPrev[*topo.NewNode("E")] = make([]topo.Node, 0)
	correctPrev[*topo.NewNode("E")] = append(correctPrev[*topo.NewNode("E")], *topo.NewNode("D"))
	for _, node := range reachableNodes{
		prev := dag[node]
		for _, correct := range correctPrev[node]{
			if !nodeInSlice(correct, prev){
				t.Errorf("expected %v -> %v", node.Name, correct.Name)
			}
		}
	}
}

func TestObserveEdges(t *testing.T) {
	n := topo.NewNetwork()
	n.AddNode("A")
	n.AddNode("B")
	n.AddNode("C")
	n.AddNode("D")
	n.AddNode("E")

	n.AddEdge("A", "B")
	n.AddEdge("A", "C")
	n.AddEdge("B", "D")
	n.AddEdge("C", "D")
	n.AddEdge("D", "E")

	var params ObserveEdgesParams
	params.Graph = n
	params.PairChanges = make(map[EdgeKey]int)
	params.PairSames = make(map[EdgeKey]int)
	params.PairChanges[*NewEdgeKey("A", "E")] = 2
	params.PairChanges[*NewEdgeKey("B", "D")] = 1
	params.PairSames[*NewEdgeKey("A", "D")] = 3

	changeRecords, sameRecords := ObserveEdges(params)
	if(len(changeRecords) != 5){
		t.Errorf("expected 5 changeRecords, got %v", len(changeRecords))
	}
	if(len(sameRecords) != 5){
		t.Errorf("expected 5 sameRecords, got %v", len(sameRecords))
	}

	fmt.Printf("changeRecords:\n")
	for ek, count := range changeRecords{
		fmt.Printf("(%v) : %v\n", ek,count)
	}
	fmt.Printf("sameRecords:\n")
	for ek, count := range sameRecords{
		fmt.Printf("(%v) : %v\n", ek,count)
	}

}


