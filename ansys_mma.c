/***************************************************************************
*      Fixed-force compliance minimization for the ANSYS cantilever.       *
***************************************************************************/

#include "ansys_mma_mesh.c"

#define MMA_MIN_DESIGNS 20
#define MMA_PROBE_COUNT 6

typedef struct OptMmaRunStruct {
    double ObjectiveSign, MinVolumeRatio;
    OptMmaMeshStruct Mesh;
    OptMmaVariableStruct *Vars;
    double *X, *Previous, *Older, *Trial, *Move;
    int Count, Solves, Accepted, Best, ReplayThrough;
    double BestC, BestV;
    FILETIME BestStart;
    char History[OPT_MAX_PATH];
} OptMmaRunStruct;

typedef struct OptMmaModelStruct {
    const OptMmaVariableStruct *Vars;
    const double *Center;
    double Value, Scale, Offset;
    int Volume;
} OptMmaModelStruct;

/* All NLopt callbacks use the same normalized, anchored affine model. */
static double EvaluateMmaModel(unsigned n, const double *X, double *Grad,
                               void *Data)
{
    const OptMmaModelStruct *Model = Data;
    double Value = Model -> Value * Model -> Scale + Model -> Offset;
    unsigned i;

    for (i = 0; i < n; ++i) {
        double Slope = Model -> Scale * (Model -> Volume ?
               Model -> Vars[i].DVolume : Model -> Vars[i].DCompliance);

        if (Grad != NULL)
            Grad[i] = Slope;
        Value += Slope * (X[i] - Model -> Center[i]);
    }
    return Value;
}

static void ApplyMmaThickness(OptWorkflowStateStruct *Opt,
                              const OptMmaRunStruct *Run, const double *X)
{
    int i, j;

    for (i = 0; i < Run -> Count; ++i) {
        for (j = 0; j < Run -> Vars[i].Count; ++j) {
            int Id = Run -> Vars[i].Members[j];

            Opt -> Lattice.Tiles[Id / MMA_ARMS].SubTiles[Id % MMA_ARMS].Thickness = X[i];
        }
    }
    CreateLegacyDataFile(Opt);
}

static int MmaHistory(const OptMmaRunStruct *Run, const char *Kind,
                      int Variable, double C, double V, double Predicted,
                      double Change, const char *Status)
{
    char Line[OPT_MAX_LINE];

    snprintf(Line, sizeof(Line), "%d,%s,%d,%.17g,%.17g,%.17g,%.17g,%s",
             Run -> Solves, Kind, Variable, C, V, Predicted, Change, Status);
    return OptWriteLine(Run -> History, Line, TRUE);
}

/* Generates an INP and screens its C3D8 volume before a Workbench solve. */
static int PrepareMmaGeometry(OptWorkflowStateStruct *Opt,
                               OptMmaRunStruct *Run, double *Volume)
{
    int i;

    *Volume = 0.0;
    OptFormatNowHMS(Opt -> TimeIritStart);
    if (!RunIRITIntegrated(Opt, 0))
        return FALSE;
    if (Opt -> Lattice.FEMTopologyBound) {
        if (!RefreshAnsysMesh(Opt))
            return FALSE;
    }
    else if (!InitializePersistentTopology(Opt) ||
             !BuildMmaMesh(Opt, &Run -> Mesh)) {
        fprintf(stderr, "MMA requires fixed topology on an axis-aligned affine beam.\n");
        return FALSE;
    }
    OptFormatNowHMS(Opt -> TimeIritFinish);
    for (i = 0; i < Opt -> FEM.ElementCount; ++i) {
        double V, U;

        if (!MmaElement(Opt, &Run -> Mesh, i, FALSE, FALSE, &V, &U))
            return FALSE;
        *Volume += V;
    }
    return isfinite(*Volume) && *Volume > 0.0;
}

