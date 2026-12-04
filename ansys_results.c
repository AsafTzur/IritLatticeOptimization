/***************************************************************************
*        ANSYS fixed-force benchmark result import for the optimizer.       *
***************************************************************************/

typedef struct OptAnsysResultRowStruct {
    int Id, Index;
    CagdBType Seen;
    CagdRType Values[3];
} OptAnsysResultRowStruct;

/***************************************************************************
* DESCRIPTION:                                                             *
* Orders result rows by mesh ID without changing persistent mesh order.      *
***************************************************************************/
static int CompareAnsysResultIds(const void *A, const void *B)
{
    int Left = ((const OptAnsysResultRowStruct *) A) -> Id;
    int Right = ((const OptAnsysResultRowStruct *) B) -> Id;

    return (Left > Right) - (Left < Right);
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Writes the identity the exporter must return for the current solve.       *
***************************************************************************/
static int WriteAnsysResultRequest(OptWorkflowStateStruct *Opt)
{
    char Path[OPT_MAX_PATH], Request[OPT_MAX_LINE];

    snprintf(Opt -> AnsysResultToken, sizeof(Opt -> AnsysResultToken),
             "%.80s-%lu-%d", Opt -> FolderName,
             (unsigned long) GetCurrentProcessId(), Opt -> CurrentIteration);
    snprintf(Request, sizeof(Request), "RunToken\n%s", Opt -> AnsysResultToken);
    OptPathJoin(Path, sizeof(Path), Opt -> Config.WorkDir, "AnsysRequest.csv");
    return OptWriteLine(Path, Request, FALSE);
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Tests whether an output was written for the current result request.       *
***************************************************************************/
static int AnsysResultIsCurrent(const OptWorkflowStateStruct *Opt,
                                const char *Path)
{
    char RequestPath[OPT_MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA Request, Result;

    OptPathJoin(RequestPath, sizeof(RequestPath), Opt -> Config.WorkDir,
                "AnsysRequest.csv");
    return GetFileAttributesExA(RequestPath, GetFileExInfoStandard, &Request) &&
           GetFileAttributesExA(Path, GetFileExInfoStandard, &Result) &&
           CompareFileTime(&Result.ftLastWriteTime,
                           &Request.ftLastWriteTime) >= 0;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Opens a benchmark CSV and checks its header, allowing a UTF-8 BOM.         *
***************************************************************************/
static FILE *OpenAnsysResult(const OptWorkflowStateStruct *Opt,
                            const char *Name, const char *Header)
{
    char Path[OPT_MAX_PATH], Line[OPT_MAX_LINE];
    FILE *File;

    OptPathJoin(Path, sizeof(Path), Opt -> Config.WorkDir, Name);
    if (!AnsysResultIsCurrent(Opt, Path)) {
        fprintf(stderr, "ANSYS: output is missing or older than the request: "
                "%s.\n", Path);
        return NULL;
    }
    File = fopen(Path, "r");
    if (File != NULL) {
        if (fgets(Line, sizeof(Line), File) != NULL) {
            const char *Text = OptTrim(Line);

            if (strncmp(Text, "\xef\xbb\xbf", 3) == 0)
                Text += 3;
            if (strcmp(Text, Header) == 0)
                return File;
        }
        fclose(File);
    }
    fprintf(stderr, "ANSYS: cannot read %s with header %s.\n", Path, Header);
    return NULL;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Reads a fixed number of finite, unquoted CSV values. Empty fields fail.    *
***************************************************************************/
static int ParseAnsysValues(char *Text, int Count, CagdRType *Values)
{
    int i;

    for (i = 0; i < Count; ++i) {
        char *Comma = strchr(Text, ',');

        if ((Comma != NULL) != (i + 1 < Count))
            return FALSE;
        if (Comma != NULL)
            *Comma = '\0';
        if (!OptParseReal(Text, &Values[i]) || !isfinite(Values[i]))
            return FALSE;
        if (Comma != NULL)
            Text = Comma + 1;
    }
    return TRUE;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Rejects missing or stale completion markers before consuming results.     *
***************************************************************************/
static int CheckAnsysResultToken(const OptWorkflowStateStruct *Opt)
{
    FILE *File = OpenAnsysResult(Opt, "AnsysSolved.csv",
                                "RunToken,LoadStep,Substep");
    char Line[OPT_MAX_LINE];
    int Ok = FALSE;

    if (File == NULL)
        return FALSE;
    if (fgets(Line, sizeof(Line), File) != NULL) {
        char *Comma = strchr(Line, ',');
        CagdRType Step[2];

        if (Comma != NULL) {
            *Comma = '\0';
            Ok = Opt -> AnsysResultToken[0] != '\0' &&
                 strcmp(OptTrim(Line), Opt -> AnsysResultToken) == 0 &&
                 ParseAnsysValues(Comma + 1, 2, Step) &&
                 Step[0] == 1.0 && Step[1] >= 1.0 &&
                 floor(Step[1]) == Step[1] && fgetc(File) == EOF &&
                 !ferror(File);
        }
    }
    fclose(File);
    if (!Ok)
        fprintf(stderr, "ANSYS: missing or invalid current-solve identity.\n");
    return Ok;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Imports results by ID and rejects unknown, repeated or missing IDs.       *
***************************************************************************/
static int ReadAnsysRows(const OptWorkflowStateStruct *Opt, const char *Name,
                         const char *Header, OptAnsysResultRowStruct *Rows,
                         int Count, int Columns, int Complete)
{
    FILE *File = OpenAnsysResult(Opt, Name, Header);
    char Line[OPT_MAX_LINE];
    int i, LineNumber = 1, Found = 0, Ok = TRUE;

    if (File == NULL)
        return FALSE;
    for (i = 0; i < Count; ++i)
        Rows[i].Seen = FALSE;
    while (Ok && fgets(Line, sizeof(Line), File) != NULL) {
        char *End, *Text = OptTrim(Line);
        long Id;
        OptAnsysResultRowStruct Key, *Row;

        ++LineNumber;
        if (*Text == '\0')
            continue;
        errno = 0;
        Id = strtol(Text, &End, 10);
        if (End == Text || errno == ERANGE || Id <= 0 || Id > INT_MAX) {
            Ok = FALSE;
            break;
        }
        while (isspace((unsigned char) *End))
            ++End;
        Key.Id = (int) Id;
        Row = bsearch(&Key, Rows, (size_t) Count, sizeof(*Rows),
                      CompareAnsysResultIds);
        if (*End != ',' || Row == NULL || Row -> Seen ||
            !ParseAnsysValues(End + 1, Columns, Row -> Values)) {
            Ok = FALSE;
            break;
        }
        Row -> Seen = TRUE;
        ++Found;
    }
    if (ferror(File))
        Ok = FALSE;
    fclose(File);
    if (!Ok)
        fprintf(stderr, "ANSYS: invalid row or mesh ID in %s at line %d.\n",
                Name, LineNumber);
    else if (Complete && Found != Count) {
        fprintf(stderr, "ANSYS: %s contains %d of %d mesh IDs.\n",
                Name, Found, Count);
        Ok = FALSE;
    }
    return Ok;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Creates an ID index for the persistent node or element array.             *
***************************************************************************/
static OptAnsysResultRowStruct *BuildAnsysResultIndex(
    const OptFEMModelStruct *FEM, int Nodes)
{
    int i, Count = Nodes ? FEM -> NodeCount : FEM -> ElementCount;
    OptAnsysResultRowStruct *Rows = OptAllocZero((size_t) Count, sizeof(*Rows));

    if (Rows == NULL)
        return NULL;
    for (i = 0; i < Count; ++i) {
        Rows[i].Id = Nodes ? FEM -> Nodes[i].Id : FEM -> Elements[i].Id;
        Rows[i].Index = i;
    }
    qsort(Rows, (size_t) Count, sizeof(*Rows), CompareAnsysResultIds);
    for (i = 1; i < Count; ++i) {
        if (Rows[i - 1].Id == Rows[i].Id) {
            fprintf(stderr, "ANSYS: duplicate IRIT mesh ID %d.\n", Rows[i].Id);
            IritFree(Rows);
            return NULL;
        }
    }
    return Rows;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Imports directional displacements and checks actual loads and reactions.  *
***************************************************************************/
static int ReadAnsysNodalResults(OptWorkflowStateStruct *Opt,
                                OptAnsysResultRowStruct *Rows,
                                CagdRType *Compliance)
{
    int i, d, Count = Opt -> FEM.NodeCount;
    CagdRType Resultant[3] = { 0.0 }, Reactions[3];
    char Line[OPT_MAX_LINE];
    FILE *File;
    int Ok;

    if (!ReadAnsysRows(Opt, "Displacements.csv", "NodeID,Ux,Uy,Uz", Rows,
                       Count, 3, TRUE))
        return FALSE;
    for (i = 0; i < Count; ++i) {
        OptNodeStruct *Node = &Opt -> FEM.Nodes[Rows[i].Index];

        memcpy(Node -> Displacement, Rows[i].Values, sizeof(Node -> Displacement));
    }
    if (!ReadAnsysRows(Opt, "AppliedForces.csv", "NodeID,Fx,Fy,Fz", Rows,
                       Count, 3, FALSE))
        return FALSE;
    *Compliance = 0.0;
    for (i = 0; i < Count; ++i) {
        OptNodeStruct *Node = &Opt -> FEM.Nodes[Rows[i].Index];

        for (d = 0; d < 3; ++d) {
            CagdRType Actual = Rows[i].Seen ? Rows[i].Values[d] : 0.0;
            CagdRType Expected = d == 1 ? Node -> FixedForceY : 0.0;

            if (fabs(Actual - Expected) > 1.0e-6 * IRIT_MAX(1.0, fabs(Expected))) {
                fprintf(stderr, "ANSYS: unexpected force at node %d, DOF %d "
                        "(%.9g N, expected %.9g N).\n", Node -> Id, d + 1,
                        (double) Actual, (double) Expected);
                return FALSE;
            }
            Node -> AppliedForce[d] = Actual;
            Resultant[d] += Actual;
            *Compliance += Actual * Node -> Displacement[d];
        }
    }
    File = OpenAnsysResult(Opt, "Reactions.csv", "Fx,Fy,Fz");
    if (File == NULL)
        return FALSE;
    Ok = fgets(Line, sizeof(Line), File) != NULL &&
         ParseAnsysValues(Line, 3, Reactions) && fgetc(File) == EOF &&
         !ferror(File);
    fclose(File);
    for (d = 0; Ok && d < 3; ++d)
        Ok = fabs(Resultant[d] + Reactions[d]) <=
             1.0e-3 * fabs(Opt -> Config.AnsysFixedForceY);
    if (!Ok)
        fprintf(stderr, "ANSYS: clamp reactions do not balance the load.\n");
    return Ok;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Imports integrated elastic energy and undeformed volume for every solid.  *
***************************************************************************/
static int ReadAnsysElementResults(OptWorkflowStateStruct *Opt,
                                   OptAnsysResultRowStruct *Rows,
                                   CagdRType *Energy, CagdRType *Volume)
{
    int i, Count = Opt -> FEM.ElementCount;

    *Energy = *Volume = 0.0;
    if (!ReadAnsysRows(Opt, "StrainEnergy.csv", "ElementID,StrainEnergy", Rows,
                       Count, 1, TRUE))
        return FALSE;
    for (i = 0; i < Count; ++i) {
        CagdRType Value = Rows[i].Values[0];

        if (Value < 0.0) {
            fprintf(stderr, "ANSYS: negative strain energy for element %d.\n",
                    Rows[i].Id);
            return FALSE;
        }
        Opt -> FEM.Elements[Rows[i].Index].StrainEnergy = Value;
        *Energy += Value;
    }
    if (!ReadAnsysRows(Opt, "Volume.csv", "ElementID,Volume", Rows,
                       Count, 1, TRUE))
        return FALSE;
    for (i = 0; i < Count; ++i) {
        OptElementStruct *Elem = &Opt -> FEM.Elements[Rows[i].Index];

        Elem -> Volume = Rows[i].Values[0];
        if (Elem -> Volume <= 0.0 ||
            !isfinite(Elem -> StrainEnergy / Elem -> Volume)) {
            fprintf(stderr, "ANSYS: invalid volume or SED for element %d.\n",
                    Elem -> Id);
            return FALSE;
        }
        Elem -> SED = Elem -> StrainEnergy / Elem -> Volume;
        Elem -> ComplianceContribution = 2.0 * Elem -> StrainEnergy;
        *Volume += Elem -> Volume;
    }
    return TRUE;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Validates the result bundle before SED can change the solved design.      *
***************************************************************************/
static int ImportAnsysBenchmarkResults(OptWorkflowStateStruct *Opt)
{
    OptAnsysResultRowStruct *Rows;
    CagdRType Energy, Volume, Compliance, AnsysMass, Deflection, Mass;
    int Ok;

    if (!Opt -> AnsysForcesBuilt || !CheckAnsysResultToken(Opt))
        return FALSE;
    Rows = BuildAnsysResultIndex(&Opt -> FEM, TRUE);
    if (Rows == NULL)
        return FALSE;
    Ok = ReadAnsysNodalResults(Opt, Rows, &Compliance);
    IritFree(Rows);
    if (!Ok)
        return FALSE;
    Rows = BuildAnsysResultIndex(&Opt -> FEM, FALSE);
    if (Rows == NULL)
        return FALSE;
    Ok = ReadAnsysElementResults(Opt, Rows, &Energy, &Volume);
    IritFree(Rows);
    if (!Ok)
        return FALSE;
    if (!AnsysResultIsCurrent(Opt, Opt -> Config.DesignParametersFile) ||
        !ReadLastRowOfDesignParameters(Opt -> Config.DesignParametersFile,
                                       &Deflection, &AnsysMass)) {
        fprintf(stderr, "ANSYS: missing, stale or invalid design parameters.\n");
        return FALSE;
    }
    Mass = Opt -> Config.Density * Volume;
    if (!isfinite(Compliance) || Compliance <= 0.0 ||
        !isfinite(Energy) || !isfinite(Mass) || Mass <= 0.0 ||
        !isfinite(AnsysMass) || !isfinite(Deflection) || Deflection < 0.0 ||
        fabs(Compliance - 2.0 * Energy) > 1.0e-3 * Compliance ||
        fabs(Mass - AnsysMass) > 1.0e-3 * Mass) {
        fprintf(stderr, "ANSYS: energy or mass check failed. C=%.9g J, "
                "2U=%.9g J, rho*V=%.9g kg, reported mass=%.9g kg.\n",
                (double) Compliance, (double) (2.0 * Energy), (double) Mass,
                (double) AnsysMass);
        return FALSE;
    }
    Opt -> Compliance = Compliance;
    Opt -> TotalVolume = Volume;
    if (Opt -> CurrentIteration == 1) {
        Opt -> BaselineCompliance = Compliance;
        Opt -> BaselineVolume = Volume;
    }
    fprintf(stderr, "ANSYS: C=%.9g J, 2U=%.9g J, V=%.9g m^3, "
            "rho*V=%.9g kg, reported mass=%.9g kg.\n",
            (double) Compliance, (double) (2.0 * Energy), (double) Volume,
            (double) Mass, (double) AnsysMass);
    return TRUE;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Confirms the next INP preserves connectivity and refreshes coordinates.    *
***************************************************************************/
static int RefreshAnsysMesh(OptWorkflowStateStruct *Opt)
{
    OptFEMModelStruct Mesh = { 0 }, *FEM = &Opt -> FEM;
    int i, Ok = ReadINP(&Mesh, Opt -> Config.InpFile) &&
               Mesh.NodeCount == FEM -> NodeCount &&
               Mesh.ElementCount == FEM -> ElementCount;

    for (i = 0; Ok && i < Mesh.NodeCount; ++i)
        Ok = Mesh.Nodes[i].Id == FEM -> Nodes[i].Id &&
             isfinite(Mesh.Nodes[i].X) && isfinite(Mesh.Nodes[i].Y) &&
             isfinite(Mesh.Nodes[i].Z);
    for (i = 0; Ok && i < Mesh.ElementCount; ++i)
        Ok = Mesh.Elements[i].Id == FEM -> Elements[i].Id &&
             Mesh.Elements[i].NodeCount == FEM -> Elements[i].NodeCount &&
             memcmp(Mesh.Elements[i].NodeIds, FEM -> Elements[i].NodeIds,
                    sizeof(Mesh.Elements[i].NodeIds)) == 0;
    for (i = 0; Ok && i < Mesh.NodeCount; ++i) {
        FEM -> Nodes[i].X = Mesh.Nodes[i].X;
        FEM -> Nodes[i].Y = Mesh.Nodes[i].Y;
        FEM -> Nodes[i].Z = Mesh.Nodes[i].Z;
    }
    FEMModelReset(&Mesh);
    if (!Ok)
        fprintf(stderr, "ANSYS: exported mesh correspondence changed.\n");
    return Ok;
}
