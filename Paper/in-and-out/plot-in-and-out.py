import argparse
import logging
import textwrap

import pandas            as pd
import numpy             as np
import matplotlib.pyplot as plt

from pathlib     import Path
from scipy.stats import wilcoxon

from sklearn.metrics import roc_auc_score, RocCurveDisplay

def ParseArgs():
    Desc = '''plots geneDART results based on in-group and out-group'''
    Parser = argparse.ArgumentParser(description=Desc)
    Parser.add_argument(
               "--results_dir",
               "-r",
               type = str,
               required=True
           )
    Parser.add_argument(
               "--plots_dir",
               "-p",
               type = str,
               required=True
           )
    Args = Parser.parse_args()
    return Args

def SetupLogging():
    logging.basicConfig(
                level = logging.INFO,
                format = '%(asctime)s - %(levelname)s - %(message)s'
            )

def get_targets(target_path: Path) -> dict[str | list[str]]:
    df = pd.read_csv(target_path)
    experiments = list(df["Experiment"].values)
    targets     = list(df["Gene"].values)
    result = {}
    for i in range(len(experiments)):
        if experiments[i] not in result:
            result[experiments[i]] = []
        result[experiments[i]].append(targets[i])
    return result

def get_ranking(
        gse: str, 
        method: str,
        rank_key: str,
        reverse: bool,
        results_dir: Path) -> dict[str|int]:
    method_to_suffix = {}
    method_to_suffix["deseq2"] = "deseq2"
    method_to_suffix["dice"] = "dice_scores"
    method_to_suffix["geneDART"] = "node_scores"
    suffix = method_to_suffix[method]

    scores_df = pd.read_csv(results_dir / f"{gse}_{suffix}.csv")
    scores = list(scores_df[rank_key].values)
    genes  = list(scores_df["node"].values)
    gene_to_score = {genes[i]:np.abs(scores[i]) for i in range(len(scores))}

    ### filter out zero score genes to correctly tie them for
    ### last place
    if method == "geneDART":
        filtered_g2s = {}
        eps = 1e-15
        for gene, score in gene_to_score.items():
            if score >= eps:
                filtered_g2s[gene] = score
        gene_to_score = filtered_g2s

    genes = list(gene_to_score.keys())
    sorted_genes = sorted(
                       genes,
                       key = lambda x: gene_to_score[x],
                       reverse = reverse
                   )
    return {genes[i]:sorted_genes.index(genes[i]) for i in range(len(genes))}

def pretty_array(x):
    r = ""
    for i in range(len(x) - 1):
        r += str(x[i]) + ","
    r += str(x[-1])
    return r

def rec_at_k(k: float,
              x) -> float:
    numerator = np.sum(x < k)
    denominator = len(x)
    return numerator / denominator
def get_tpr(  fpr: float,
              x) -> float:
    numerator = np.sum(x < fpr)
    denominator = len(x)
    return numerator / denominator

def violin(rank_vecs, positions, labels, colors, plots_path):
    plt.rcParams["font.size"] = 24
    plt.figure(figsize=(16, 16))
    boxPlot = plt.violinplot(rank_vecs,
                             positions=positions,
                             widths=1.25,
                             showmeans=True)
    for i in range(len(rank_vecs)):
        x = [positions[i]]*len(rank_vecs[i])
        y = rank_vecs[i]
        plt.scatter(x, y, color = "black", alpha = 0.5)
    plt.ylim([0.0, 1.0])
    LabelNames = ["\n".join(textwrap.wrap(x, 16)) for x in labels]
    for patch, color in zip(boxPlot["bodies"], colors):
        patch.set_facecolor(color)
    plt.ylabel("Relative Rank of Target Gene")
    plt.ylim([1.05, -0.05])
    plt.yticks([1.0, 0.0], ["Least Enriched", "Most Enriched"])
    plt.xticks(positions, LabelNames, rotation=30)
    plt.tight_layout()
    plt.savefig(plots_path / "violin-ranks.svg", dpi=300)
    plt.close()

