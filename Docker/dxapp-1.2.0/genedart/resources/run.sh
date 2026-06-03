#!/bin/bash
set -e

upcxx-run -n 34 -- /opt/geneDART/DARTcxx/bin/GeneDartMultiMode -b 1 -c 1 \
    -eo /opt/geneDART/InputData/EdgeScores.csv -e /opt/geneDART/InputData/InputExpr.csv \
    -m $1 \
    -n /opt/geneDART/LocalData/String700.csv \
    -s /opt/geneDART/InputData/InputSampleDefs.csv \
    -sp /opt/geneDART/DARTStan/bin/fast_binomial_mm \
    -t 0.9 \
    -th 32
upcxx-run -n 34 -- /opt/geneDART/DARTcxx/bin/scoreDART -b 1 \
        -e /opt/geneDART/InputData/EdgeScores.csv \
        -o /opt/geneDART/InputData/GeneScores.csv
