/***************************************************************************
*    Local geometry and frozen-displacement derivatives for ANSYS MMA.      *
***************************************************************************/

#define MMA_ARMS 6
#define MMA_MAX_THICKNESS 0.22
#define MMA_MESH_TOL 1.0e-9

typedef struct OptMmaVariableStruct {
    int Members[2], Count;
    CagdRType DCompliance, DVolume;
} OptMmaVariableStruct;

typedef struct OptMmaMeshStruct {
    int (*Nodes)[8], (*NodeTiles)[2], *SampleNodes, *Stamp;
    IrtPtType *Probe, Origin, Step;
    int ProbeId;
    CagdRType Shear, Bulk;
} OptMmaMeshStruct;

/* Existing neighbour groups provide one independent value per connection. */
static int BuildMmaVariables(const OptWorkflowStateStruct *Opt,
                             OptMmaVariableStruct *Vars)
{
    int i, j, Count = Opt -> Lattice.NeighbourGroupCount;
    int Total = Opt -> Lattice.TileCount * MMA_ARMS;

    for (i = 0; i < Count; ++i) {
        const OptNeighbourGroupStruct *Group = &Opt -> Lattice.NeighbourGroups[i];

        if (Group -> Count != 2)
            return 0;
        Vars[i].Count = Group -> Count;
        for (j = 0; j < Group -> Count; ++j) {
            int Id = Group -> SubTileIds[j];

            if (Id < 0 || Id % Opt -> L >= MMA_ARMS)
                return 0;
            Vars[i].Members[j] = Id / Opt -> L * MMA_ARMS + Id % Opt -> L;
            if (Vars[i].Members[j] >= Total)
                return 0;
        }
    }
    for (i = 0; i < Total; ++i) {
        for (j = 0; j < Opt -> Lattice.NeighbourGroupCount; ++j) {
            if (Vars[j].Members[0] == i || Vars[j].Members[1] == i)
                break;
        }
        if (j == Opt -> Lattice.NeighbourGroupCount) {
            Vars[Count].Count = 1;
            Vars[Count++].Members[0] = i;
        }
    }
    return Count;
}

/* A local affine sample must reproduce the actual INP coordinates. */
static int MmaAffineMap(const OptWorkflowStateStruct *Opt,
                         OptMmaMeshStruct *Mesh)
{
    const IritTrivTVStruct *TV = Opt -> DefMap;
    IrtPtType A, B, P;
    CagdRType Lo[3], Hi[3];
    int i, j, Grid[3];

    if (Opt -> DefMapCount != 1 || !IRIT_TRIV_IS_BEZIER_TV(TV) ||
        TV -> PType != IRIT_CAGD_PT_E3_TYPE || TV -> ULength != 2 ||
        TV -> VLength != 2 || TV -> WLength != 2)
        return FALSE;
    Grid[0] = Opt -> Config.LatticeCountU;
    Grid[1] = Opt -> Config.LatticeCountV;
    Grid[2] = Opt -> Config.LatticeCountW;
    IritTrivTVDomain(TV, &Lo[0], &Hi[0], &Lo[1], &Hi[1], &Lo[2], &Hi[2]);
    IRIT_TRIV_TV_EVAL_E3(TV, Lo[0], Lo[1], Lo[2], A);
    IRIT_TRIV_TV_EVAL_E3(TV, Hi[0], Hi[1], Hi[2], B);
    for (i = 0; i < 3; ++i) {
        if (B[i] <= A[i])
            return FALSE;
        Mesh -> Origin[i] = A[i] * Opt -> Config.Scale;
        Mesh -> Step[i] = (B[i] - A[i]) * Opt -> Config.Scale / Grid[i];
    }
    for (i = 0; i < 8; ++i) {
        const int *C = Hex8Corners[i];

        IRIT_TRIV_TV_EVAL_E3(TV, C[0] ? Hi[0] : Lo[0],
                             C[1] ? Hi[1] : Lo[1], C[2] ? Hi[2] : Lo[2], P);
        for (j = 0; j < 3; ++j) {
            if (fabs(P[j] - (C[j] ? B[j] : A[j])) * Opt -> Config.Scale >
                MMA_MESH_TOL)
                return FALSE;
        }
    }
    return TRUE;
}

