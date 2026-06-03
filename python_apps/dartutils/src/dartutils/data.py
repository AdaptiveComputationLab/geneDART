from pathlib import Path
import pandas as pd
import numpy as np
import networkx as nx
import matplotlib.pyplot as plt
import logging

def SetupLogging():
    logging.basicConfig(level = logging.INFO, format = '%(asctime)s - %(levelname)s - %(message)s')

def GenerateSlurmScript(GeneDartPath: Path,
                        ScoreDartPath: Path,
                        ExprPath: Path,
                        PhenoPath: Path,
                        SamplerPath: Path,
                        DAGPath: Path,
                        NetPath: Path,
                        EdgeOutPath: Path,
                        NodeOutPath: Path,
                        Threshold: float,
                        TauSampleSize: float,
                        Bayes: int,
                        Chains: int,
                        Threads: int,
                        Ranks: int,
                        SlurmScriptPath: Path,
                        JobName: str,
                        TimeLimitString: str) -> None:
    GeneDartCmd = " ".join(["upcxx-run", "-n", f"{Ranks}", "--",
                                f"{GeneDartPath}", 
                                "-e", f"{ExprPath}",
                                "-p", f"{PhenoPath}",
                                "-n", f"{NetPath}",
                                "-s", f"{SamplerPath}",
                                "-eo", f"{EdgeOutPath}",
                                "-t", f"{Threshold}",
                                "-th", f"{Threads}",
                                "-ts", f"{TauSampleSize}",
                                "-b", f"{Bayes}",
                                "-c", f"{Chains}",
                                "-d", f"{DAGPath}"])

    ScoreCmd = (
        f"upcxx-run -n {Ranks} -- "
        f"{ScoreDartPath} "
        f"-e {EdgeOutPath} "
        f"-o {NodeOutPath} "
        f"-b {Bayes}\n"
    )

    SlurmHeader = (
        f"#!/bin/bash\n"
        f"#SBATCH -N 1\n"
        f"#SBATCH -n 128\n"
        f"#SBATCH --mail-type=ALL\n"
        f"#SBATCH -o {JobName}.%j.out\n"
        f"#SBATCH -e {JobName}.%j.err\n"
        f"#SBATCH -t {TimeLimitString}\n"
    )

    SlurmOperations = (
        f"source ~/environment_scripts/geneDART.sh\n"
        f"module load gcc-12.1.0-gcc-11.2.0\n"
        f"source ~/PythonEnvs/AltNets/bin/activate\n"
        f"{GeneDartCmd}\n"
        f"wait\n"
        f"{ScoreCmd}\n"
        f"wait\n"
    )
    ResultString = SlurmHeader + SlurmOperations

    with open(SlurmScriptPath, "w") as fp:
        fp.write(ResultString)

def GetReprGraph(EdgeScoresPath: Path,
                 NodeScoresPath: Path,
                 Rng) -> tuple:
    if not EdgeScoresPath.is_file():
        print(f"{EdgeScoresPath} is not a valid input file")
        return True, None
    if not NodeScoresPath.is_file():
        print(f"{NodeScoresPath} is not a valid input file")
        return True, None

    EdgeDF = pd.read_csv(EdgeScoresPath)
    G = nx.Graph()
    NodeAs = list(EdgeDF["nodeA"].values)
    NodeBs = list(EdgeDF["nodeB"].values)
    NumQs = len(EdgeDF.columns) - 2
    Qs = []
    for i in range(NumQs):
        Qs.append(list(EdgeDF[f"Q_{i}"].values))

    for i in range(len(NodeAs)):
        QVec = [Qs[j][i] for j in range(NumQs)]
        if Rng.random() < np.mean(QVec):
            G.add_edge(NodeAs[i], NodeBs[i])
    return False, G

def GetThresholdGraph(EdgeScoresPath: Path,
                      NodeScoresPath: Path,
                      Threshold: float) -> tuple:
    if not EdgeScoresPath.is_file():
        print(f"{EdgeScoresPath} is not a valid input file")
        return True, None
    if not NodeScoresPath.is_file():
        print(f"{NodeScoresPath} is not a valid input file")
        return True, None

    EdgeDF = pd.read_csv(EdgeScoresPath)
    G = nx.Graph()
    NodeAs = list(EdgeDF["nodeA"].values)
    NodeBs = list(EdgeDF["nodeB"].values)
    NumQs = len(EdgeDF.columns) - 2
    Qs = []
    for i in range(NumQs):
        Qs.append(list(EdgeDF[f"Q_{i}"].values))

    for i in range(len(NodeAs)):
        QVec = [Qs[j][i] for j in range(NumQs)]
        if Threshold < np.mean(QVec):
            G.add_edge(NodeAs[i], NodeBs[i])
    return False, G