static int MmaReplayBudget(const OptConfigStruct *Config)
{
    char Path[OPT_MAX_PATH], Line[OPT_MAX_LINE];
    int Solves = 0;
    OptPathJoin(Path, sizeof(Path), Config -> MmaResumeFolder, Config -> SummaryFile);
    FILE *F = fopen(Path, "r");
    while (F && !Solves && fgets(Line, sizeof(Line), F))
        sscanf(Line, "FinishReason,MMA solve budget reached,Iteration,%d", &Solves);
    if (F) fclose(F);
    return Solves > 0 && Solves < Config -> MaxIterations ? Solves : -1;
}

static int MmaInputsMatch(const char *Generated, const char *Archived)
{
    FILE *A = fopen(Generated, "rb"), *B = fopen(Archived, "rb");
    char Left[16384], Right[16384];
    size_t N;
    int Ok = A && B;
    while (Ok && (N = fread(Left, 1, sizeof(Left), A)) > 0)
        Ok = fread(Right, 1, N, B) == N && !memcmp(Left, Right, N);
    Ok = Ok && feof(A) && fgetc(B) == EOF && !ferror(A) && !ferror(B);
    if (A) fclose(A);
    if (B) fclose(B);
    return Ok;
}

static int SolveMmaDesign(OptWorkflowStateStruct *Opt, OptMmaRunStruct *Run,
                           const char *RunFolder)
{
    if (Run -> Solves >= Opt -> Config.MaxIterations)
        return FALSE;
    Opt -> CurrentIteration = ++Run -> Solves;
    if (Run -> Solves <= Run -> ReplayThrough) {
        OptConfigStruct Saved = Opt -> Config;
        char Folder[OPT_MAX_PATH], Deck[OPT_MAX_PATH];
        snprintf(Folder, sizeof(Folder), "%s/Run_%d", Saved.MmaResumeFolder, Run -> Solves);
        OptPathJoin(Deck, sizeof(Deck), Folder, OptPathFileName(Saved.InpFile));
        if (!AddAnsysStructuralDefinition(Opt) || !MmaInputsMatch(Saved.InpFile, Deck))
            return FALSE; /* Never import displacements for a different deck. */
        OptPathJoin(Deck, sizeof(Deck), Folder, AnsysDisplacementCsv);
        strcpy(Opt -> Config.WorkDir, Folder);
        OptPathJoin(Opt -> Config.DesignParametersFile, OPT_MAX_PATH, Folder, OptPathFileName(Saved.DesignParametersFile));
        int Ok = AnsysResultIsCurrent(Opt, Deck) && ImportAnsysBenchmarkResults(Opt);
        Opt -> Config = Saved;
        strcpy(Opt -> TimeSimulationFinish, "replay");
        return Ok && OrganizeResults(Opt, Folder, RunFolder, Run -> Solves);
    }
    if (!RunSimulation(Opt))
        return FALSE;
    OptFormatNowHMS(Opt -> TimeSimulationFinish);
    return ImportAnsysBenchmarkResults(Opt) &&
           OrganizeResults(Opt, Opt -> Config.WorkDir, RunFolder, Run -> Solves);
}

/* Restores the accepted design and its solved results after trial solves. */
static int RestoreMmaDesign(OptWorkflowStateStruct *Opt,
                             const OptMmaRunStruct *Run,
                             const char *RunFolder)
{
    const char *Files[] = { Opt -> Config.InpFile, Opt -> Config.DesignParametersFile,
                           AnsysDisplacementCsv, "Strain Energy.txt", "Volume.txt" };
    char Folder[OPT_MAX_PATH], Name[48];
    int i;

    snprintf(Name, sizeof(Name), "Run_%d", Run -> Best);
    OptPathJoin(Folder, sizeof(Folder), RunFolder, Name);
    for (i = 0; i < (int) (sizeof(Files) / sizeof(Files[0])); ++i) {
        char Source[OPT_MAX_PATH], Target[OPT_MAX_PATH];
        const char *Path = Files[i];

        if (i >= 2) {
            OptPathJoin(Target, sizeof(Target), Opt -> Config.WorkDir, Path);
            Path = Target;
        }
        OptPathJoin(Source, sizeof(Source), Folder, OptPathFileName(Path));
        if (!CopyFileA(Source, Path, FALSE)) {
            fprintf(stderr, "MMA: could not restore %s from the accepted run.\n", Path);
            return FALSE;
        }
    }
    Opt -> CurrentIteration = Run -> Best;
    Opt -> AnsysSolveStarted = Run -> BestStart;
    if (!RefreshAnsysMesh(Opt) || !ImportAnsysBenchmarkResults(Opt))
        return FALSE;
    UpdateTileAnalysisData(Opt);
    ApplyMmaThickness(Opt, Run, Run -> X);
    return TRUE;
}

