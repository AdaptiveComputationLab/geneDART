from collections.abc import Iterator
import subprocess
from pathlib import Path
from scipy.stats import ttest_1samp
import numpy as np
from pydeseq2.dds import DeseqDataSet
from pydeseq2.default_inference import DefaultInference
from pydeseq2.ds import DeseqStats
import pandas as pd
import gseapy as gp

def DESeq2(ExprFname: str, PhenoALabels: list[str], PhenoBLabels: list[str], OutputFname: str):
    ExprDF = pd.read_csv(ExprFname).fillna(0)
    GeneCounts = ExprDF.set_index("node")
    Pheno = []
    for Sample in PhenoALabels:
        Datum = {"sample":Sample, "condition":1}
        Pheno.append(Datum)
    for Sample in PhenoBLabels:
        Datum = {"sample":Sample, "condition":2}
        Pheno.append(Datum)

    PhenotypeData = pd.DataFrame(Pheno)
    PhenotypeData = PhenotypeData.set_index("sample")
    GeneCounts = GeneCounts[PhenotypeData.index].T

    SamplesToKeep = ~PhenotypeData.condition.isna()
    GeneCounts = GeneCounts.loc[SamplesToKeep]
    PhenotypeData = PhenotypeData.loc[SamplesToKeep]

    GenesToKeep = GeneCounts.columns[GeneCounts.sum(axis=0) >= 10]
    GeneCounts = GeneCounts[GenesToKeep]

    Inference = DefaultInference(n_cpus = 8)
    Dds = DeseqDataSet(
        counts = GeneCounts,
        metadata = PhenotypeData,
        design = "~condition",
        refit_cooks = True,
        inference = Inference
    )
    Dds.var_names_make_unique()
    Dds.deseq2()
    Ds = DeseqStats(Dds, contrast=["condition", 1, 2], inference=Inference)
    Ds.summary()
    Results = Ds.results_df
    Results.to_csv(OutputFname)

'''
@brief a generator for iterating over undirected node pairs
@param NodeList (list[str]) list of nodes
@yield NodePair (tuple[str, str]) tuple of node pairs
'''
def PairIter(NodeList: list[str]) -> Iterator[tuple[str, str]]:
    NodeList = sorted(NodeList)
    for i in range(len(NodeList)):
        for j in range(i + 1, len(NodeList)):
            yield UndirEdge(NodeList[i], NodeList[j])

'''
@brief  returns an undirected (thus sorted) edge between two nodes
@param  NodeA (str)
@param  NodeB (str)
@return Edge (tuple[str,str])
'''
def UndirEdge(NodeA: str, NodeB: str) -> tuple[str, str]:
    return tuple(sorted([NodeA, NodeB]))

'''
@brief  launches a geneDART run
@param  BinPath (Path)
@param  ExprPath (Path)
@param  PhenoPath (Path)
@param  NetPath (Path)
@param  SamplerPath (Path)
@param  EdgeOutPath (Path)
@param  Thresh (float)
@param  TauSampleSize (float)
@param  Threads (int)
@param  Chains (int)
@param  Seed (int)
'''
def RunGeneDart(BinPath: Path, ExprPath: Path, PhenoPath: Path,
                NetPath: Path, SamplerPath: Path, EdgeOutPath: Path,
                Thresh: float, TauSampleSize: float, Bayes: int,
                Threads: int, Chains: int, Seed: int):
    if(Seed is None):
        Seed = 0
    CmdAsList = ["upcxx-run", "-n", "4",
                 "--", f"{BinPath}",
                 "-e", f"{ExprPath}",
                 "-p", f"{PhenoPath}",
                 "-n", f"{NetPath}",
                 "-s", f"{SamplerPath}",
                 "-eo", f"{EdgeOutPath}",
                 "-t", f"{Thresh}",
                 "-ts", f"{TauSampleSize}",
                 "-b", f"{Bayes}",
                 "-th", f"{Threads}",
                 "-c", f"{Chains}",
                 "-sd", f"{Seed}"]
    subprocess.run(CmdAsList)

