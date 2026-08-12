from dartutils import data, synth, alg
import argparse
import logging
from pathlib import Path
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from scipy.stats import pearsonr
import sys
from tqdm import tqdm
import networkx as nx

def main():
    data.SetupLogging()
    Parser = argparse.ArgumentParser(description="tests a pearsons R based model")
    Parser.add_argument("--ExprPath", type = str, required = True)
    Parser.add_argument("--StringGraphPath", type = str, required = True)
    Parser.add_argument("--StringInfoPath", type = str, required = True)
    Parser.add_argument("--PlotsPath", type = str, required = True)
    Parser.add_argument("--EdgeScoresPath", type = str, required = True)
    Parser.add_argument("--NodeScoresPath", type = str, required = True)
    Parser.add_argument("--TopK", type = int, required = True)
    Args = Parser.parse_args()

    ExprPath = Path(Args.ExprPath)
    StringGraphPath = Path(Args.StringGraphPath)
    StringInfoPath = Path(Args.StringInfoPath)
    PlotsPath = Path(Args.PlotsPath)
    EdgeScoresPath = Path(Args.EdgeScoresPath)
    NodeScoresPath = Path(Args.NodeScoresPath)
    TopK = Args.TopK

    StringEdges = data.ReadStringGraph(StringGraphPath, StringInfoPath, 700)
    ExprVecs = data.ReadExprData(ExprPath)

    Rng = np.random.default_rng()

    Err, ReprG = data.GetReprGraph(EdgeScoresPath, NodeScoresPath, Rng)

    Deltas = []
    EdgeToDelta = {}

    GeneFilters = ["MT", "RP"]
    for NXEdge in tqdm(ReprG.edges()):
        Edge = alg.UndirEdge(NXEdge[0], NXEdge[1])
        NodeA = Edge[0]
        NodeB = Edge[1]
        Filtered = False
        for GF in GeneFilters:
            if NodeA.startswith(GF) or NodeB.startswith(GF):
                Filtered = True
        if Filtered:
            continue
        if NodeA not in ExprVecs or NodeB not in ExprVecs:
            continue
        A1 = ExprVecs[NodeA][0]
        A2 = ExprVecs[NodeB][0]
        B1 = ExprVecs[NodeA][1]
        B2 = ExprVecs[NodeB][1]
        try:
            Delta = ComputeDelta(A1, A2, B1, B2)
        except:
            print(f"Bad Edge! {Edge}")
            print(f"A1 = {len(A1)}, A2 = {len(A2)}, B1 = {len(B1)}, B2 = {len(B2)}")
            continue
        Deltas.append(Delta)
        EdgeToDelta[Edge] = Delta

    plt.figure(figsize = (16,10))
    plt.hist(Deltas, bins = 40)
    plt.savefig(PlotsPath / "DeltaDist.png", dpi = 300)

    UpGraph = nx.Graph()
    DownGraph = nx.Graph()
    ChangeGraph = nx.Graph()

    SortedByDelta = sorted(list(EdgeToDelta.keys()), key = lambda x: EdgeToDelta[x])
    SortedByAbsDelta = sorted(list(EdgeToDelta.keys()), key = lambda x: np.abs(EdgeToDelta[x]), reverse=True)

    for Offset in range(TopK):
        UpEdge = SortedByDelta[len(SortedByDelta) - 1 - Offset]
        DownEdge = SortedByDelta[Offset]
        UpGraph.add_edge( UpEdge[0], UpEdge[1] )
        DownGraph.add_edge( DownEdge[0], DownEdge[1] )

    for Offset in range(TopK):
        ChangeEdge = SortedByAbsDelta[Offset]
        ChangeGraph.add_edge(ChangeEdge[0], ChangeEdge[1])

    logging.info(f"The up graph has {len(UpGraph.nodes())} nodes and {len(UpGraph.edges())} edges")
    logging.info(f"The down graph has {len(DownGraph.nodes())} nodes and {len(DownGraph.edges())} edges")
    logging.info(f"The change graph has {len(ChangeGraph.nodes())} nodes and {len(ChangeGraph.edges())} edges")

    Dist = 0.1
    UpPos = nx.spring_layout(UpGraph, k = Dist/np.sqrt(len(UpGraph.nodes())))
    DownPos = nx.spring_layout(DownGraph, k = Dist/np.sqrt(len(DownGraph.nodes())))
    ChangePos = nx.spring_layout(ChangeGraph, k = Dist/np.sqrt(len(ChangeGraph.nodes())))

    UpCentr = nx.betweenness_centrality(UpGraph, endpoints = True)
    DownCentr = nx.betweenness_centrality(DownGraph, endpoints = True)
    ChangeCentr = nx.betweenness_centrality(ChangeGraph, endpoints = True)

    CentrPlot(UpCentr, UpGraph, PlotsPath / "UpGraph.png", UpPos)
    CentrPlot(DownCentr, DownGraph, PlotsPath / "DownGraph.png", DownPos)
    CentrPlot(ChangeCentr, ChangeGraph, PlotsPath / "ChangeGraph.png", ChangePos)

    SaveRanking(UpCentr, PlotsPath / "UpRanking.csv")
    SaveRanking(DownCentr, PlotsPath / "DownRanking.csv")
    SaveRanking(ChangeCentr, PlotsPath / "ChangeRanking.csv")

