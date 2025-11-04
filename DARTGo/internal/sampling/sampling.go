package sampling

import (
	"fmt"
	"log"
	"os/exec"
	"strings"
)

func RunSampling(samplerPath, inputPath, outputPath string,
	numSamplingThreads int) error {
	cmdPath, err := exec.LookPath(samplerPath)
	if err != nil {
		return err
	}

	cmd := exec.Command(cmdPath, "sample",
		"data", "file="+fmt.Sprintf("%v", inputPath),
		"num_threads="+fmt.Sprintf("%v", numSamplingThreads),
		"output", "file="+fmt.Sprintf("%v", outputPath))
	var out strings.Builder
	cmd.Stdout = &out
	err = cmd.Run()
	if err != nil {
		return err
	}
	log.Printf("sampler Output:\n%v\n", out.String())

	return nil
}