def main():
    SetupLogging()
    Args = ParseArgs()

    results_path = Path(Args.results_dir)
    plots_path   = Path(Args.plots_dir)
    target_path = results_path / "TargetGenes.csv"

    gse_to_tgt = get_targets(target_path)
    methods = []
    methods.append(("deseq2",   "padj",           False))
    methods.append(("deseq2",   "log2FoldChange", True))
    methods.append(("dice",     "EnsembleScore",  True))
    methods.append(("geneDART", "centr",          True))

    method_to_label = {}
    method_to_label["geneDART:centr"]        = "geneDART driver score"
    method_to_label["deseq2:padj"]           = "PyDESeq2 adj. p-value"
    method_to_label["deseq2:log2FoldChange"] = "PyDESeq2 log-fold change"
    method_to_label["dice:EnsembleScore"]    = "DiCE Ensemble Score"

    method_to_color = {}
    method_to_color["geneDART:centr"]        = "C0"
    method_to_color["deseq2:padj"]           = "#6ead37"
    method_to_color["deseq2:log2FoldChange"] = "#30fc0c"
    method_to_color["dice:EnsembleScore"]    = "C4"

    method_to_rec_plot = {}

    v_rank_vecs = []
    v_positions = []
    v_labels    = []
    v_colors    = []

    idx = 0
    for method in methods:
        all_gses = sorted(list(gse_to_tgt.keys()))
        all_tgts = []
        for exp in all_gses:
            for atgt in gse_to_tgt[exp]:
                all_tgts.append(atgt)
        x = []
        y = []
        tgt_to_rank_vec = {}

        classifier_true = []
        classifier_score = []
        for gse in all_gses:
            ranks = get_ranking(
                        gse,
                        method[0],
                        method[1],
                        method[2],
                        results_path)
            for gene in ranks:
                if gene in gse_to_tgt[gse]:
                    classifier_true.append(1.0)
                else:
                    classifier_true.append(0.0)
                classifier_score.append( 1.0 - (float(ranks[gene]) / float(len(ranks))) )
            for tgt in gse_to_tgt[gse]:
                if tgt not in ranks:
                    x.append(1.0)
                else:
                    x.append(float(ranks[tgt]) / float(len(ranks)))
            for atgt in all_tgts:
                if atgt not in tgt_to_rank_vec:
                    tgt_to_rank_vec[atgt] = []
                if atgt not in ranks:
                    tgt_to_rank_vec[atgt].append(1.0)
                else:
                    tgt_to_rank_vec[atgt].append(float(ranks[atgt]) / float(len(ranks)))
        x = np.array(x)
        y = np.array(
                   [np.mean(tgt_to_rank_vec[x]) for x in all_tgts]
               )
        big_y = []
        for atg in all_tgts:
            big_y.extend(tgt_to_rank_vec[atg])
        big_y = np.array(big_y)

        v_rank_vecs.append(x)
        v_positions.append((2+1.5)*idx)
        v_labels.append(f"{method[0]}:{method[1]}:in")
        v_colors.append(method_to_color[f"{method[0]}:{method[1]}"])

        v_rank_vecs.append(big_y)
        v_positions.append((2+1.5)*idx + 1.5)
        v_labels.append(f"{method[0]}:{method[1]}:out")
        v_colors.append(method_to_color[f"{method[0]}:{method[1]}"])

        result = wilcoxon(x, y, alternative="less")
        rr     = 1.0 / (x + 1.0)
        # mrr    = np.mean(1.0 / (x+1.0))
        mrr = np.mean(1.0 - x)
        print("========")
        print(f"x =  {pretty_array(x)}")
        print(f"y =  {pretty_array(y)}")
        print(f"rr = {pretty_array(rr)}")
        print("wilcoxon test statistics")
        print(f"method: {method[0]}:{method[1]}")
        print(f"stat:   {result.statistic}")
        print(f"pval:   {result.pvalue}")
        print(f"mrr:    {mrr}")
        print("========\n")

        ks  = []
        rec = []
        fprs = []
        tprs = []
        for k in np.arange(0, 1.0, 0.01):
            ks.append(k)
            rec.append(rec_at_k(k, x))
            fprs.append(k)
            tprs.append(get_tpr(k, x))
        data = {"k": ks, "rec": rec, "fprs": fprs, "tprs": tprs,
                "ctrue": classifier_true, "cscore": classifier_score}
        method_to_rec_plot[f"{method[0]}:{method[1]}"] = data

        idx += 1

    plt.rcParams.update({'font.size': 20})
    plt.figure(figsize=(12,12))
    for method, data in method_to_rec_plot.items():
        RocCurveDisplay.from_predictions(data["ctrue"], data["cscore"])
        plt.title(method)
        plt.savefig(plots_path / f"{method}_auc.png")
        plt.close()
        auc = roc_auc_score(data["ctrue"], data["cscore"])
        plt.plot(data["fprs"],
                 data["tprs"],
                 label = f"{method_to_label[method]} AUC = {auc:.3f}",
                 color = method_to_color[method],
                 lw=5.0)
    plt.plot([-2.0, 2.0], [-2.0, 2.0], "--", color="black")
    plt.xlim([0.0, 1.0])
    plt.ylim([0.0, 1.0])
    plt.xlabel("False Positive Rate")
    plt.ylabel("True Positive Rate")
    plt.legend()
    plt.savefig(plots_path / "aucroc.svg", dpi = 300)

    violin(v_rank_vecs,
           v_positions,
           v_labels,
           v_colors,
           plots_path)

if __name__ == "__main__":
    main()
