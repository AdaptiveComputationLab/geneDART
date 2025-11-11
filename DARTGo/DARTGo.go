package DARTGo

import (
	"bufio"
	"encoding/csv"
	"errors"
	alg "github.com/KirtusLeyba/DART/DARTGo/internal/algorithm"
	samp "github.com/KirtusLeyba/DART/DARTGo/internal/sampling"
	topo "github.com/KirtusLeyba/DART/DARTGo/internal/topology"
	"math"
	"math/rand"
	"os"
	"strconv"
	"strings"
)

// Type aliases to expose internal types
// used in call signatures of API funcs
type ExprData = map[topo.Node]map[string]float64
type DARTNet = topo.Network
type DeltaMap = map[alg.EdgeKey]float64
type EdgeCountMap = map[alg.EdgeKey]int

// useful types for API usage
type SampledParams struct {
	Alpha, Beta, Rho float64
}
type EdgeLabel struct {
	NodeAName, NodeBName string
}
type EdgeScoreMap = map[EdgeLabel]float64
type NodeScoreMap = map[string]float64

func checkExprHeader(header []string) (error, []string) {

	if len(header) < 3 {
		return errors.New("expression CSV should have form node,sample_name,... and at least 2 samples"), nil
	}
	if header[0] != "node" {
		return errors.New("first column in expression CSV must be \"node\""), nil
	}

	var sampleNames []string = make([]string, 0)

	for i := 1; i < len(header); i++ {
		sampleNames = append(sampleNames, header[i])
	}

	return nil, sampleNames
}

func ReadExpressionCSV(fname string) (error, ExprData) {

	content, err := os.ReadFile(fname)
	if err != nil {
		return err, nil
	}
	csvReader := csv.NewReader(strings.NewReader(string(content)))
	records, err := csvReader.ReadAll()
	if err != nil {
		return err, nil
	}

	var sampleNames []string
	var nodeToExpr map[topo.Node]map[string]float64 = make(map[topo.Node]map[string]float64)

	for lineIndex, record := range records {
		if lineIndex == 0 {
			err, sampleNames = checkExprHeader(record)
			if err != nil {
				return err, nil
			}
			continue
		}

		nodeName := record[0]
		node := topo.NewNode(nodeName)
		nodeToExpr[*node] = make(map[string]float64)
		for si, sname := range sampleNames {
			sval, err := strconv.ParseFloat(record[si+1], 64)
			if err != nil {
				return err, nil
			}
			nodeToExpr[*node][sname] = sval
		}

	}

	return nil, nodeToExpr
}

func ReadPhenoFile(fname string) (error, []string, []string) {

	file, err := os.Open(fname)
	if err != nil {
		return err, nil, nil
	}
	defer file.Close()

	scanner := bufio.NewScanner(file)
	// optionally, resize scanner's capacity for lines over 64K, see next example
	lineidx := 0
	var phenoAnames []string
	var phenoBnames []string
	for scanner.Scan() {
		line := scanner.Text()
		s := strings.Split(line, ",")
		if lineidx == 0 {
			for _, name := range s {
				phenoAnames = append(phenoAnames, name)
			}
		} else {
			for _, name := range s {
				phenoBnames = append(phenoBnames, name)
			}
		}
		lineidx++
	}
	if lineidx != 2 {
		return errors.New("expected 2 lines in pheno file"), nil, nil
	}

	if err := scanner.Err(); err != nil {
		return err, nil, nil
	}

	return nil, phenoAnames, phenoBnames
}

func checkGraphHeader(header []string) error {
	if len(header) != 2 {
		return errors.New("graph CSV should have 2 columns: nodeA,nodeB")
	}
	if header[0] != "nodeA" {
		return errors.New("first column in graph CSV must be \"nodeA\"")
	}
	if header[1] != "nodeB" {
		return errors.New("second column in graph CSV must be \"nodeB\"")
	}
	return nil
}