static void FreeMmaMesh(OptMmaMeshStruct *Mesh)
{
    IritFree(Mesh -> Nodes);
    IritFree(Mesh -> NodeTiles);
    IritFree(Mesh -> SampleNodes);
    IritFree(Mesh -> Stamp);
    IritFree(Mesh -> Probe);
}

static int BuildMmaMesh(const OptWorkflowStateStruct *Opt, OptMmaMeshStruct *M)
{
    OptResultRowStruct *Index;
    int i, j, Nodes = Opt -> FEM.NodeCount, Elts = Opt -> FEM.ElementCount;
    size_t Samples = (size_t) Opt -> Config.MeshSample;
    CagdRType E = Opt -> Config.YoungsModulus, Nu = Opt -> Config.PoissonRatio;
    int Ok = TRUE;

    M -> Shear = E / (2.0 * (1.0 + Nu));
    M -> Bulk = E / (3.0 * (1.0 - 2.0 * Nu));
    M -> Nodes = OptAllocZero((size_t) Elts, sizeof(*M -> Nodes));
    M -> NodeTiles = OptAllocZero((size_t) Nodes, sizeof(*M -> NodeTiles));
    Samples *= Samples * Samples * Opt -> L * Opt -> Lattice.TileCount;
    M -> SampleNodes = OptAllocZero(Samples, sizeof(*M -> SampleNodes));
    M -> Stamp = OptAllocZero((size_t) Nodes, sizeof(*M -> Stamp));
    M -> Probe = OptAllocZero((size_t) Nodes, sizeof(*M -> Probe));
    if (!M -> Nodes || !M -> NodeTiles || !M -> SampleNodes || !M -> Stamp ||
        !M -> Probe || !MmaAffineMap(Opt, M))
        return FALSE;
    memset(M -> SampleNodes, 0xff, Samples * sizeof(*M -> SampleNodes));
    Index = BuildResultIndex(&Opt -> FEM, TRUE);
    if (Index == NULL)
        return FALSE;
    for (i = 0; i < Nodes; ++i)
        M -> NodeTiles[i][0] = M -> NodeTiles[i][1] = -1;
    for (i = 0; Ok && i < Elts; ++i) {
        const OptElementStruct *Elem = &Opt -> FEM.Elements[i];

        for (j = 0; j < 8; ++j) {
            OptResultRowStruct *Row = FindResultRow(Index, Nodes, Elem -> NodeIds[j]);
            int *Tiles;

            if (Row == NULL) {
                Ok = FALSE;
                break;
            }
            M -> Nodes[i][j] = Row -> Index;
            Tiles = M -> NodeTiles[Row -> Index];
            if (Tiles[0] == -1)
                Tiles[0] = Elem -> OwnerTileIndex;
            else if (Tiles[0] != Elem -> OwnerTileIndex) {
                if (Tiles[1] != -1 && Tiles[1] != Elem -> OwnerTileIndex) {
                    Ok = FALSE;
                    break;
                }
                Tiles[1] = Elem -> OwnerTileIndex;
            }
        }
    }
    IritFree(Index);
    return Ok;
}

static void MmaNodePoint(const OptNodeStruct *Node, IrtPtType P)
{
    P[0] = Node -> X;
    P[1] = Node -> Y;
    P[2] = Node -> Z;
}

static int MmaPointsMatch(const IrtPtType A, const IrtPtType B)
{
    return fabs(A[0] - B[0]) <= MMA_MESH_TOL &&
           fabs(A[1] - B[1]) <= MMA_MESH_TOL &&
           fabs(A[2] - B[2]) <= MMA_MESH_TOL;
}

