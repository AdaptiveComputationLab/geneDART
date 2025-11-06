package DARTGo

import (
	"testing"
	"os"
	"fmt"
)

func TestReadExpressionCSV(t *testing.T){
	testInputPath, exists := os.LookupEnv("TEST_INPUT")
	if !exists {
		t.Errorf("to test DARTGo, please set the env var: TEST_INPUT to an input expression file")
	}
	err, nodeToExpr := ReadExpressionCSV(testInputPath)
	if err != nil {
		t.Errorf("reading expression data resulted in the error: %v", err)
	}
	fmt.Printf("nodeToExpr = \n%v\n", nodeToExpr)
}


func TestReadPhenoFile(t *testing.T) {
	testInputPath, exists := os.LookupEnv("TEST_INPUT_PHENO")
	if !exists {
		t.Errorf("to test DARTGo, please set the env var: TEST_INPUT_PHENO to an input expression file")
	}
	err, phenoAnames, phenoBnames := ReadPhenoFile(testInputPath)
	if err != nil {
		t.Errorf("reading pheno name data resulted in the error: %v", err)
	}
	fmt.Printf("phenoAnames = \n%v\n", phenoAnames)
	fmt.Printf("phenoBnames = \n%v\n", phenoBnames)
}