'''
@brief  launches a scoreDART run
@param  BinPath (Path)
@param  EdgeProbPath (Path)
@param  OutputPath (Path)
@param  Bayes (int)
@param  Seed (int)
'''
def RunScoreDart(BinPath: Path, EdgeProbPath: Path, OutputPath: Path,
                 Bayes: int, Seed: int):
    if(Seed is None):
        Seed = 0
    CmdAsList = ["upcxx-run", "-n", "4",
                 "--", f"{BinPath}",
                 "-e", f"{EdgeProbPath}",
                 "-o", f"{OutputPath}",
                 "-b", f"{Bayes}",
                 "-s", f"{Seed}"]
    subprocess.run(CmdAsList)

'''
@brief  writes an expression file to disk
@param  ExprA (dict[str|list[float]]) expr data to write
        for pheno A
@param  ExprB (dict[str|list[float]]) expr data to write
        for pheno B
@param  NumSamples (int) number of samples
@param  OutputPath (Path) location to write to
'''
def WriteExprFile(ExprA: dict[str|list[float]],
                  ExprB: dict[str|list[float]],
                  NumSamples: int,
                  OutputPath: Path):
    AllNodes = set(ExprA.keys()).union(set(ExprB.keys()))
    with open(OutputPath, "w") as fp:
        A = ",".join([f"a_{x}" for x in range(NumSamples)])
        B = ",".join([f"b_{x}" for x in range(NumSamples)])
        fp.write(f"node,{A},{B}\n")
        for Node in AllNodes:
            A = ",".join([f"{x}" for x in ExprA[Node]])
            B = ",".join([f"{x}" for x in ExprB[Node]])
            fp.write(f"{Node},{A},{B}\n")

'''
@brief  writes a pheno file
@param  NumSamples (int) number of samples
'''
def WritePhenoFile(NumSamples: int,
                   OutputPath: Path):
    with open(OutputPath, "w") as fp:
        A = ",".join([f"a_{x}" for x in range(NumSamples)])
        B = ",".join([f"b_{x}" for x in range(NumSamples)])
        fp.write(f"{A}\n{B}\n")

'''
@brief  writes a graph to a net file
@param  Rels (dict[tuple[str,str]|int]) relationships in graph
@param  GraphPath (Path) location to write to
'''
def WriteNetworkFile(Rels: dict[tuple[str,str]|int],
                     GraphPath: Path):
    with open(GraphPath, "w") as fp:
        fp.write("nodeA,nodeB\n")
        for NodePair in Rels.keys():
            fp.write(f"{NodePair[0]},{NodePair[1]}\n")

def PathwayTTest(NodeScores: dict[str|float], PathwayNodes: list[str],
                 Alternative = None):
    PopMean = np.mean(list(NodeScores.values()))
    Sample = []
    for PNode in PathwayNodes:
        if PNode not in NodeScores:
            Sample.append(0.0)
        else:
            Sample.append(NodeScores[PNode])

    Result = ttest_1samp(Sample, PopMean, alternative=Alternative)
    return Result

def SSGSEA(NodeScores: dict[str|float], Pathways: dict[str|list[str]]):
    Data = pd.Series(NodeScores)
    Result = gp.ssgsea(data=Data,
                       gene_sets=Pathways,
                       outdir=None,
                       sample_norm_method='rank',
                       no_plot=True)
    return Result

def PreRank(NodeScores: dict[str|float], Pathways: dict[str|list[str]]):
    Data = pd.Series(NodeScores).sort_values(ascending = False)
    # Data = Data.apply(lambda x: np.log2(1.0 + x))
    print(Data.head())
    Result =  gp.prerank(rnk=Data,
                         gene_sets=Pathways,
                         threads=4,
                         min_size=5,
                         max_size=1000,
                         permutation_num=1000,
                         outdir=None,
                         verbose=True)
    return Result
