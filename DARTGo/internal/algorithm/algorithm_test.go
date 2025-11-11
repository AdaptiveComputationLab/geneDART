package algorithm

import (
	// "fmt"
	topo "github.com/KirtusLeyba/DART/DARTGo/internal/topology"
	// "os"
	"testing"
	"sync"
	"math/rand"
)

func nodeInSlice(node topo.Node, nodeSlice []topo.Node) bool {
	for _, n := range nodeSlice {
		if n.Name == node.Name {
			return true
		}
	}
	return false
}

func BenchmarkSerialMaps(b *testing.B){
	var data []int
	var size int = 10000
	var innerSize int = 2*size
	for range size {
		data = append(data, rand.Intn(100000))
	}

	for b.Loop() {
		var counts map[int]int = make(map[int]int)
		for _, num := range data{
			//do some substantial work with to determine the value
			result := num
			for range innerSize {
				result += 1
			}
			counts[num] = result
		}
	}
}

func BenchmarkMutexMaps(b *testing.B){
	var data []int
	var size int = 10000
	var innerSize int = 2*size
	for range size {
		data = append(data, rand.Intn(100000))
	}

	for b.Loop() {
		var counts map[int]int = make(map[int]int)
		var wg sync.WaitGroup
		var m sync.Mutex
		for _, num := range data{
			task := func(){
				//do some substantial work with to determine the value
				result := num
				for range innerSize {
					result += 1
				}
				m.Lock()
				counts[num] = result
				m.Unlock()
			}
			wg.Go(task)
		}
		wg.Wait()
	}
}
func BenchmarkSyncMaps(b *testing.B){
	var data []int
	var size int = 10000
	var innerSize int = 2*size
	for range size {
		data = append(data, rand.Intn(100000))
	}

	for b.Loop() {
		var counts sync.Map
		var wg sync.WaitGroup
		for _, num := range data{
			task := func(){
				//do some substantial work with to determine the value
				result := num
				for range innerSize {
					result += 1
				}
				counts.Store(num, result)
			}
			wg.Go(task)
		}
		wg.Wait()
	}
}

func BenchmarkIndexMap(b *testing.B){
	var data []int
	var size int = 10000
	var innerSize int = 2*size
	for range size {
		data = append(data, rand.Intn(100000))
	}

	for b.Loop() {
		var counts []int
		var indexMap map[int]int = make(map[int]int)
		for idx, key := range data{
			indexMap[key] = idx
			counts = append(counts, 0)
		}
		var wg sync.WaitGroup
		for _, num := range data{
			task := func(){
				//do some substantial work with to determine the value
				result := num
				for range innerSize {
					result += 1
				}
				idx := indexMap[num]
				counts[idx]++
			}
			wg.Go(task)
		}
		wg.Wait()
	}
}

