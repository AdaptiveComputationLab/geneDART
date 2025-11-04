package sampling

import (
	"os"
	"testing"
)

func TestRunSampling(t *testing.T) {

	samplerPath, exists := os.LookupEnv("SAMPLER_PATH")
	if !exists{
		t.Errorf("to test sampling, please set the env var: SAMPLER_PATH")
	}

	testInputPath, exists := os.LookupEnv("TEST_INPUT")
	if !exists {
		t.Errorf("to test sampling, please set the env var: TEST_INPUT")
	}

	testOutputPath, exists := os.LookupEnv("TEST_OUTPUT")
	if !exists {
		t.Errorf("to test sampling, please set the env var: TEST_OUTPUT")
	}

	err := RunSampling(samplerPath, testInputPath, testOutputPath, 8)
	if err != nil {
		t.Errorf("running sampling resulted in error: %v\n", err)
	}
}
