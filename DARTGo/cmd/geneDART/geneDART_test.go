package main

import (
	"testing"
	dg "github.com/KirtusLeyba/DART/DARTGo"
	"os"
	"strconv"
	"encoding/csv"
)

func TestGeneDart(t *testing.T){

	DARTpath, exists := os.LookupEnv("DARTPATH")
	if !exists {
		t.Errorf("to test geneDART, please set the env var: DARTPATH")
	}

	var opt options
	opt.BayesSamples = 4
	opt.EdgeOutputFileName = DARTpath + "/TestData/testEdgeScores.csv"
	opt.ExpressionFileName = DARTpath + "/TestData/testExpr.csv"
	opt.GraphFileName = DARTpath + "/TestData/testGraph.csv"
	opt.NodeOutputFileName = DARTpath + "/TestData/testNodeScores.csv"
	opt.PhenoFileName = DARTpath + "/TestData/testPheno.csv"
	opt.SamplerChains = 4
	opt.SamplerPath = DARTpath + "/STAN/bin/fast_binomial"
	opt.SamplerThreads = 6
	opt.Tau = 1.0
	checkOptions(&opt)

	//read input data
	t.Logf("Reading expression data from %v\n", opt.ExpressionFileName)
	err, exprData := dg.ReadExpressionCSV(opt.ExpressionFileName)
	checkErr(&err)
	t.Logf("Reading pheno labels from %v\n", opt.PhenoFileName)
	err, phenoAnames, phenoBnames := dg.ReadPhenoFile(opt.PhenoFileName)
	checkErr(&err)
	t.Logf("Reading network data from %v\n", opt.GraphFileName)
	err, net := dg.ReadGraphCSV(opt.GraphFileName)
	checkErr(&err)

	//compute deltas
	t.Logf("Computing deltas\n")
	err, deltas := dg.ComputeDeltas(phenoAnames, phenoBnames, exprData, net, opt.SamplerThreads)
	checkErr(&err)

	//observe edges
	t.Logf("Observing edges\n")
	edgeRecords, changeCounts, sameCounts := dg.ObserveEdgeCounts(deltas, opt.Tau, net, opt.SamplerThreads)
	dg.SaveRecords(edgeRecords, "tempRecords.json")

	//sample
	t.Logf("Sampling\n")
	var samples []dg.SampledParams
	for range opt.SamplerChains {
		err, new_samples := dg.Sample(opt.SamplerPath, "tempRecords.json", "tempSamples.csv", opt.SamplerThreads)
		checkErr(&err)
		for _, samp := range new_samples {
			samples = append(samples, samp)
		}
	}
	//Cleanup temp files
	err = os.Remove("tempRecords.json")
	checkErr(&err)
	err = os.Remove("tempSamples.csv")
	checkErr(&err)
	t.Logf("Generated %v samples!", len(samples))

	//scoring
	t.Logf("Scoring")
	scores := dg.CalculateScores(samples, opt.BayesSamples, changeCounts, sameCounts)
	var records [][]string = [][]string{
		{"nodeA", "nodeB", "edgeQ", "edgeCentrality"},
	}
	for edgek := range scores.EdgeQs{
		q := strconv.FormatFloat(scores.EdgeQs[edgek], 'f', -1, 64)
		centr := strconv.FormatFloat(scores.EdgeCentrs[edgek], 'f', -1, 64)
		records = append(records, []string{ edgek.NodeAName, edgek.NodeBName, q, centr})
	}
	fp, err := os.Create(opt.EdgeOutputFileName)
	checkErr(&err)
	defer fp.Close()
	w := csv.NewWriter(fp)
	err = w.WriteAll(records)
	checkErr(&err)

	records = [][]string{
		{"node", "nodeQ", "nodeCentrality"},
	}
	for node := range scores.NodeQs{
		q := strconv.FormatFloat(scores.NodeQs[node], 'f', -1, 64)
		centr := strconv.FormatFloat(scores.NodeCentrs[node], 'f', -1, 64)
		records = append(records, []string{node, q, centr})
	}
	fp, err = os.Create(opt.NodeOutputFileName)
	checkErr(&err)
	defer fp.Close()
	w = csv.NewWriter(fp)
	err = w.WriteAll(records)
	checkErr(&err)
}