/* Resolves a local sample by position once, using persistent tile ownership. */
static int MatchMmaSample(const OptWorkflowStateStruct *Opt,
                           const OptMmaMeshStruct *M, int Tile,
                           const IrtPtType Point)
{
    const OptTileStruct *T = &Opt -> Lattice.Tiles[Tile];
    int j, e, n;

    for (j = 0; j < T -> SubTileCount; ++j) {
        const OptSubTileStruct *Sub = &T -> SubTiles[j];

        for (e = 0; e < Sub -> ElementCount; ++e) {
            for (n = 0; n < 8; ++n) {
                int Node = M -> Nodes[Sub -> FirstElementIndex + e][n];
                IrtPtType X;

                MmaNodePoint(&Opt -> FEM.Nodes[Node], X);
                if (MmaPointsMatch(Point, X))
                    return Node;
            }
        }
    }
    return -1;
}

/* Samples the same unskinned tile builder that feeds the normal INP export. */
static int ProbeMmaTile(OptWorkflowStateStruct *Opt, OptMmaMeshStruct *M,
                         int Tile, int Other, int Reference)
{
    int i, p, Patch = 0, Ok = TRUE, N = Opt -> Config.MeshSample;
    size_t PerPatch = (size_t) N * N * N;
    UserMicroLocalDataStruct Local = { 0 };
    IritUserMicroPreProcessTileCBStruct Callback = { 0 };
    IrtPtType P0;
    IritPrsrObjectStruct *Geometry;
    const IritTrivTVStruct *TV;

    Local.Opt = Opt;
    Local.Quiet = TRUE;
    Local.Counts[0] = Opt -> Config.LatticeCountU;
    Local.Counts[1] = Opt -> Config.LatticeCountV;
    Local.Counts[2] = Opt -> Config.LatticeCountW;
    Callback.TileIdxs[0] = Tile % Local.Counts[0];
    Callback.TileIdxs[1] = (Tile / Local.Counts[0]) % Local.Counts[1];
    Callback.TileIdxs[2] = Tile / (Local.Counts[0] * Local.Counts[1]);
    Callback.CBFuncData = &Local;
    IritMiscMatGenMatUnifScale(1.0, Callback.Mat);
    for (i = 0; i < 3; ++i)
        P0[i] = M -> Origin[i] + M -> Step[i] * Callback.TileIdxs[i];
    Geometry = PreProcessTile(NULL, &Callback);
    if (Geometry == NULL)
        return FALSE;

    for (TV = Geometry -> U.Trivars; Ok && TV != NULL && Patch < Opt -> L;
         TV = TV -> Pnext, ++Patch) {
        int *SampleNodes = &M -> SampleNodes[(Tile * Opt -> L + Patch) * PerPatch];
        IrtPtType Lo, Hi;

        IritTrivTVDomain(TV, &Lo[0], &Hi[0], &Lo[1], &Hi[1], &Lo[2], &Hi[2]);
        for (p = 0; Ok && p < (int) PerPatch; ++p) {
            IrtPtType R, P, X;
            int Node, Offset[3] = { p % N, (p / N) % N, p / (N * N) };
            const int *Tiles;

            for (i = 0; i < 3; ++i)
                R[i] = Lo[i] + (Hi[i] - Lo[i]) * Offset[i] / (N - 1);
            IRIT_TRIV_TV_EVAL_E3(TV, R[0], R[1], R[2], P);
            for (i = 0; i < 3; ++i)
                P[i] = P0[i] + P[i] * M -> Step[i];

            if (SampleNodes[p] < 0 && Reference)
                SampleNodes[p] = MatchMmaSample(Opt, M, Tile, P);
            Node = SampleNodes[p];
            if (Node < 0) {
                fprintf(stderr, "MMA: unmapped sample on tile %d, patch %d, grid %d "
                        "(%.12g, %.12g, %.12g).\n", Tile, Patch, p, P[0], P[1], P[2]);
                Ok = FALSE;
                break;
            }
            Tiles = M -> NodeTiles[Node];
            MmaNodePoint(&Opt -> FEM.Nodes[Node], X);
            if (Reference || (Tiles[1] != -1 &&
                (Tiles[0] == Tile ? Tiles[1] : Tiles[0]) != Other))
                Ok = MmaPointsMatch(P, X);
            if (M -> Stamp[Node] == M -> ProbeId)
                Ok = Ok && MmaPointsMatch(P, M -> Probe[Node]);
            else {
                IRIT_PT_COPY(M -> Probe[Node], P);
                M -> Stamp[Node] = M -> ProbeId;
            }
            if (!Ok)
                fprintf(stderr, "MMA: inconsistent sample on tile %d, patch %d, "
                        "node %d (reference=%d).\n", Tile, Patch,
                        Opt -> FEM.Nodes[Node].Id, Reference);
        }
    }
    IritPrsrFreeObject(Geometry);
    if (Reference && Ok) {
        const OptTileStruct *T = &Opt -> Lattice.Tiles[Tile];

        for (i = 0; Ok && i < T -> SubTileCount; ++i) {
            const OptSubTileStruct *Sub = &T -> SubTiles[i];
            int e, n;

            for (e = 0; Ok && e < Sub -> ElementCount; ++e)
                for (n = 0; Ok && n < 8; ++n) {
                    int Node = M -> Nodes[Sub -> FirstElementIndex + e][n];

                    Ok = M -> Stamp[Node] == M -> ProbeId;
                }
        }
    }
    return Ok && Patch == Opt -> L;
}

