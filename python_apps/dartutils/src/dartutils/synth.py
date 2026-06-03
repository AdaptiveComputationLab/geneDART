import numpy as np

from . import alg

'''
@brief  generates a random synthetic coexpression graph
@param  NumNodes (int) number of nodes in the graph
@param  EdgeProb (float) probability of any particular pair of nodes
        sharing an edge, indicating coexpression
@param  Rng (numpy rng) random number generator
@return Rels (dict[tuple[str,str]|int]) indicating the positive
        or negative coexpression
'''
def GenSynthRels(NumNodes: int,
                 EdgeProb: float,
                 Rng) -> dict[tuple[str,str]|int]:
    Rels = {}
    NodeList = [str(x) for x in range(NumNodes)]
    for NodePair in alg.PairIter(NodeList):
        if(Rng.random() < EdgeProb):
            Rels[NodePair] = 1
    return Rels

'''
@brief  generates expression vectors for nodes given their relationships
@param  NodeList (list[str]) list of nodes
@param  Rels (dict[tuple[str,str]|int]) relationships dict
@param  NumSamples (int) samples per expr vec
@param  DiffSteps (int) number of steps to perform diffusion
@param  DiffRate (float) diffusion rate
@param  Scale (float) initial scale of expression values
@param  Rng (numpy rng) random number generator
@return Expr (tuple(dict[str|list[float]], dict[str|list[float]])) base and result expression vectors
'''
def GenExprData(NodeList: list[str],
                Rels: dict[tuple[str,str]|int],
                NumSamples: int,
                DiffSteps: int,
                DiffRate: float,
                Scale: float,
                Rng,
                BaseExpr: dict[str|list[float]] = None) -> tuple[dict[str|list[float]], dict[str|list[float]]]:
    Neighbors = {}
    for Node in NodeList:
        Neighbors[Node] = set()
    for NodePair in Rels.keys():
        Neighbors[NodePair[0]].add(NodePair[1])
        Neighbors[NodePair[1]].add(NodePair[0])

    Expr = {}
    for Node in NodeList:
        if BaseExpr is not None:
            Expr[Node] = BaseExpr[Node]
        else:
            Expr[Node] = list(Scale*Rng.random(size=NumSamples))
    BaseExpr = {}
    NextExpr = {}
    for Node in NodeList:
        NextExpr[Node] = list(np.zeros(shape = NumSamples))
        BaseExpr[Node] = np.array(Expr[Node])
    
    for i in range(DiffSteps):
        for Node in NodeList:
            NextExpr[Node] = Expr[Node]
            for Nbr in Neighbors[Node]:
                Edge = alg.UndirEdge(Node,Nbr)
                Rel = Rels[Edge]
                A = np.array(Expr[Node])
                B = np.array(Expr[Nbr])
                Move = []
                for idx in range(len(A)):
                    if(B[idx] > A[idx]):
                        Move.append(1.0*float(Rel))
                    else:
                        Move.append(-1.0*float(Rel))
                Move = np.array(Move)
                Update = np.array(NextExpr[Node])
                Change = DiffRate*Move
                Update += Change
                NextExpr[Node] = list(Update)

        for Node in NodeList:
            Expr[Node] = NextExpr[Node]
    return BaseExpr, Expr

'''
@brief  shifts data so that the minimum is at zero
@param  Expr (dict[str|list[float]]) expression data
@return Result (dict[str|list[float]]) shifted expr data
'''
def ReZero(Expr: dict[str|list[float]]) -> dict[str|list[float]]:
    ListOfExpr = []
    for Node, ExprVec in Expr.items():
        ListOfExpr.append(ExprVec)

    ExprMatrix = np.array(ListOfExpr)
    Mins = np.abs(np.min(ExprMatrix, axis=0))
    Result = {}
    for Node, ExprVec in Expr.items():
        Result[Node] = []
        for i in range(len(ExprVec)):
            Result[Node].append(ExprVec[i] + Mins[i])
    return Result

'''
@brief  mutates node relationships
@param  Rels (dict[tuple[str,str]|int]) rels to mutate
@param  MutationRate (float) mutation rate
@param  Rng (numpy rng) random number generator
@return Result (tuple[list[tuple[str,str]],dict[tuple[str,str]|int]]) list of changed edges and dict of mutated rels
'''
def MutateRels(Rels: dict[tuple[str,str]|int],
               MutationRate: float,
               Rng) -> tuple[list[tuple[str,str]], dict[tuple[str|str]|int]]:
    Result = {}
    Changed = []
    for NodePair, Rel in Rels.items():
        Result[NodePair] = Rel
        if(Rng.random() < MutationRate):
            Result[NodePair] *= -1.0
            Changed.append(NodePair)
    return Changed, Result