func BenchmarkGeneDart(b *testing.B){

	DARTpath, exists := os.LookupEnv("DARTPATH")
	if !exists {
		b.Errorf("to test geneDART, please set the env var: DARTPATH")
	}
	var opt options
	opt.BayesSamples = 4
	opt.EdgeOutputFileName = DARTpath + "/TestData/testEdgeScores.csv"
	opt.ExpressionFileName = DARTpath + "/TestData/testExpr.csv"
	opt.GraphFileName = DARTpath + "/TestData/testGraph.csv"
	opt.NodeOutputFileName = DARTpath + "/TestData/testNodeScores.csv"
	opt.PhenoFileName = DARTpath + "/TestData/testPheno.csv"
	opt.SamplerChains = 4
	opt.SamplerPath = DARTpath + "/STAN/bin/fast_binomial"
	opt.SamplerThreads = 6
	opt.Tau = 1.0
	checkOptions(&opt)

	for b.Loop(){
		//read input data
		b.Logf("Reading expression data from %v\n", opt.ExpressionFileName)
		err, exprData := dg.ReadExpressionCSV(opt.ExpressionFileName)
		checkErr(&err)
		b.Logf("Reading pheno labels from %v\n", opt.PhenoFileName)
		err, phenoAnames, phenoBnames := dg.ReadPhenoFile(opt.PhenoFileName)
		checkErr(&err)
		b.Logf("Reading network data from %v\n", opt.GraphFileName)
		err, net := dg.ReadGraphCSV(opt.GraphFileName)
		checkErr(&err)

		//compute deltas
		b.Logf("Computing deltas\n")
		err, deltas := dg.ComputeDeltas(phenoAnames, phenoBnames, exprData, net, opt.SamplerThreads)
		checkErr(&err)

		//observe edges
		b.Logf("Observing edges\n")
		edgeRecords, changeCounts, sameCounts := dg.ObserveEdgeCounts(deltas, opt.Tau, net, opt.SamplerThreads)
		dg.SaveRecords(edgeRecords, "tempRecords.json")

		//sample
		b.Logf("Sampling\n")
		var samples []dg.SampledParams
		for range opt.SamplerChains {
			err, new_samples := dg.Sample(opt.SamplerPath, "tempRecords.json", "tempSamples.csv", opt.SamplerThreads)
			checkErr(&err)
			for _, samp := range new_samples {
				samples = append(samples, samp)
			}
		}
		//Cleanup temp files
		err = os.Remove("tempRecords.json")
		checkErr(&err)
		err = os.Remove("tempSamples.csv")
		checkErr(&err)
		b.Logf("Generated %v samples!", len(samples))

		//scoring
		b.Logf("Scoring")
		scores := dg.CalculateScores(samples, opt.BayesSamples, changeCounts, sameCounts)
		var records [][]string = [][]string{
			{"nodeA", "nodeB", "edgeQ", "edgeCentrality"},
		}
		for edgek := range scores.EdgeQs{
			q := strconv.FormatFloat(scores.EdgeQs[edgek], 'f', -1, 64)
			centr := strconv.FormatFloat(scores.EdgeCentrs[edgek], 'f', -1, 64)
			records = append(records, []string{ edgek.NodeAName, edgek.NodeBName, q, centr})
		}
		fp, err := os.Create(opt.EdgeOutputFileName)
		checkErr(&err)
		defer fp.Close()
		w := csv.NewWriter(fp)
		err = w.WriteAll(records)
		checkErr(&err)

		records = [][]string{
			{"node", "nodeQ", "nodeCentrality"},
		}
		for node := range scores.NodeQs{
			q := strconv.FormatFloat(scores.NodeQs[node], 'f', -1, 64)
			centr := strconv.FormatFloat(scores.NodeCentrs[node], 'f', -1, 64)
			records = append(records, []string{node, q, centr})
		}
		fp, err = os.Create(opt.NodeOutputFileName)
		checkErr(&err)
		defer fp.Close()
		w = csv.NewWriter(fp)
		err = w.WriteAll(records)
		checkErr(&err)
	}
}



