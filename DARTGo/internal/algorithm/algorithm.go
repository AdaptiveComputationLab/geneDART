package algorithm

import (
	"errors"
	"log"
	"math"
	"os"
	"strconv"
	"sync"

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

func (e EdgeKey) String() string {
	return e.NameA + e.NameB
}

// useful alias
type DAG map[topo.Node][]topo.Node

func popNode(nodeList *[]topo.Node) (topo.Node, error) {
	if len(*nodeList) == 0 {
		return topo.Node{}, errors.New("cannot pop from an empty node list")
	}
	first := (*nodeList)[0]
	if len(*nodeList) > 1 {
		*nodeList = (*nodeList)[1:]
	} else {
		*nodeList = make([]topo.Node, 0)
	}
	return first, nil
}

// Run BFS on a graph starting from the source node
// and return the result as a DAG
func BFS(graph *topo.Network, source string) (DAG, error) {

	if !graph.HasNode(source) {
		return nil, errors.New("tried to run BFS on non-existant node")
	}

	dag := make(DAG)
	sourceNode := graph.NameToNodeAddr[source]

	var dist map[topo.Node]int = make(map[topo.Node]int)
	dist[*sourceNode] = 0
	var visited topo.SetOfNodes = make(topo.SetOfNodes)
	visited[*sourceNode] = struct{}{}
	for _, node := range graph.Nodes {
		dist[node] = len(graph.Nodes)
		dag[node] = make([]topo.Node, 0)
	}

	var frontier []topo.Node
	frontier = append(frontier, *sourceNode)
	for len(frontier) > 0 {
		//pop from the frontier to get the current node
		current, err := popNode(&frontier)
		if err != nil {
			panic(err)
		}

		//expand the current node, adding new nodes to the frontier
		//
		//If this is the first time visiting the node, add it to the
		//frontier
		nbrs := graph.Adj[current]
		for nbr := range nbrs {
			_, seen := visited[nbr]
			if seen && dist[nbr] == dist[current]+1 {
				dag[nbr] = append(dag[nbr], current)
			}
			if !seen {
				dag[nbr] = append(dag[nbr], current)
				dist[nbr] = dist[current] + 1
				frontier = append(frontier, nbr)
				visited[nbr] = struct{}{}
			}
		}

	}

	return dag, nil
}

func getReachableNodes(dag DAG) []topo.Node {
	var reachable []topo.Node
	for node, prevList := range dag {
		if len(prevList) != 0 {
			reachable = append(reachable, node)
		}
	}
	return reachable
}

type ObserveEdgesParams struct {
	PairChanges, PairSames map[EdgeKey]int
	Graph                  *topo.Network
}

func traversePaths(tgt, src topo.Node, dag DAG, change, same *map[EdgeKey]int, changeAmt, sameAmt int, m *sync.Mutex) {
	//base case
	if src.Name == tgt.Name {
		return
	}

	//recursive step
	for _, prev := range dag[tgt] {
		edgek := NewEdgeKey(tgt.Name, prev.Name)
		m.Lock()
		(*change)[*edgek] += changeAmt
		(*same)[*edgek] += sameAmt
		m.Unlock()
		traversePaths(prev, src, dag, change, same, changeAmt, sameAmt, m)
	}
}

func ObserveEdges(params ObserveEdgesParams) (map[EdgeKey]int, map[EdgeKey]int) {

	var wg sync.WaitGroup
	var m sync.Mutex
	change := make(map[EdgeKey]int)
	same := make(map[EdgeKey]int)

	//get the BFS DAG for each node
	for _, source := range params.Graph.Nodes {
		task := func() {
			dag, err := BFS(params.Graph, source.Name)
			if err != nil {
				panic(err)
			}
			reachableNodes := getReachableNodes(dag)
			for _, tgt := range reachableNodes {
				if tgt.Name == source.Name {
					continue
				}
				changeAmt := params.PairChanges[*NewEdgeKey(source.Name, tgt.Name)]
				sameAmt := params.PairSames[*NewEdgeKey(source.Name, tgt.Name)]
				traversePaths(tgt, source, dag, &change, &same, changeAmt, sameAmt, &m)
			}
		}
		wg.Go(task)
	}
	wg.Wait()

	return change, same
}

func GetEdgeRecords(change, same map[EdgeKey]int) map[[2]int]int {
	var wg sync.WaitGroup
	var m sync.Mutex

	records := make(map[[2]int]int)

	for edgek := range change {
		task := func() {
			var r [2]int = [2]int{change[edgek], change[edgek] + same[edgek]}
			m.Lock()
			records[r]++
			m.Unlock()
		}
		wg.Go(task)
	}
	wg.Wait()

	return records
}

func checkErr(err *error) {
	if *err != nil {
		log.Fatal(*err)
	}
}

func WriteEdgeRecords(records map[[2]int]int, fname string) {

	//get a slice of records to go through loop in the same order
	var recordSlice [][2]int = make([][2]int, 0)
	for record := range records {
		recordSlice = append(recordSlice, record)
	}

	//write the node positions to a json file to use with STAN
	fp, err := os.Create(fname)
	checkErr(&err)
	defer fp.Close()

	_, err = fp.WriteString("{\"c\": " + strconv.FormatInt(int64(len(recordSlice)), 10))
	checkErr(&err)
	_, err = fp.WriteString(", \"X\": [")
	checkErr(&err)
	fp.Sync()
	for i, record := range recordSlice {
		_, err = fp.WriteString(strconv.FormatInt(int64(record[0]), 10))
		checkErr(&err)
		if i < len(recordSlice)-1 {
			_, err = fp.WriteString(",")
			checkErr(&err)
		} else {
			_, err = fp.WriteString("], \"N\" : [")
			checkErr(&err)
		}
	}
	for i, record := range recordSlice {
		_, err = fp.WriteString(strconv.FormatInt(int64(record[0]+record[1]), 10))
		checkErr(&err)
		if i < len(recordSlice)-1 {
			_, err = fp.WriteString(",")
			checkErr(&err)
		} else {
			_, err = fp.WriteString("], \"Y\" : [")
			checkErr(&err)
		}
	}
	for i, record := range recordSlice {
		_, err = fp.WriteString(strconv.FormatInt(int64(records[record]), 10))
		checkErr(&err)
		if i < len(recordSlice)-1 {
			_, err = fp.WriteString(",")
			checkErr(&err)
		} else {
			_, err = fp.WriteString("]}")
			checkErr(&err)
		}
	}
}


func sliceMean(vec []float64) (float64, error){
	if(len(vec) == 0){
		return 0.0, errors.New("tried to get the mean of a lenth 0 slice")
	}
	total := 0.0
	for _, val := range vec{
		total += val
	}
	return total/float64(len(vec)), nil
}

func ComputeDeltasFromExpression(phenoA, phenoB map[topo.Node][]float64, nodes []topo.Node) (map[EdgeKey]float64, error) {
	var wg sync.WaitGroup
	var m sync.Mutex

	numNodes := len(phenoA)
	if(len(phenoB) != numNodes){
		return nil, errors.New("phenoA and phenoB maps must have matching numbers of nodes")
	}
	var deltas map[EdgeKey]float64 = make(map[EdgeKey]float64)

	for i := range numNodes {
		task := func(){
			nodeI := nodes[i]
			for j := i+1; j < numNodes; j++{
				nodeJ := nodes[j]
				aMeanI, err := sliceMean(phenoA[nodeI])
				checkErr(&err)
				aMeanJ, err := sliceMean(phenoA[nodeJ])
				checkErr(&err)
				bMeanI, err := sliceMean(phenoB[nodeI])
				checkErr(&err)
				bMeanJ, err := sliceMean(phenoB[nodeJ])
				checkErr(&err)

				var cA float64 = aMeanI - aMeanJ
				var cB float64 = bMeanI - bMeanJ
				var delta float64 = math.Abs(cA - cB)
				m.Lock()
				deltas[*NewEdgeKey(nodeI.Name, nodeJ.Name)] = delta
				m.Unlock()
			}
		}
		wg.Go(task)
	}
	wg.Wait()

	return deltas, nil
}
