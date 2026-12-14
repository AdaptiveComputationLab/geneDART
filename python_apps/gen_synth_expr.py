import argparse
import logging
import numpy as np
from numpy import random as npr
from pathlib import Path

from dartutils import alg

def ParseArgs():
    Desc = '''Generates simple synthetic data for geneDART.'''
    Parser = argparse.ArgumentParser(description=Desc)
    Parser.add_argument("-n",
                        "--NodeCount",
                        type=int,
                        required=False,
                        default=100)
    Parser.add_argument("-m",
                        "--ModeCount",
                        type=int,
                        required=False,
                        default=2)
    Parser.add_argument("-s",
                        "--SampleCount",
                        type=int,
                        required=False,
                        default=3)
    Parser.add_argument("-p",
                        "--EdgeProb",
                        required=False,
                        default=0.1,
                        type=float)
    Parser.add_argument("-e",
                        "--ExprOut",
                        required=True,
                        type=str)
    Parser.add_argument("-g",
                        "--NetworkOut",
                        required=True,
                        type=str)
    Parser.add_argument("-d",
                        "--SampleDefOut",
                        required=True,
                        type=str)
    Args = Parser.parse_args()
    return Args

def SetupLogging():
    logging.basicConfig(level = logging.INFO, format = '%(asctime)s - %(levelname)s - %(message)s')

def main():
    SetupLogging()
    Args = ParseArgs()

    NodeCount = int(Args.NodeCount)
    ModeCount = int(Args.ModeCount)
    SampleCount = int(Args.SampleCount)
    EdgeProb = float(Args.EdgeProb)
    ExprOutPath = Path(Args.ExprOut)
    SampleDefOutPath = Path(Args.SampleDefOut)
    NetworkOutPath = Path(Args.NetworkOut)
    
    Rng = npr.default_rng()

    NodeToExpr = {}
    AllSampleNames = set()
    SampleToPheno = {}
    SampleToModeIdx = {}
    for ni in range(NodeCount):
        for pi in range(2):
            for mi in range(ModeCount):
                for si in range(SampleCount):
                    NodeName = f"node-{ni}"
                    SampleName = f"sample-{pi}-{mi}-{si}"
                    AllSampleNames.add(SampleName)
                    Value = Rng.random()
                    if NodeName not in NodeToExpr:
                        NodeToExpr[NodeName] = {}
                    NodeToExpr[NodeName][SampleName] = Value
                    if pi == 0:
                        SampleToPheno[SampleName] = "PhenoA"
                    if pi == 1:
                        if ni < 10:
                            NodeToExpr[NodeName][SampleName] *= 2.0
                        SampleToPheno[SampleName] = "PhenoB"
                    SampleToModeIdx[SampleName] = mi

    SampleNames = sorted(list(AllSampleNames))
    NodeNames = sorted(list(NodeToExpr.keys()))
    NodeSet   = set(NodeNames)

    ### write the graph
    Edges = []
    for i in range(len(NodeNames)):
        for j in range(i+1, len(NodeNames)):
            if Rng.random() < EdgeProb:
                Edges.append(alg.UndirEdge(NodeNames[i], NodeNames[j]))
    with open(NetworkOutPath, "w") as fp:
        fp.write("nodeA,nodeB\n")
        for Edge in Edges:
            fp.write(f"{Edge[0]},{Edge[1]}\n")

    with open(ExprOutPath, "w") as fp:
        Header = ",".join(SampleNames)
        fp.write(f"node,{Header}\n")
        for Node in NodeNames:
            if Node not in NodeSet:
                continue
            ExprVec = [str(NodeToExpr[Node][Sample]) for Sample in SampleNames]
            ExprStr = ",".join(ExprVec)
            fp.write(f"{Node},{ExprStr}\n")

    with open(SampleDefOutPath, "w") as fp:
        Header = "SampleName,PhenotypeName,ModeIdx"
        fp.write(f"{Header}\n")
        for Sample in SampleNames:
            fp.write(f"{Sample},{SampleToPheno[Sample]},{SampleToModeIdx[Sample]}\n")



if __name__ == "__main__":
    main()