/* Picks energetic variables across three W regions and distinct orientations. */
static int PickMmaProbe(const OptWorkflowStateStruct *Opt, const OptMmaRunStruct *R,
                         int Slot, const int *Used)
{
    int i, j, Best = -1, NxNy = Opt -> Config.LatticeCountU * Opt -> Config.LatticeCountV;
    int W = Opt -> Config.LatticeCountW, BestPriority = -1;
    double Score = -1.0;

    for (i = 0; i < R -> Count; ++i) {
        int Arm = R -> Vars[i].Members[0];
        int Row = Arm / MMA_ARMS / NxNy;
        int Region = 3 * Row / W, Axis = (Arm % MMA_ARMS) / 2;
        int Priority = Region == Slot / 2 ? 2 : 0;
        double Weight = fabs(R -> Vars[i].DCompliance);

        for (j = 0; j < Slot && Used[j] != i; ++j)
            ;
        if (j < Slot)
            continue;
        if (Slot % 2 && Axis != (R -> Vars[Used[Slot - 1]].Members[0] % MMA_ARMS) / 2)
            ++Priority;
        if (Priority > BestPriority || (Priority == BestPriority && Weight > Score)) {
            Best = i;
            Score = Weight;
            BestPriority = Priority;
        }
    }
    return Best;
}

