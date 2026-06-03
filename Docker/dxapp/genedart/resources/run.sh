#!/bin/bash

upcxx-run -n 34 -- /opt/geneDART/DARTcxx/bin/geneDART -b 1 -c 1 \
    -eo /opt/geneDART/InputData/EdgeOut.csv -e /opt/geneDART/InputData/InputExpr.csv \
    -n /opt/geneDART/LocalData/String700.csv \
    -p /opt/geneDART/InputData/InputPheno.csv \
    -s /opt/geneDART/DARTStan/bin/fast_binomial \
    -ts 1.0 \
    -th 32 \
    -t 50

upcxx-run -n 34 -- /opt/geneDART/DARTcxx/bin/scoreDART -b 1 \
        -e /opt/geneDART/InputData/EdgeOut.csv \
        -o /opt/geneDART/InputData/GeneScores.csv
