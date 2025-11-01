package algorithm

import (
	"errors"
	topo "github.com/KirtusLeyba/DART/DARTGo/internal/topology"
)

type EdgeKey struct {
	NameA, NameB string
}

func NewEdgeKey(nameA, nameB string) *EdgeKey {

	var firstName string
	var secondName string

	if nameA < nameB {
		firstName = nameA
		secondName = nameB
	} else {
		firstName = nameB
		secondName = nameA
	}

	return &EdgeKey{NameA: firstName,
		NameB: secondName,
	}
}

//useful alias
type DAG map[topo.Node][]topo.Node

func popNode(nodeList *[]topo.Node) (topo.Node, error) {
	if(len(*nodeList) == 0){
		return topo.Node{}, errors.New("cannot pop from an empty node list")
	}
	first := (*nodeList)[0]
	if(len(*nodeList) > 1){
		*nodeList = (*nodeList)[1:]
	} else {
		*nodeList = make([]topo.Node, 0)
	}
	return first, nil
}

//Run BFS on a graph starting from the source node
//and return the result as a DAG
func BFS(graph *topo.Network, source string) (DAG, error) {

	if !graph.HasNode(source){
		return nil, errors.New("tried to run BFS on non-existant node")
	}

	dag := make(DAG)
	sourceNode := graph.NameToNodeAddr[source]

	var dist map[topo.Node]int = make(map[topo.Node]int)
	dist[*sourceNode] = 0
	var visited topo.SetOfNodes = make(topo.SetOfNodes)
	visited[*sourceNode] = struct{}{}
	for _, node := range graph.Nodes{
		dist[node] = len(graph.Nodes)
		dag[node] = make([]topo.Node, 0)
	}

	var frontier []topo.Node
	frontier = append(frontier, *sourceNode)
	for len(frontier) > 0 {
		//pop from the frontier to get the current node
		current, err := popNode(&frontier)
		if(err != nil){
			panic(err)
		}

		//expand the current node, adding new nodes to the frontier
		//
		//If this is the first time visiting the node, add it to the
		//frontier
		nbrs := graph.Adj[current]
		for nbr := range(nbrs){
			_, seen := visited[nbr]
			if(seen && dist[nbr] == dist[current] + 1){
				dag[nbr] = append(dag[nbr], current)
			}
			if(!seen){
				dag[nbr] = append(dag[nbr], current)
				dist[nbr] = dist[current] + 1
				frontier = append(frontier, nbr)
				visited[nbr] = struct{}{}
			}
		}

	}

	return dag, nil
}

type ObserveEdgesParams struct{
	PairChanges, PairSames map[EdgeKey]int
	Graph *topo.Network
}

func ObserveEdges(params ObserveEdgesParams) map[EdgeKey]int {
	return nil
}