static int ValidateMmaGradients(OptWorkflowStateStruct *Opt, OptMmaRunStruct *R,
                                const char *RunFolder, const double *Center,
                                const char *Stage)
{
    const double Steps[] = { 0.0001, 0.001, 0.01 };
    int k, j, Used[MMA_PROBE_COUNT], Ok = TRUE;
    int Probes = IRIT_MIN(MMA_PROBE_COUNT, R -> Count);

    if (Opt -> Config.MaxIterations - R -> Solves < 2 * Probes) {
        fprintf(stderr, "MMA: the remaining solve budget cannot validate gradients.\n");
        return FALSE;
    }
    fprintf(stderr, "MMA %s gradient validation needs %d structural solves. "
                    "Probe meshes are validation samples.\n", Stage, 2 * Probes);
    if (!LoadLegacyGeometryData(Opt, Opt -> Config.DataNewFile))
        return FALSE;
    for (k = 0; k < Probes; ++k) {
        int i = Used[k] = PickMmaProbe(Opt, R, k, Used);

        for (j = 0; j < (int) (sizeof(Steps) / sizeof(Steps[0])); ++j) {
            double DC, DV;

            if (MmaVariableSlope(Opt, &R -> Mesh, &R -> Vars[i], Center[i],
                                 Steps[j], &DC, &DV))
                fprintf(stderr, "MMA step check variable %d: h/t %.4g, "
                        "dC %.9g, dV %.9g.\n", i, Steps[j], DC, DV);
        }
    }
    UnloadLegacyGeometryData(Opt);
    for (k = 0; Ok && k < Probes; ++k) {
        int i = Used[k];
        double H = 0.005 * Center[i], C0, V0, V, DC, DV;
        double A = (float) IRIT_MAX(Opt -> Config.MinimumThickness, Center[i] - H);
        double B = (float) IRIT_MIN(MMA_MAX_THICKNESS, Center[i] + H);
        double RefC = R -> Vars[i].DCompliance, RefV = R -> Vars[i].DVolume;

        fprintf(stderr, "MMA %s gradient check %d/%d for variable %d "
                        "(structural solves %d and %d).\n",
                Stage, k + 1, Probes, i, R -> Solves + 1, R -> Solves + 2);
        memcpy(R -> Trial, Center, (size_t) R -> Count * sizeof(double));
        R -> Trial[i] = A;
        ApplyMmaThickness(Opt, R, R -> Trial);
        if (!PrepareMmaGeometry(Opt, R, &V) || !SolveMmaDesign(Opt, R, RunFolder))
            return FALSE;
        C0 = Opt -> Compliance;
        V0 = Opt -> TotalVolume;
        if (!MmaHistory(R, "FD minus", i, C0, V0, 0.0, Center[i] - A, "Probe"))
            return FALSE;
        R -> Trial[i] = B;
        ApplyMmaThickness(Opt, R, R -> Trial);
        if (!PrepareMmaGeometry(Opt, R, &V) || !SolveMmaDesign(Opt, R, RunFolder))
            return FALSE;
        DC = (Opt -> Compliance - C0) / (B - A);
        DV = (Opt -> TotalVolume - V0) / (B - A);
        Ok = isfinite(DC) && isfinite(DV) &&
             fabs(DC - RefC) <= 0.10 * IRIT_MAX(fabs(DC), fabs(RefC)) +
                                1.0e-5 * Opt -> BaselineCompliance / (B - A) &&
             fabs(DV - RefV) <= 0.03 * IRIT_MAX(fabs(DV), fabs(RefV)) +
                                1.0e-6 * Opt -> BaselineVolume / (B - A);
        fprintf(stderr, "MMA FD variable %d: dC local %.9g, ANSYS %.9g; "
                "dV local %.9g, ANSYS %.9g (%s).\n", i, RefC, DC, RefV, DV,
                Ok ? "pass" : "fail");
        if (!MmaHistory(R, "FD plus", i, Opt -> Compliance, Opt -> TotalVolume,
                        -RefC * (B - A), B - Center[i], Ok ? "Pass" : "Fail"))
            return FALSE;
    }
    return Ok;
}

static int WriteMmaGradients(const OptMmaRunStruct *R, const char *RunFolder)
{
    char Name[48], Path[OPT_MAX_PATH];
    FILE *F;
    int i, Ok = TRUE;

    snprintf(Name, sizeof(Name), "MMAGradients_%d.csv", R -> Best);
    OptPathJoin(Path, sizeof(Path), RunFolder, Name);
    F = fopen(Path, "w");
    if (F == NULL)
        return FALSE;
    Ok = fprintf(F, "Variable,Member1,Member2,Thickness,dCdt,dVdt,Move\n") >= 0;
    for (i = 0; Ok && i < R -> Count; ++i) {
        const OptMmaVariableStruct *V = &R -> Vars[i];

        Ok = fprintf(F, "%d,%d,%d,%.17g,%.17g,%.17g,%.17g\n", i,
                     V -> Members[0], V -> Count == 2 ? V -> Members[1] : -1,
                     R -> X[i], V -> DCompliance, V -> DVolume, R -> Move[i]) >= 0;
    }
    return fclose(F) == 0 && Ok;
}

