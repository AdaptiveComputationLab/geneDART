package algorithm

//TODO: Smarter synchronization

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
		// m.Lock()
		(*change)[*edgek] += changeAmt
		(*same)[*edgek] += sameAmt
		// m.Unlock()
		traversePaths(prev, src, dag, change, same, changeAmt, sameAmt, m)
	}
}

func ObserveEdges(params ObserveEdgesParams, verbose bool, maxWorkers int) (map[EdgeKey]int, map[EdgeKey]int) {

	var wg sync.WaitGroup
	var m sync.Mutex
	change := make(map[EdgeKey]int)
	same := make(map[EdgeKey]int)

	numNodes := len(params.Graph.Nodes)
	actualWorkers := maxWorkers
	if(numNodes < actualWorkers){
		actualWorkers = numNodes
	}
	queue := make(chan int, actualWorkers)
	task := func(wg *sync.WaitGroup, queue chan int){
		defer wg.Done()
		for i := range queue {
			if verbose && i % 100 == 0 {
				log.Printf("Observing edges progress: %v/%v\n", i, numNodes)
			}
			source := params.Graph.Nodes[i]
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
	}
	for range actualWorkers {
		wg.Add(1)
		go task(&wg, queue)
	}
	for i := range numNodes {
		queue <- i
	}
	close(queue)
	wg.Wait()
	return change, same
}

func centralityTraverse(tgt,
						src topo.Node,
						dag DAG,
						edgeCount *map[EdgeKey]int,
						nodeCount *map[topo.Node]int,
						m, n *sync.Mutex) {
	//add this node (endpoints included) to its path
	// n.Lock()
	(*nodeCount)[tgt]++
	// n.Unlock()

	//base case
	if src.Name == tgt.Name {
		return
	}

	//recursive step
	for _, prev := range dag[tgt] {
		edgek := NewEdgeKey(tgt.Name, prev.Name)
		// m.Lock()
		(*edgeCount)[*edgek]++
		// m.Unlock()
		centralityTraverse(prev, src, dag, edgeCount, nodeCount, m, n)
	}
}

func ComputeCentralities(net *topo.Network) (map[topo.Node]float64, map[EdgeKey]float64) {
	var wg sync.WaitGroup
	var m sync.Mutex
	var n sync.Mutex
	// var p sync.Mutex
	edgeToPathCount := make(map[EdgeKey]int)
	nodeToPathCount := make(map[topo.Node]int)
	edgeToCentr := make(map[EdgeKey]float64)
	nodeToCentr := make(map[topo.Node]float64)

	var totalPaths int = 0

	//get the BFS DAG for each node
	for _, source := range net.Nodes {
		task := func(){
			dag, err := BFS(net, source.Name)
			if err != nil {
				panic(err)
			}
			reachableNodes := getReachableNodes(dag)
			for _, tgt := range reachableNodes {
				if tgt.Name == source.Name {
					continue
				}
				centralityTraverse(tgt, source, dag, &edgeToPathCount, &nodeToPathCount, &m, &n)
				// p.Lock()
				totalPaths++
				// p.Unlock()
			}
		}
		wg.Go(task)
	}
	wg.Wait()

	for node, pathCount := range nodeToPathCount{
		nodeToCentr[node] = float64(pathCount) / float64(totalPaths)
	}
	for edgek, pathCount := range edgeToPathCount{
		edgeToCentr[edgek] = float64(pathCount) / float64(totalPaths)
	}
	return nodeToCentr, edgeToCentr
}

func GetEdgeRecords(change, same map[EdgeKey]int) map[[2]int]int {
	var wg sync.WaitGroup
	// var m sync.Mutex

	records := make(map[[2]int]int)

	for edgek := range change {
		task := func() {
			var r [2]int = [2]int{change[edgek], change[edgek] + same[edgek]}
			// m.Lock()
			records[r]++
			// m.Unlock()
		}
		wg.Go(task)
	}
	wg.Wait()

	return records
}

func WriteEdgeRecords(records map[[2]int]int, fname string) error {

	//get a slice of records to go through loop in the same order
	var recordSlice [][2]int = make([][2]int, 0)
	for record := range records {
		recordSlice = append(recordSlice, record)
	}

	//write the node positions to a json file to use with STAN
	fp, err := os.Create(fname)
	if(err != nil){
		return err
	}
	defer fp.Close()

	_, err = fp.WriteString("{\"c\": " + strconv.FormatInt(int64(len(recordSlice)), 10))
	if(err != nil){
		return err
	}
	_, err = fp.WriteString(", \"X\": [")
	if(err != nil){
		return err
	}
	fp.Sync()
	for i, record := range recordSlice {
		_, err = fp.WriteString(strconv.FormatInt(int64(record[0]), 10))
		if(err != nil){
			return err
		}
		if i < len(recordSlice)-1 {
			_, err = fp.WriteString(",")
			if(err != nil){
				return err
			}
		} else {
			_, err = fp.WriteString("], \"N\" : [")
			if(err != nil){
				return err
			}
		}
	}
	for i, record := range recordSlice {
		_, err = fp.WriteString(strconv.FormatInt(int64(record[0]+record[1]), 10))
		if(err != nil){
			return err
		}
		if i < len(recordSlice)-1 {
			_, err = fp.WriteString(",")
			if(err != nil){
				return err
			}
		} else {
			_, err = fp.WriteString("], \"Y\" : [")
			if(err != nil){
				return err
			}
		}
	}
	for i, record := range recordSlice {
		_, err = fp.WriteString(strconv.FormatInt(int64(records[record]), 10))
		if(err != nil){
			return err
		}
		if i < len(recordSlice)-1 {
			_, err = fp.WriteString(",")
			if(err != nil){
				return err
			}
		} else {
			_, err = fp.WriteString("]}")
			if(err != nil){
				return err
			}
		}
	}
	return nil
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

func ComputeDeltasFromExpression(phenoA, phenoB map[topo.Node][]float64,
								 nodes []topo.Node,
								 verbose bool, maxWorkers int) (error, map[EdgeKey]float64) {
	var wg sync.WaitGroup
	// var m sync.Mutex

	alen := len(phenoA)
	if(len(phenoB) != alen){
		return errors.New("phenoA and phenoB maps must have matching numbers of nodes"), nil
	}
	var deltas map[EdgeKey]float64 = make(map[EdgeKey]float64)

	numNodes := len(nodes)
	actualWorkers := maxWorkers
	if(numNodes < actualWorkers){
		actualWorkers = numNodes
	}

	queue := make(chan int, actualWorkers)
	task := func(wg *sync.WaitGroup, queue chan int){
		defer wg.Done()
		for i := range queue {
			if verbose && i % 100 == 0 {
				log.Printf("Computing Deltas Progress: %v/%v\n", i, numNodes)
			}
			for j := i+1; j < numNodes; j++{

				nodeI := nodes[i]
				nodeJ := nodes[j]

				//skip nodes we have no expression for
				_, exI := phenoA[nodeI]
				_, exJ := phenoA[nodeJ]
				if !exI || !exJ{
					continue
				}

				aMeanI, err := sliceMean(phenoA[nodeI])
				if(err != nil){
					panic(err)
				}
				aMeanJ, err := sliceMean(phenoA[nodeJ])
				if(err != nil){
					panic(err)
				}
				bMeanI, err := sliceMean(phenoB[nodeI])
				if(err != nil){
					panic(err)
				}
				bMeanJ, err := sliceMean(phenoB[nodeJ])
				if(err != nil){
					panic(err)
				}

				var cA float64 = aMeanI - aMeanJ
				var cB float64 = bMeanI - bMeanJ
				var delta float64 = math.Abs(cA - cB)
				// m.Lock()
				deltas[*NewEdgeKey(nodeI.Name, nodeJ.Name)] = delta
				// m.Unlock()
			}
		}
	}

	for range actualWorkers {
		wg.Add(1)
		go task(&wg, queue)
	}
	for i := range numNodes {
		queue <- i
	}
	close(queue)
	wg.Wait()

	return nil, deltas
}