func ReadGraphCSV(fname string) (error, *DARTNet) {

	var net *topo.Network = topo.NewNetwork()
	content, err := os.ReadFile(fname)
	if err != nil {
		return err, nil
	}
	csvReader := csv.NewReader(strings.NewReader(string(content)))
	records, err := csvReader.ReadAll()
	if err != nil {
		return err, nil
	}
	checkGraphHeader(records[0])
	for i := 1; i < len(records); i++ {
		record := records[i]
		nodeA := record[0]
		nodeB := record[1]
		if !net.HasNode(nodeA) {
			net.AddNode(nodeA)
		}
		if !net.HasNode(nodeB) {
			net.AddNode(nodeB)
		}
		if !net.HasEdge(nodeA, nodeB) {
			net.AddEdge(nodeA, nodeB)
		}
	}

	return nil, net
}

func ComputeDeltas(phenoAnames, phenoBnames []string,
	exprData ExprData,
	net *DARTNet, maxWorkers int) (error, DeltaMap) {
	var phenoAvecs map[topo.Node][]float64 = make(map[topo.Node][]float64)
	var phenoBvecs map[topo.Node][]float64 = make(map[topo.Node][]float64)

	for node, exprTable := range exprData {
		for _, phenoAname := range phenoAnames {
			phenoAvecs[node] = append(phenoAvecs[node], exprTable[phenoAname])
		}
		for _, phenoBname := range phenoBnames {
			phenoBvecs[node] = append(phenoBvecs[node], exprTable[phenoBname])
		}
	}
	return alg.ComputeDeltasFromExpression(phenoAvecs, phenoBvecs, net.Nodes, true, maxWorkers)
}

func ObserveEdgeCounts(deltas DeltaMap, tau float64, net *DARTNet, maxWorkers int) (map[[2]int]int, EdgeCountMap, EdgeCountMap) {
	var pairChanges map[alg.EdgeKey]int = make(map[alg.EdgeKey]int)
	var pairSames map[alg.EdgeKey]int = make(map[alg.EdgeKey]int)
	for edgek, delta := range deltas {
		if delta > tau {
			pairChanges[edgek]++
		} else {
			pairSames[edgek]++
		}
	}

	params := alg.ObserveEdgesParams{
		PairChanges: pairChanges,
		PairSames:   pairSames,
		Graph:       net,
	}

	changeCounts, sameCounts := alg.ObserveEdges(params, true, maxWorkers)
	edgeRecords := alg.GetEdgeRecords(changeCounts, sameCounts)
	return edgeRecords, changeCounts, sameCounts
}

func SaveRecords(edgeRecords map[[2]int]int, fname string) {
	alg.WriteEdgeRecords(edgeRecords, fname)
}

func parseCSVHeader(headerSlice []string) map[string]int {
	var header map[string]int = make(map[string]int)
	for i, name := range headerSlice {
		header[name] = i
	}
	return header
}

func readSamples(fname string) (error, []SampledParams) {
	content, err := os.ReadFile(fname)
	if err != nil {
		return err, nil
	}
	csvReader := csv.NewReader(strings.NewReader(string(content)))
	csvReader.Comment = '#'
	records, err := csvReader.ReadAll()
	if err != nil {
		return err, nil
	}

	var samplesSlice []SampledParams
	header := parseCSVHeader(records[0])
	for i := 1; i < len(records); i++ {
		record := records[i]
		alpha, err := strconv.ParseFloat(record[header["rates.2"]], 64)
		if err != nil {
			return err, nil
		}
		beta, err := strconv.ParseFloat(record[header["rates.1"]], 64)
		if err != nil {
			return err, nil
		}
		rho, err := strconv.ParseFloat(record[header["rho"]], 64)
		if err != nil {
			return err, nil
		}
		samplesSlice = append(samplesSlice, SampledParams{Alpha: alpha,
			Beta: beta,
			Rho:  rho})
	}

	return nil, samplesSlice
}

func Sample(samplerPath, inputPath, outputPath string, numSamplingThreads int) (error, []SampledParams) {
	samp.RunSampling(samplerPath, inputPath, outputPath, numSamplingThreads)
	return readSamples(outputPath)
}