def DrawGraph(G,
              NodePos,
              NodeSize,
              NodeColor,
              EdgeWidth,
              EdgeColor,
              OutputPath,
              PrioNodeColor = None,
              PrioNodeSize = None,
              PrioNodes = None,
              DrawLabels = False,
              FigSize = (10,10),
              DPI = 300):
    plt.figure(figsize=FigSize)
    nx.draw_networkx_edges(G, NodePos, edge_color=EdgeColor, width=EdgeWidth)
    nodeCol = nx.draw_networkx_nodes(G, NodePos, node_color=NodeColor,
                           node_size=NodeSize, edgecolors="#000000")
    if DrawLabels:
        nx.draw_networkx_labels(G, NodePos)
    if PrioNodes is not None:
        prioNodesCol = nx.draw_networkx_nodes(G, NodePos, nodelist=PrioNodes, node_color=PrioNodeColor,
                                              node_size=PrioNodeSize, edgecolors="#000000")
        prioNodesCol.set_zorder(10)
    plt.tight_layout()
    plt.savefig(OutputPath, dpi = DPI)
    plt.close()


def ReadGMT(InputPath: Path) -> tuple[bool, dict[str|list[str]]]:
    if not InputPath.is_file:
        return True, None

    Pathways = {}
    with open(InputPath, "r") as fp:
        line = fp.readline()
        while line:
            s = line.split("\t")
            PathwayName = s[0]
            PathwayGenes = s[2:]
            Cleaned = []
            for Gene in PathwayGenes:
                Cleaned.append(Gene.strip())
            Pathways[PathwayName] = Cleaned
            line = fp.readline()
    return False, Pathways

def ReadStringGraph(InputPath: Path,
                    InfoPath: Path,
                    Threshold: int) -> list[tuple[str,str]]:
    Df = pd.read_csv(InputPath, delimiter=" ")
    ProteinA = Df["protein1"].values
    ProteinB = Df["protein2"].values
    Scores = Df["combined_score"].values

    InfoDf = pd.read_csv(InfoPath, delimiter="\t")
    StringIds = InfoDf["#string_protein_id"].values
    PrefNames = InfoDf["preferred_name"].values

    String2Pref = {}
    for i in range(len(StringIds)):
        String2Pref[StringIds[i]] = PrefNames[i]


    Result = []
    for i in range(len(ProteinA)):
        if int(Scores[i]) > Threshold:
            Edge = tuple(sorted([String2Pref[ProteinA[i]], String2Pref[ProteinB[i]]]))
            Result.append(Edge)

    return Result

def ReadExprData(InputPath: Path) -> dict[str|tuple[list[float], list[float]]]:
    GeneToExprVecs = {}
    with open(InputPath, "r") as fp:
        line = fp.readline()
        s = line.split(",")
        aColIndeces = []
        bColIndeces = []
        for cidx, cname in enumerate(s):
            if cname.startswith("a_"):
                aColIndeces.append(cidx)
            elif cname.startswith("b_"):
                bColIndeces.append(cidx)
        line = fp.readline()
        while(line):
            s = line.split(",")
            Node = s[0]
            # TODO: Handle multiple expr for the same gene
            GeneToExprVecs[Node] = ([], [])
            for DataIdx, data in enumerate(s):
                if DataIdx in aColIndeces:
                    GeneToExprVecs[Node][0].append(float(data))
                elif DataIdx in bColIndeces:
                    GeneToExprVecs[Node][1].append(float(data))
            line = fp.readline()
    return GeneToExprVecs

def ReadMetabricMutations(MutPath) -> dict[str | list[dict[str | str]]]:
    MutDF = pd.read_csv(MutPath,
                        delimiter = "\t",
                        low_memory = False,
                        comment = "#")
    SampleToMutations = {}
    SampleNames = list(MutDF["Tumor_Sample_Barcode"].values)
    GeneNames = list(MutDF["Hugo_Symbol"].values)
    VariantClasses = list(MutDF["Variant_Classification"].values)
    for Idx in range(len(SampleNames)):
        SampleName = SampleNames[Idx]
        GeneName = GeneNames[Idx]
        VariantClass = VariantClasses[Idx]
        if SampleName not in SampleToMutations:
            SampleToMutations[SampleName] = []
        SampleToMutations[SampleName].append({"Gene":GeneName, "VariantClass":VariantClass})

    return SampleToMutations

def ReadMetabricExpression(ExprPath):
    SampleToExpr = {}
    ExprDF = pd.read_csv(ExprPath,
                         delimiter="\t",
                         low_memory=False,
                         comment="#")
    AllSamples = list(ExprDF.columns[2:])
    for SampleName in AllSamples:
        Genes = list(ExprDF["Hugo_Symbol"].values)
        ExprVec = list(ExprDF[SampleName].values)
        SampleToExpr[SampleName] = {}
        for Idx in range(len(Genes)):
            Gene = Genes[Idx]
            SampleToExpr[SampleName][Gene] = ExprVec[Idx]
    return SampleToExpr