static int MmaElement(const OptWorkflowStateStruct *Opt, OptMmaMeshStruct *M,
                      int Element, int LocalGeometry, int WithEnergy,
                      CagdRType *V, CagdRType *U)
{
    CagdRType X[8][3], D[8][3];
    int i;

    for (i = 0; i < 8; ++i) {
        int N = M -> Nodes[Element][i];
        const OptNodeStruct *Node = &Opt -> FEM.Nodes[N];

        if (LocalGeometry && M -> Stamp[N] == M -> ProbeId)
            IRIT_PT_COPY(X[i], M -> Probe[N]);
        else
            MmaNodePoint(Node, X[i]);
        if (WithEnergy)
            IRIT_PT_COPY(D[i], Node -> Displacement);
    }
    if (!WithEnergy) {
        for (i = 0; i < 8; ++i) {
            CagdRType R[3], J, Ignored[3][3];
            int d;

            for (d = 0; d < 3; ++d)
                R[d] = 2.0 * Hex8Corners[i][d] - 1.0;
            if (!Hex8Kinematics(X, NULL, R, &J, Ignored))
                return FALSE;
        }
    }
    return EvaluateAnsysHex8(X, WithEnergy ? D : NULL, M -> Shear, M -> Bulk,
                             V, U);
}

/* Uses measured ANSYS data to qualify the local B-bar implementation. */
static int CheckMmaElementModel(const OptWorkflowStateStruct *Opt,
                                 OptMmaMeshStruct *M)
{
    CagdRType ErrorV = 0.0, ErrorU = 0.0, MaxV = 0.0, MaxU = 0.0;
    CagdRType TotalU = 0.5 * Opt -> Compliance;
    int i, Count = Opt -> FEM.ElementCount;

    for (i = 0; i < Count; ++i) {
        const OptElementStruct *Elem = &Opt -> FEM.Elements[i];
        CagdRType V, U, DV, DU;

        if (!MmaElement(Opt, M, i, FALSE, TRUE, &V, &U))
            return FALSE;
        DV = fabs(V - Elem -> Volume);
        DU = fabs(U - Elem -> StrainEnergy);
        ErrorV += DV;
        ErrorU += DU;
        MaxV = IRIT_MAX(MaxV, DV / Elem -> Volume);
        if (Elem -> StrainEnergy > 0.01 * TotalU / Count)
            MaxU = IRIT_MAX(MaxU, DU / Elem -> StrainEnergy);
    }
    fprintf(stderr, "MMA Hex8 vs ANSYS: normalized volume error %.4g, "
            "energy error %.4g, maximum element errors %.4g and %.4g.\n",
            (double) (ErrorV / Opt -> TotalVolume), (double) (ErrorU / TotalU),
            (double) MaxV, (double) MaxU);
    return ErrorV <= 1.0e-3 * Opt -> TotalVolume && MaxV <= 0.01 &&
           ErrorU <= 0.01 * TotalU && MaxU <= 0.10;
}

