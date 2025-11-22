import pandas as pd
import networkx as nx
import numpy as np
import argparse

# Parse command line arguments
parser = argparse.ArgumentParser(
    description='Generate test data for DART: random network, expression data, and phenotype labels.'
)
parser.add_argument('-n', '--nodes', type=int, required=True, help='Number of nodes in the network')
parser.add_argument('-p', '--edgeProb', type=float, required=True, help='Edge probability for Erdos-Renyi graph (0.0-1.0)')
parser.add_argument('-a', '--changeProb', type=float, required=True, help='Change probability for expression data (0.0-1.0)')

args = parser.parse_args()
n = args.nodes
p = args.edgeProb
a = args.changeProb

### generate a random network
G = nx.erdos_renyi_graph(n, p)
with open("testGraph.csv", "w") as fp:
    fp.write("nodeA,nodeB\n")
    for edge in G.edges():
        fp.write("node_{},node_{}\n".format(edge[0], edge[1]))

node_list = ["node_{}".format(x) for x in list(G.nodes())]

### generate random expression data
num_samples = 5
with open("testExpr.csv", "w") as fp:
    header = ["node"]
    for i in range(2*num_samples):
        header.append("sample_{}".format(i))
    headerstr = ",".join(header)
    fp.write("{}\n".format(headerstr))
    for i in range(len(node_list)):
        expr = np.random.random(size=(2*num_samples))
        if np.random.random() < a:
            expr[num_samples:] = np.array([10.0]*num_samples)
            print(i)
        expr = list(expr)
        exprs = [str(x) for x in expr]
        vecstr = ",".join(exprs)
        fp.write("{},{}\n".format(node_list[i], vecstr))

### write pheno file
with open("testPheno.csv", "w") as fp:
    lineA = ",".join(["sample_{}".format(x) for x in range(num_samples)])
    lineB = ",".join(["sample_{}".format(x) for x in range(num_samples, 2*num_samples)])
    fp.write("{}\n{}\n".format(lineA, lineB))