static int ProposeMmaDesign(const OptWorkflowStateStruct *Opt, OptMmaRunStruct *R,
                            double *Change, double *Improvement)
{
    OptMmaModelStruct C = { R -> Vars, R -> X, R -> BestC,
                           R -> ObjectiveSign / Opt -> BaselineCompliance, 0.0, FALSE };
    OptMmaModelStruct Upper = { R -> Vars, R -> X, R -> BestV,
                                1.0 / Opt -> BaselineVolume, -1.0, TRUE };
    OptMmaModelStruct Lower = { R -> Vars, R -> X, R -> BestV,
                               -1.0 / Opt -> BaselineVolume, R -> MinVolumeRatio, TRUE };
    nlopt_opt MMA = nlopt_create(NLOPT_LD_MMA, (unsigned) R -> Count);
    double MinObj = 0.0;
    int i, Ok;

    if (MMA == NULL)
        return FALSE;
    Ok = nlopt_set_min_objective(MMA, EvaluateMmaModel, &C) > 0 &&
         nlopt_add_inequality_constraint(MMA, EvaluateMmaModel, &Upper, 1.0e-8) > 0 &&
         nlopt_add_inequality_constraint(MMA, EvaluateMmaModel, &Lower, 1.0e-8) > 0 &&
         /* The normalized objective is shared over many small arm moves. */
         nlopt_set_param(MMA, "rho_init", 0.05 / R -> Count) > 0 &&
         nlopt_set_xtol_rel(MMA, 1.0e-8) > 0 && nlopt_set_maxeval(MMA, 250) > 0;
    for (i = 0; Ok && i < R -> Count; ++i) {
        double T = R -> X[i];

        R -> Trial[i] = T;
        Ok = nlopt_set_lower_bound(MMA, i,
                  IRIT_MAX(Opt -> Config.MinimumThickness, T * (1.0 - R -> Move[i]))) > 0 &&
             nlopt_set_upper_bound(MMA, i,
                  IRIT_MIN(MMA_MAX_THICKNESS, T * (1.0 + R -> Move[i]))) > 0;
    }
    if (Ok) {
        nlopt_result Status = nlopt_optimize(MMA, R -> Trial, &MinObj);

        Ok = Status > 0 && isfinite(MinObj) &&
             EvaluateMmaModel(R -> Count, R -> Trial, NULL, &Upper) <= 1.0e-6 &&
             EvaluateMmaModel(R -> Count, R -> Trial, NULL, &Lower) <= 1.0e-6;
    }
    *Change = 0.0;
    for (i = 0; Ok && i < R -> Count; ++i) {
        double Delta = fabs(R -> Trial[i] - R -> X[i]);

        Ok = isfinite(R -> Trial[i]) && R -> Trial[i] >= Opt -> Config.MinimumThickness &&
             R -> Trial[i] <= MMA_MAX_THICKNESS && Delta <= R -> X[i] * R -> Move[i] + 1.0e-10;
        *Change = IRIT_MAX(*Change, Delta);
    }
    *Improvement = Ok ? (R -> ObjectiveSign * R -> BestC / Opt -> BaselineCompliance - MinObj) *
                       Opt -> BaselineCompliance : 0.0;
    nlopt_destroy(MMA);
    return Ok && *Change > 1.0e-9;
}

/* Corrects local-model volume drift within the same bounds as the proposal. */
static int FitMmaCandidateVolume(OptWorkflowStateStruct *Opt, OptMmaRunStruct *R,
                                  double *Candidate, double *V, double *Change,
                                  double *Predicted)
{
    const double Target = (1.0 - 0.3 * (1.0 - R -> MinVolumeRatio)) * Opt -> BaselineVolume;
    double Low = -MMA_MAX_THICKNESS, High = MMA_MAX_THICKNESS, Shift = 0.0;
    int Pass, i;

    for (Pass = 0; Pass < 9; ++Pass) {
        for (i = 0; i < R -> Count; ++i) {
            double Min = IRIT_MAX(Opt -> Config.MinimumThickness,
                                  R -> X[i] * (1.0 - R -> Move[i]));
            double Max = IRIT_MIN(MMA_MAX_THICKNESS,
                                  R -> X[i] * (1.0 + R -> Move[i]));
            double T = R -> Trial[i] + Shift;

            Candidate[i] = IRIT_MAX(Min, IRIT_MIN(Max, T));
        }
        ApplyMmaThickness(Opt, R, Candidate);
        if (!PrepareMmaGeometry(Opt, R, V))
            return FALSE;
        if (*V / Opt -> BaselineVolume <= 1.000001 &&
            *V / Opt -> BaselineVolume >= R -> MinVolumeRatio - 1.0e-6) {
            *Change = *Predicted = 0.0;
            for (i = 0; i < R -> Count; ++i) {
                double T = Candidate[i], Step = T - R -> X[i];

                R -> Trial[i] = T;
                *Change = IRIT_MAX(*Change, fabs(Step));
                *Predicted -= R -> ObjectiveSign * R -> Vars[i].DCompliance * Step;
            }
            return *Change > 1.0e-9 && *Predicted > 0.0;
        }
        if (*V > Target)
            High = Shift;
        else
            Low = Shift;
        /* A quadratic volume estimate gives the first correction. Tighten
         * the bracket if bounds or junction geometry limit that estimate. */
        Shift += 0.17 * (sqrt(Target / *V) - 1.0);
        if (Shift <= Low || Shift >= High)
            Shift = 0.5 * (Low + High);
    }
    return FALSE;
}

