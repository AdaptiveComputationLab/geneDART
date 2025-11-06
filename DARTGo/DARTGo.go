package DARTGo

import (
	"encoding/csv"
	"errors"
	topo "github.com/KirtusLeyba/DART/DARTGo/internal/topology"
	"os"
	"strings"
	"strconv"
	"bufio"
)

func checkExprHeader(header []string) (error, []string) {

	if len(header) < 3 {
		return errors.New("expression CSV should have form node,sample_name,... and at least 2 samples"), nil
	}
	if header[0] != "node" {
		return errors.New("first column in expression CSV must be \"node\""), nil
	}

	var sampleNames []string = make([]string, 0)

	for i := 1; i < len(header); i++{
		sampleNames = append(sampleNames, header[i])
	}

	return nil, sampleNames
}

func ReadExpressionCSV(fname string) (error,
	map[topo.Node]map[string]float64) {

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
		for si, sname := range sampleNames{
			sval, err := strconv.ParseFloat(record[si+1], 64)
			if err != nil {
				return err, nil
			}
			nodeToExpr[*node][sname] = sval
		}

	}

	return nil, nodeToExpr
}

func ReadPhenoFile(fname string) (error, []string, []string){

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
		if lineidx == 0{
			for _, name := range s{
				phenoAnames = append(phenoAnames, name)
			}
		} else {
			for _, name := range s{
				phenoBnames = append(phenoBnames, name)
			}
		}
		lineidx++
	}
	if lineidx != 2{
		return errors.New("expected 2 lines in pheno file"), nil, nil
	}

	if err := scanner.Err(); err != nil {
		return err, nil, nil
	}

	return nil, phenoAnames, phenoBnames
}

func ReadGraphCSV(fname string) (error, *topo.Network){

	var net *topo.Network = topo.NewNetwork()
	net.


	return nil, net
}