def IsConstant(A):
    Mean = np.mean(A)
    Eps = 1e-10
    for Val in A:
        if np.abs(Val - Mean) > Eps:
            return False
    return True

def GetPearsonCoeff(A, B):
    if IsConstant(A) or IsConstant(B):
        return 0.0
    return pearsonr(A, B).statistic   

def ComputeDelta(A1, A2, B1, B2):
    RResult1 = pearsonr(A1, A2)
    RResult2 = pearsonr(B1, B2)
    return RResult2.statistic - RResult1.statistic

def SaveRanking(Scores, OutputPath):
    SortedByScore = sorted(list(Scores.keys()), key = lambda x: Scores[x], reverse=True)
    with open(OutputPath, "w") as fp:
        fp.write("Ranking,Name,Score\n")
        for Idx, Name in enumerate(SortedByScore):
            fp.write(f"{Idx},{Name},{Scores[Name]}\n")

def CentrPlot(CentrDict, Graph, OutputPath, Pos):
    SortedByCentr = sorted(list(CentrDict.keys()), key = lambda x: CentrDict[x], reverse = True)
    Ranks = {}
    for Idx in range(len(SortedByCentr)):
        Ranks[SortedByCentr[Idx]] = Idx
    Fig = plt.figure(figsize=(32, 32))
    Ax = plt.gca()
    Ax.set_facecolor("#888888")
    NodeSizes = []
    NodeColors = []
    NodeLabels = {}
    NodeLabelSizes = {}
    for Node in Graph.nodes():
        NodeColors.append(CentrDict[Node])
        NodeSizes.append(25.0 + 8000.0*CentrDict[Node])
        if Ranks[Node] < 30:
            NodeLabels[Node] = Node
            NodeLabelSizes[Node] = 18
        else:
            NodeLabels[Node] = ""
            NodeLabelSizes[Node] = 12
    Props = {"boxstyle" : "round",
             "facecolor" : "#FFFFFF",
             "alpha" : 0.5}
    nx.draw_networkx_nodes(Graph, pos = Pos, node_color = NodeColors, node_size = NodeSizes, cmap="gist_heat", edgecolors="#000000")
    nx.draw_networkx_labels(Graph, pos = Pos, font_color = "#000000", labels = NodeLabels, font_size = NodeLabelSizes, bbox=Props)
    nx.draw_networkx_edges(Graph, pos = Pos)
    plt.tight_layout()
    plt.savefig(OutputPath, dpi = 300)

if __name__ == "__main__":
    main()