static void AcceptMmaDesign(OptWorkflowStateStruct *Opt, OptMmaRunStruct *R,
                             const double *X)
{
    int i;

    if (R -> Accepted > 0) {
        for (i = 0; i < R -> Count; ++i) {
            double NewStep = X[i] - R -> X[i], Prior = R -> X[i] - R -> Previous[i];
            double Older = R -> Previous[i] - R -> Older[i];

            if (R -> Accepted > 1 && NewStep * Prior < 0.0)
                R -> Move[i] *= 0.7;
            else if (R -> Accepted > 2 && Prior * Older > 0.0 && NewStep * Prior > 0.0)
                R -> Move[i] = IRIT_MIN(0.10, 1.2 * R -> Move[i]);
            R -> Move[i] = IRIT_MAX(1.0e-4, R -> Move[i]);
        }
        memcpy(R -> Older, R -> Previous, (size_t) R -> Count * sizeof(double));
        memcpy(R -> Previous, R -> X, (size_t) R -> Count * sizeof(double));
        memcpy(R -> X, X, (size_t) R -> Count * sizeof(double));
    }
    R -> Best = Opt -> CurrentIteration;
    R -> BestC = Opt -> Compliance;
    R -> BestV = Opt -> TotalVolume;
    R -> BestStart = Opt -> AnsysSolveStarted;
    ++R -> Accepted;
}

/* Archives an accepted uniform or heterogeneous model, plus its inputs. */
static int WriteMmaBestDesign(const OptWorkflowStateStruct *Opt,
                              const OptMmaRunStruct *R, const char *RunFolder)
{
    char Path[OPT_MAX_PATH], Line[OPT_MAX_LINE];

    OptPathJoin(Path, sizeof(Path), RunFolder, "MMABest.csv");
    snprintf(Line, sizeof(Line), "Run,AcceptedDesigns,StructuralSolves,ComplianceJ,VolumeM3\n"
             "%d,%d,%d,%.17g,%.17g", R -> Best, R -> Accepted, R -> Solves,
             (double) Opt -> Compliance, (double) Opt -> TotalVolume);
    return OptWriteLine(Path, Line, FALSE);
}