static int ProbeMmaVariable(OptWorkflowStateStruct *Opt, OptMmaMeshStruct *M,
                            const OptMmaVariableStruct *Var, float T,
                            CagdRType *V, CagdRType *U)
{
    int i, j, e, Ok = TRUE, Tiles[2] = { -1, -1 };
    float Saved[2];

    ++M -> ProbeId;
    *V = *U = 0.0;
    for (i = 0; i < Var -> Count; ++i) {
        int Arm = Var -> Members[i];

        Tiles[i] = Arm / MMA_ARMS;
        Saved[i] = Opt -> Legacy.Data[Arm][1];
        Opt -> Legacy.Data[Arm][1] = T;
    }
    for (i = 0; Ok && i < Var -> Count; ++i) {
        const OptTileStruct *Tile = &Opt -> Lattice.Tiles[Tiles[i]];

        Ok = ProbeMmaTile(Opt, M, Tiles[i], Tiles[1 - i], FALSE);
        for (j = 0; Ok && j < Tile -> SubTileCount; ++j) {
            const OptSubTileStruct *Sub = &Tile -> SubTiles[j];

            for (e = 0; Ok && e < Sub -> ElementCount; ++e) {
                CagdRType EV, EU;

                Ok = MmaElement(Opt, M, Sub -> FirstElementIndex + e,
                                TRUE, TRUE, &EV, &EU);
                if (Ok) {
                    *V += EV;
                    *U += EU;
                }
            }
        }
    }
    for (i = 0; i < Var -> Count; ++i)
        Opt -> Legacy.Data[Var -> Members[i]][1] = Saved[i];
    return Ok;
}

static int MmaVariableSlope(OptWorkflowStateStruct *Opt, OptMmaMeshStruct *M,
                            const OptMmaVariableStruct *Var, double X,
                            double RelStep, double *DC, double *DV)
{
    double H = RelStep * X, V0, V1, U0, U1;
    float A = (float) IRIT_MAX(Opt -> Config.MinimumThickness, X - H);
    float B = (float) IRIT_MIN(MMA_MAX_THICKNESS, X + H);

    if (B <= A || !ProbeMmaVariable(Opt, M, Var, A, &V0, &U0) ||
                   !ProbeMmaVariable(Opt, M, Var, B, &V1, &U1))
        return FALSE;
    *DC = -2.0 * (U1 - U0) / ((double) B - A);
    *DV = (V1 - V0) / ((double) B - A);
    return isfinite(*DC) && isfinite(*DV);
}

static int ComputeMmaGradients(OptWorkflowStateStruct *Opt, OptMmaMeshStruct *M,
                                OptMmaVariableStruct *Vars, const double *X,
                                int Count)
{
    int i, Ok = LoadLegacyGeometryData(Opt, Opt -> Config.DataNewFile);

    for (i = 0; Ok && i < Opt -> Lattice.TileCount; ++i) {
        ++M -> ProbeId;
        Ok = ProbeMmaTile(Opt, M, i, -1, TRUE);
        if (!Ok)
            fprintf(stderr, "MMA: local samples differ from INP on tile %d.\n", i);
    }
    for (i = 0; Ok && i < Count; ++i) {
        Ok = MmaVariableSlope(Opt, M, &Vars[i], X[i], 0.001,
                              &Vars[i].DCompliance, &Vars[i].DVolume);
        if (!Ok)
            fprintf(stderr, "MMA: failed geometry perturbation for variable %d.\n", i);
    }
    UnloadLegacyGeometryData(Opt);
    return Ok;
}