// func TestBFS(t *testing.T) {
// 	n := topo.NewNetwork()
// 	n.AddNode("A")
// 	n.AddNode("B")
// 	n.AddNode("C")
// 	n.AddNode("D")
// 	n.AddNode("E")
//
// 	n.AddEdge("A", "B")
// 	n.AddEdge("A", "C")
// 	n.AddEdge("B", "D")
// 	n.AddEdge("C", "D")
// 	n.AddEdge("D", "E")
//
// 	dag, err := BFS(n, "A")
// 	if err != nil {
// 		t.Errorf("BFS resulted in error: %v", err)
// 	}
//
// 	var reachableNodes []topo.Node
// 	for node := range dag {
// 		reachableNodes = append(reachableNodes, node)
// 	}
// 	if !nodeInSlice(*topo.NewNode("A"), reachableNodes) {
// 		t.Errorf("A not reachable")
// 	}
// 	if !nodeInSlice(*topo.NewNode("B"), reachableNodes) {
// 		t.Errorf("B not reachable")
// 	}
// 	if !nodeInSlice(*topo.NewNode("C"), reachableNodes) {
// 		t.Errorf("C not reachable")
// 	}
// 	if !nodeInSlice(*topo.NewNode("D"), reachableNodes) {
// 		t.Errorf("D not reachable")
// 	}
// 	if !nodeInSlice(*topo.NewNode("E"), reachableNodes) {
// 		t.Errorf("E not reachable")
// 	}
//
// 	var correctPrev DAG = make(DAG)
// 	correctPrev[*topo.NewNode("A")] = make([]topo.Node, 0)
// 	correctPrev[*topo.NewNode("B")] = make([]topo.Node, 0)
// 	correctPrev[*topo.NewNode("B")] = append(correctPrev[*topo.NewNode("B")], *topo.NewNode("A"))
// 	correctPrev[*topo.NewNode("C")] = make([]topo.Node, 0)
// 	correctPrev[*topo.NewNode("C")] = append(correctPrev[*topo.NewNode("C")], *topo.NewNode("A"))
// 	correctPrev[*topo.NewNode("D")] = make([]topo.Node, 0)
// 	correctPrev[*topo.NewNode("D")] = append(correctPrev[*topo.NewNode("D")], *topo.NewNode("B"))
// 	correctPrev[*topo.NewNode("D")] = append(correctPrev[*topo.NewNode("D")], *topo.NewNode("C"))
// 	correctPrev[*topo.NewNode("E")] = make([]topo.Node, 0)
// 	correctPrev[*topo.NewNode("E")] = append(correctPrev[*topo.NewNode("E")], *topo.NewNode("D"))
// 	for _, node := range reachableNodes {
// 		prev := dag[node]
// 		for _, correct := range correctPrev[node] {
// 			if !nodeInSlice(correct, prev) {
// 				t.Errorf("expected %v -> %v", node.Name, correct.Name)
// 			}
// 		}
// 	}
// }
//
// func TestObserveEdges(t *testing.T) {
// 	n := topo.NewNetwork()
// 	n.AddNode("A")
// 	n.AddNode("B")
// 	n.AddNode("C")
// 	n.AddNode("D")
// 	n.AddNode("E")
//
// 	n.AddEdge("A", "B")
// 	n.AddEdge("A", "C")
// 	n.AddEdge("B", "D")
// 	n.AddEdge("C", "D")
// 	n.AddEdge("D", "E")
//
// 	var params ObserveEdgesParams
// 	params.Graph = n
// 	params.PairChanges = make(map[EdgeKey]int)
// 	params.PairSames = make(map[EdgeKey]int)
// 	params.PairChanges[*NewEdgeKey("A", "E")] = 2
// 	params.PairChanges[*NewEdgeKey("B", "D")] = 1
// 	params.PairSames[*NewEdgeKey("A", "D")] = 3
//
// 	changeRecords, sameRecords := ObserveEdges(params, true, 2)
// 	if len(changeRecords) != 5 {
// 		t.Errorf("expected 5 changeRecords, got %v", len(changeRecords))
// 	}
// 	if len(sameRecords) != 5 {
// 		t.Errorf("expected 5 sameRecords, got %v", len(sameRecords))
// 	}
//
// 	fmt.Printf("changeRecords:\n")
// 	for ek, count := range changeRecords {
// 		fmt.Printf("(%v) : %v\n", ek, count)
// 	}
// 	fmt.Printf("sameRecords:\n")
// 	for ek, count := range sameRecords {
// 		fmt.Printf("(%v) : %v\n", ek, count)
// 	}
// }
//
// func TestGetEdgeRecords(t *testing.T) {
// 	change := make(map[EdgeKey]int)
// 	same := make(map[EdgeKey]int)
// 	change[*NewEdgeKey("A", "B")] = 1
// 	same[*NewEdgeKey("A", "B")] = 1
//
// 	change[*NewEdgeKey("B", "C")] = 1
// 	same[*NewEdgeKey("B", "C")] = 1
//
// 	change[*NewEdgeKey("C", "D")] = 2
// 	same[*NewEdgeKey("C", "D")] = 2
//
// 	records := GetEdgeRecords(change, same)
// 	if len(records) != 2 {
// 		t.Errorf("expected 2 unique record keys, got %v", len(records))
// 	}
// 	if records[[2]int{1, 2}] != 2 {
// 		t.Errorf("expected records[[1,2]] == 2, but records[[1,2]] == %v", records[[2]int{1, 1}])
// 	}
// 	if records[[2]int{2, 4}] != 1 {
// 		t.Errorf("expected records[[2,4]] == 1, but records[[2,4]] == %v", records[[2]int{2, 4}])
// 	}
//
// }
//
// func TestWriteEdgeRecords(t *testing.T) {
// 	tmpfile, err := os.CreateTemp("", "test_edge_records.json")
// 	if err != nil {
// 		t.Errorf("creating temp edge records file failed with error %v", err)
// 	}
// 	t.Cleanup(func() {
// 		if err := os.Remove(tmpfile.Name()); err != nil {
// 			t.Errorf("removing temp file failed with error %v", err)
// 		}
// 	})
//
// 	var recordA [2]int = [2]int{0, 0}
// 	var recordB [2]int = [2]int{1, 1}
// 	var recordC [2]int = [2]int{100, 26}
// 	var records map[[2]int]int = map[[2]int]int{recordA: 1000,
// 		recordB: 10,
// 		recordC: 5}
// 	fmt.Printf("records = %v\n", records)
// 	WriteEdgeRecords(records, tmpfile.Name())
// }
//
// func TestComputeDeltasFromExpression(t *testing.T) {
// 	// ComputeDeltasFromExpression(phenoA, phenoB map[topo.Node][]float64, nodes []topo.Node) (map[EdgeKey]float64, error)
// 	var nodes []topo.Node
// 	nodes = append(nodes, *topo.NewNode("A"))
// 	nodes = append(nodes, *topo.NewNode("B"))
// 	nodes = append(nodes, *topo.NewNode("C"))
// 	nodes = append(nodes, *topo.NewNode("D"))
//
// 	var phenoA map[topo.Node][]float64 = make(map[topo.Node][]float64)
// 	var phenoB map[topo.Node][]float64 = make(map[topo.Node][]float64)
//
// 	phenoA[*topo.NewNode("A")] = make([]float64, 0)
// 	phenoA[*topo.NewNode("A")] = append(phenoA[*topo.NewNode("A")], 1.0)
// 	phenoA[*topo.NewNode("A")] = append(phenoA[*topo.NewNode("A")], 2.0)
// 	phenoA[*topo.NewNode("A")] = append(phenoA[*topo.NewNode("A")], 3.0)
// 	phenoB[*topo.NewNode("A")] = make([]float64, 0)
// 	phenoB[*topo.NewNode("A")] = append(phenoB[*topo.NewNode("A")], 1.0)
// 	phenoB[*topo.NewNode("A")] = append(phenoB[*topo.NewNode("A")], 2.0)
// 	phenoB[*topo.NewNode("A")] = append(phenoB[*topo.NewNode("A")], 3.0)
//
// 	phenoA[*topo.NewNode("B")] = make([]float64, 0)
// 	phenoA[*topo.NewNode("B")] = append(phenoA[*topo.NewNode("B")], 1.0)
// 	phenoA[*topo.NewNode("B")] = append(phenoA[*topo.NewNode("B")], 2.0)
// 	phenoA[*topo.NewNode("B")] = append(phenoA[*topo.NewNode("B")], 3.0)
// 	phenoB[*topo.NewNode("B")] = make([]float64, 0)
// 	phenoB[*topo.NewNode("B")] = append(phenoB[*topo.NewNode("B")], 1.0)
// 	phenoB[*topo.NewNode("B")] = append(phenoB[*topo.NewNode("B")], 2.0)
// 	phenoB[*topo.NewNode("B")] = append(phenoB[*topo.NewNode("B")], 3.0)
//
// 	phenoA[*topo.NewNode("C")] = make([]float64, 0)
// 	phenoA[*topo.NewNode("C")] = append(phenoA[*topo.NewNode("C")], 1.0)
// 	phenoA[*topo.NewNode("C")] = append(phenoA[*topo.NewNode("C")], 2.0)
// 	phenoA[*topo.NewNode("C")] = append(phenoA[*topo.NewNode("C")], 3.0)
// 	phenoB[*topo.NewNode("C")] = make([]float64, 0)
// 	phenoB[*topo.NewNode("C")] = append(phenoB[*topo.NewNode("C")], 2.0)
// 	phenoB[*topo.NewNode("C")] = append(phenoB[*topo.NewNode("C")], 4.0)
// 	phenoB[*topo.NewNode("C")] = append(phenoB[*topo.NewNode("C")], 6.0)
//
// 	result, err := ComputeDeltasFromExpression(phenoA, phenoB, nodes, true, 2)
// 	if err != nil {
// 		t.Errorf("computing deltas from expression resulted in the following error: %v", err)
// 	}
// 	fmt.Printf("result = %v\n", result)
//
// }
