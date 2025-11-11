all:
	go build -o ./bin/geneDART ./cmd/geneDART
clean:
	rm ./bin/*
tests:
	go test . -v
	go test ./internal/algorithm -v
	go test ./internal/sampling -v
	go test ./internal/topology -v
