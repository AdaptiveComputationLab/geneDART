package main

import (
	"encoding/csv"
	"flag"
	dg "github.com/KirtusLeyba/DART/DARTGo"
	"log"
	"os"
	"strconv"
)

func checkErr(err *error) {
	if (*err) != nil {
		log.Fatalf("failed with error: %v", *err)
	}
}

type options struct {
	ExpressionFileName,
	PhenoFileName,
	GraphFileName,
	SamplerPath,
	EdgeOutputFileName,
	NodeOutputFileName string
	Tau                                         float64
	SamplerThreads, SamplerChains, BayesSamples int
}

func checkFile(fname string) bool {
	if _, err := os.Stat(fname); err == nil {
		return true
	}
	return false
}

func checkOptions(opt *options) {
	if !checkFile(opt.ExpressionFileName) {
		log.Fatalf("bad path to expression file\n")
	}
	if !checkFile(opt.PhenoFileName) {
		log.Fatalf("bad path to pheno file\n")
	}
	if !checkFile(opt.GraphFileName) {
		log.Fatalf("bad path to network file\n")
	}
	if !checkFile(opt.SamplerPath) {
		log.Fatalf("bad path to sampler binary\n")
	}
	if len(opt.EdgeOutputFileName) == 0 {
		log.Fatalf("please provide edge output file path\n")
	}
	if len(opt.EdgeOutputFileName) == 0 {
		log.Fatalf("please provide node output file path\n")
	}
	if opt.Tau <= 0.0 {
		log.Fatalf("tau must be non-zero and positive\n")
	}
	if opt.SamplerThreads <= 0 {
		log.Fatalf("sampler threads must be non-zero and positive")
	}
	if opt.SamplerChains <= 0 {
		log.Fatalf("sampler chains must be non-zero and positive")
	}
	if opt.BayesSamples <= 0 {
		log.Fatalf("bayes samples must be non-zero and positive")
	}
}

func main() {
	var opt options
	flag.StringVar(&opt.ExpressionFileName, "expression", "", "path to expression csv")
	flag.StringVar(&opt.PhenoFileName, "pheno", "", "path to pheno csv")
	flag.StringVar(&opt.GraphFileName, "network", "", "path to network csv")
	flag.StringVar(&opt.SamplerPath, "sampler", "", "path to sampler binary")
	flag.StringVar(&opt.EdgeOutputFileName, "edgeOut", "", "path to edge scores csv")
	flag.StringVar(&opt.NodeOutputFileName, "nodeOut", "", "path to node scores csv")
	flag.Float64Var(&opt.Tau, "tau", 0.0, "threshold for delta cutoff")
	flag.IntVar(&opt.SamplerThreads, "threads", 1, "threads to use with the sampler")
	flag.IntVar(&opt.SamplerChains, "chains", 1, "number of chains to generate with the sampler")
	flag.IntVar(&opt.BayesSamples, "bayes", 1, "number of Bayes samples to use to approximate functions")
	flag.Parse()
	checkOptions(&opt)

	//read input data
	log.Printf("Reading expression data from %v\n", opt.ExpressionFileName)
	err, exprData := dg.ReadExpressionCSV(opt.ExpressionFileName)
	checkErr(&err)
	log.Printf("Reading pheno labels from %v\n", opt.PhenoFileName)
	err, phenoAnames, phenoBnames := dg.ReadPhenoFile(opt.PhenoFileName)
	checkErr(&err)
	log.Printf("Reading network data from %v\n", opt.GraphFileName)
	err, net := dg.ReadGraphCSV(opt.GraphFileName)
	checkErr(&err)

	//compute deltas
	log.Printf("Computing deltas\n")
	err, deltas := dg.ComputeDeltas(phenoAnames, phenoBnames, exprData, net)
	checkErr(&err)

	//observe edges
	log.Printf("Observing edges\n")
	edgeRecords, changeCounts, sameCounts := dg.ObserveEdgeCounts(deltas, opt.Tau, net)
	dg.SaveRecords(edgeRecords, "tempRecords.json")

	//sample
	log.Printf("Sampling\n")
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
	log.Printf("Generated %v samples!", len(samples))

	//scoring
	log.Printf("Scoring")
	scores := dg.CalculateScores(samples, opt.BayesSamples, changeCounts, sameCounts)
	var records [][]string = [][]string{
		{"nodeA", "nodeB", "edgeQ", "edgeCentrality"},
	}
	for edgek := range scores.EdgeQs {
		q := strconv.FormatFloat(scores.EdgeQs[edgek], 'f', 15, 64)
		centr := strconv.FormatFloat(scores.EdgeCentrs[edgek], 'f', 15, 64)
		records = append(records, []string{edgek.NodeAName, edgek.NodeBName, q, centr})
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
	for node := range scores.NodeQs {
		q := strconv.FormatFloat(scores.NodeQs[node], 'f', 15, 64)
		centr := strconv.FormatFloat(scores.NodeCentrs[node], 'f', 15, 64)
		records = append(records, []string{node, q, centr})
	}
	fp, err = os.Create(opt.NodeOutputFileName)
	checkErr(&err)
	defer fp.Close()
	w = csv.NewWriter(fp)
	err = w.WriteAll(records)
	checkErr(&err)
}