func CalcQ(rho, alpha, beta float64, yes, no int) float64 {
	yesf := float64(yes)
	nof := float64(no)
	logA := math.Log(rho) + yesf*math.Log(alpha) + nof*math.Log(1.0-alpha)
	logB := math.Log(1.0-rho) + yesf*math.Log(beta) + nof*math.Log(1.0-beta)
	numerator := 0.0
	denominator := 1.0
	if (logA - logB) > (logB - logA) {
		numerator = 1.0
		denominator = 1.0 + math.Exp(logB-logA)
	} else {
		numerator = math.Exp(logA - logB)
		denominator = math.Exp(logA-logB) + 1
	}
	return numerator / denominator
}

func updateEdge(net *topo.Network, nodeAname, nodeBname string) {
	if net.HasEdge(nodeAname, nodeBname) {
		return
	}
	if !net.HasNode(nodeAname) {
		net.AddNode(nodeAname)
	}
	if !net.HasNode(nodeBname) {
		net.AddNode(nodeBname)
	}
	net.AddEdge(nodeAname, nodeBname)
}

type ScoreData struct {
	EdgeQs, EdgeCentrs EdgeScoreMap
	NodeQs, NodeCentrs NodeScoreMap
}

func CalculateScores(samples []SampledParams,
	bayesSamples int,
	changeCounts, sameCounts EdgeCountMap) ScoreData {

	var edgeQs EdgeScoreMap = make(EdgeScoreMap)
	var nodeQs NodeScoreMap = make(NodeScoreMap)
	var edgeCentrScores EdgeScoreMap = make(EdgeScoreMap)
	var nodeCentrScores NodeScoreMap = make(NodeScoreMap)

	for range bayesSamples {
		sample := samples[rand.Intn(len(samples))]
		sampledG := topo.NewNetwork()

		for edgek := range changeCounts {

			//make sure this edge and its nodes are in the score tables
			edgel := EdgeLabel{NodeAName: edgek.NameA, NodeBName: edgek.NameB}
			_, exists := edgeQs[edgel]
			if !exists{
				edgeQs[edgel] = 0.0
			}
			_, exists = edgeCentrScores[edgel]
			if !exists{
				edgeCentrScores[edgel] = 0.0
			}

			a := edgek.NameA
			b := edgek.NameB
			_, exists = nodeQs[a]
			if !exists{
				nodeQs[a] = 0.0
			}
			_, exists = nodeCentrScores[a]
			if !exists{
				nodeCentrScores[a] = 0.0
			}
			_, exists = nodeQs[b]
			if !exists{
				nodeQs[b] = 0.0
			}
			_, exists = nodeCentrScores[b]
			if !exists{
				nodeCentrScores[b] = 0.0
			}

			change := changeCounts[edgek]
			same := sameCounts[edgek]
			q := CalcQ(sample.Rho, sample.Alpha, sample.Beta, change, same)
			edgeQs[edgel] += q / float64(bayesSamples)
			if rand.Float64() < q {
				updateEdge(sampledG, edgek.NameA, edgek.NameB)
			}
		}

		for _, sampledNode := range sampledG.Nodes{
			nodeQs[sampledNode.Name] += 1.0 / float64(bayesSamples)
		}

		nodeCentrs, edgeCentrs := alg.ComputeCentralities(sampledG)
		for node, centr := range nodeCentrs {
			nodeCentrScores[node.Name] += centr / float64(bayesSamples)
		}
		for edgek, centr := range edgeCentrs {
			edgeCentrScores[EdgeLabel{NodeAName: edgek.NameA, NodeBName: edgek.NameB}] += centr / float64(bayesSamples)
		}
	}

	var scores ScoreData = ScoreData{EdgeQs: edgeQs,
		EdgeCentrs: edgeCentrScores,
		NodeQs:     nodeQs,
		NodeCentrs: nodeCentrScores}

	return scores
}