static int RunAnsysMMAWorkflow(OptWorkflowStateStruct *Opt, const char *RunFolder)
{
    OptMmaRunStruct R = { 0 };
    int i, Retry = 0, Small = 0, QualifiedHeterogeneous = FALSE, Ok = FALSE;
    int Total = Opt -> Lattice.TileCount * MMA_ARMS;
    double V, *Candidate = NULL;
    const char *Finish = "MMA initialization or baseline failed";

    R.ObjectiveSign = Opt -> Config.MmaMaximizeCompliance ? -1.0 : 1.0;
    R.MinVolumeRatio = 1.0 - (Opt -> Config.MmaVolumeTolerance > 0.0 ?
                              Opt -> Config.MmaVolumeTolerance : 0.005);

    if (Opt -> LMin != MMA_ARMS || Opt -> LDef != 0 ||
        Opt -> Config.MaxIterations < 2 * MMA_PROBE_COUNT + 2) {
        fprintf(stderr, "ANSYS MMA requires an unskinned cross lattice and "
                "at least %d solves for baseline qualification.\n",
                2 * MMA_PROBE_COUNT + 2);
        return FALSE;
    }
    OptPathJoin(R.History, sizeof(R.History), RunFolder, "MMAHistory.csv");
    R.ReplayThrough = Opt -> Config.MmaResumeFolder[0] ? MmaReplayBudget(&Opt -> Config) : 0;
    if (R.ReplayThrough < 0 || (R.ReplayThrough && OptFileExists(R.History))) {
        fprintf(stderr, "MMA resume needs a completed budget-limited archive, a larger total budget and a new run folder.\n");
        return FALSE;
    }
    R.Vars = OptAllocZero((size_t) Total, sizeof(*R.Vars));
    R.X = OptAllocZero((size_t) Total * 6, sizeof(double));
    if (R.Vars == NULL || R.X == NULL)
        goto Cleanup;
    R.Count = BuildMmaVariables(Opt, R.Vars);
    if (R.Count == 0)
        goto Cleanup;
    R.Previous = R.X + Total;
    R.Older = R.Previous + Total;
    R.Trial = R.Older + Total;
    R.Move = R.Trial + Total;
    Candidate = R.Move + Total;
    for (i = 0; i < R.Count; ++i) {
        R.X[i] = R.Previous[i] = R.Older[i] = Opt -> Config.InitialThickness;
        R.Move[i] = 0.05;
    }
    if (!OptWriteLine(R.History, "Solve,Kind,Variable,ComplianceJ,VolumeM3,"
                        "PredictedImprovementJ,ThicknessChange,Status", FALSE) ||
        !InitLegacyDataFile(Opt) || !PrepareMmaGeometry(Opt, &R, &V) ||
        !SolveMmaDesign(Opt, &R, RunFolder))
        goto Cleanup;
    AcceptMmaDesign(Opt, &R, R.X);
    if (!MmaHistory(&R, "Baseline", -1, R.BestC, R.BestV, 0.0, 0.0, "Accepted") ||
        !WriteMmaBestDesign(Opt, &R, RunFolder))
        goto Cleanup;
    Finish = "MMA failed baseline element or gradient validation";
    if (!CheckMmaElementModel(Opt, &R.Mesh) ||
        !ComputeMmaGradients(Opt, &R.Mesh, R.Vars, R.X, R.Count) ||
        !ValidateMmaGradients(Opt, &R, RunFolder, R.X, "baseline") ||
        !RestoreMmaDesign(Opt, &R, RunFolder) || !WriteMmaGradients(&R, RunFolder))
        goto Cleanup;
    fprintf(stderr, "MMA baseline validation passed. Starting design trials "
                    "after %d structural solves.\n", R.Solves);

    while (R.Solves < Opt -> Config.MaxIterations && Retry < 10) {
        double Change, Predicted, TrialC, TrialV;
        int Status = FALSE;

        Finish = "MMA failed while processing a trial design";
        if (ProposeMmaDesign(Opt, &R, &Change, &Predicted)) {
            if (FitMmaCandidateVolume(Opt, &R, Candidate, &V, &Change, &Predicted)) {
                if (!SolveMmaDesign(Opt, &R, RunFolder))
                    goto Cleanup;
                TrialC = Opt -> Compliance;
                TrialV = Opt -> TotalVolume;
                Status = TrialV / Opt -> BaselineVolume <= 1.000001 &&
                         TrialV / Opt -> BaselineVolume >= R.MinVolumeRatio - 1.0e-6 &&
                         R.ObjectiveSign * (R.BestC - TrialC) > 0.0 &&
                         R.ObjectiveSign * (R.BestC - TrialC) >= 0.05 * Predicted;
                if (!MmaHistory(&R, "MMA trial", -1, TrialC, TrialV, Predicted,
                                Change, Status ? "Feasible improvement" : "Rejected"))
                    goto Cleanup;
            }
            else if (!MmaHistory(&R, "Geometry trial", -1, 0.0, V, Predicted,
                                 Change, "Rejected before solve"))
                goto Cleanup;
        }
        if (!Status) {
            for (i = 0; i < R.Count; ++i)
                R.Move[i] *= 0.5;
            ++Retry;
            continue;
        }

        Retry = 0;
        memcpy(Candidate, R.Trial, (size_t) R.Count * sizeof(double));
        if (!QualifiedHeterogeneous) {
            int TrialRun = Opt -> CurrentIteration;
            FILETIME TrialStart = Opt -> AnsysSolveStarted;
            OptMmaRunStruct TrialState = R;

            TrialState.X = Candidate;
            TrialState.Best = TrialRun;
            TrialState.BestStart = TrialStart;
            fprintf(stderr, "MMA trial Run_%d improved compliance from %.9g J "
                            "to %.9g J. Checking its gradients before acceptance.\n",
                    TrialRun, R.BestC, (double) Opt -> Compliance);
            Finish = "MMA failed heterogeneous element or gradient validation";
            if (!CheckMmaElementModel(Opt, &R.Mesh) ||
                !ComputeMmaGradients(Opt, &R.Mesh, R.Vars, Candidate, R.Count) ||
                !ValidateMmaGradients(Opt, &R, RunFolder, Candidate, "first trial") ||
                !RestoreMmaDesign(Opt, &TrialState, RunFolder))
                goto Cleanup;
            QualifiedHeterogeneous = TRUE;
        }
        else if (!CheckMmaElementModel(Opt, &R.Mesh)) {
            Finish = "MMA element validation failed on a trial design";
            goto Cleanup;
        }

        if (Change <= Opt -> Config.ThicknessChangeTolerance &&
            R.ObjectiveSign * (R.BestC - Opt -> Compliance) / Opt -> BaselineCompliance <= 1.0e-3)
            ++Small;
        else
            Small = 0;
        AcceptMmaDesign(Opt, &R, Candidate);
        if (!MmaHistory(&R, "MMA design", -1, R.BestC, R.BestV, Predicted,
                        Change, "Accepted") || !WriteMmaBestDesign(Opt, &R, RunFolder))
            goto Cleanup;
        fprintf(stderr, "MMA accepted thickness update %d from Run_%d "
                        "after %d structural solves (compliance %.9g J).\n",
                R.Accepted - 1, R.Best, R.Solves, R.BestC);
        if (R.Accepted >= MMA_MIN_DESIGNS && Small >= Opt -> Config.ConvergenceIterations) {
            Finish = "MMA converged";
            Ok = TRUE;
            goto Cleanup;
        }
        Finish = "MMA local differentiation failed";
        if (R.Solves < Opt -> Config.MaxIterations &&
            (!ComputeMmaGradients(Opt, &R.Mesh, R.Vars, R.X, R.Count) ||
             !WriteMmaGradients(&R, RunFolder)))
            goto Cleanup;
    }
    Finish = Retry >= 10 ? "MMA stalled within move limits" : "MMA solve budget reached";
    Ok = QualifiedHeterogeneous;

Cleanup:
    if (R.Best > 0 && (!RestoreMmaDesign(Opt, &R, RunFolder) ||
                        !WriteMmaBestDesign(Opt, &R, RunFolder))) {
        Finish = "MMA could not restore the best solved design";
        Ok = FALSE;
    }
    OptWriteFinishReason(Opt, Finish, R.Solves);
    fprintf(stderr, "%s. Accepted designs %d, structural solves %d.\n",
            Finish, R.Accepted, R.Solves);
    FreeMmaMesh(&R.Mesh);
    IritFree(R.Vars);
    IritFree(R.X);
    return Ok;
}
