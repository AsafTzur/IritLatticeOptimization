/***************************************************************************
*           ANSYS and legacy solver result readers for the optimizer.       *
***************************************************************************/

typedef struct OptResultRowStruct {
    int Id, Index;
    CagdBType Seen;
    CagdRType Values[3];
} OptResultRowStruct;

/***************************************************************************
* DESCRIPTION:                                                             *
* Orders result rows by mesh ID without changing persistent mesh order.      *
***************************************************************************/
static int CompareResultIds(const void *A, const void *B)
{
    int Left = ((const OptResultRowStruct *) A) -> Id;
    int Right = ((const OptResultRowStruct *) B) -> Id;

    return (Left > Right) - (Left < Right);
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Looks up a node or element in the result index by its INP ID.             *
***************************************************************************/
static OptResultRowStruct *FindResultRow(OptResultRowStruct *Rows,
                                         int Count, int Id)
{
    OptResultRowStruct Key;

    Key.Id = Id;
    return bsearch(&Key, Rows, (size_t) Count, sizeof(*Rows), CompareResultIds);
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Tests whether an output was written during the current solver invocation. *
***************************************************************************/
static int AnsysResultIsCurrent(const OptWorkflowStateStruct *Opt,
                                const char *Path)
{
    WIN32_FILE_ATTRIBUTE_DATA Result;

    return GetFileAttributesExA(Path, GetFileExInfoStandard, &Result) &&
           CompareFileTime(&Result.ftLastWriteTime,
                           &Opt -> AnsysSolveStarted) >= 0;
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
        fprintf(stderr, "ANSYS: output is missing or predates this solve: "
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
* Imports results by ID and rejects unknown, repeated or missing IDs.       *
***************************************************************************/
static int ReadAnsysRows(const OptWorkflowStateStruct *Opt, const char *Name,
                         const char *Header, OptResultRowStruct *Rows,
                         int Count, int Columns)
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
        OptResultRowStruct *Row;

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
        Row = FindResultRow(Rows, Count, (int) Id);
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
    else if (Found != Count) {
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
static OptResultRowStruct *BuildResultIndex(const OptFEMModelStruct *FEM,
                                            int Nodes)
{
    int i, Count = Nodes ? FEM -> NodeCount : FEM -> ElementCount;
    OptResultRowStruct *Rows = OptAllocZero((size_t) Count, sizeof(*Rows));

    if (Rows == NULL)
        return NULL;
    for (i = 0; i < Count; ++i) {
        Rows[i].Id = Nodes ? FEM -> Nodes[i].Id : FEM -> Elements[i].Id;
        Rows[i].Index = i;
    }
    qsort(Rows, (size_t) Count, sizeof(*Rows), CompareResultIds);
    for (i = 1; i < Count; ++i) {
        if (Rows[i - 1].Id == Rows[i].Id) {
            fprintf(stderr, "Duplicate IRIT mesh ID %d.\n", Rows[i].Id);
            IritFree(Rows);
            return NULL;
        }
    }
    return Rows;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Imports displacements and computes work from the exported nodal loads.    *
***************************************************************************/
static int ReadAnsysNodalResults(OptWorkflowStateStruct *Opt,
                                OptResultRowStruct *Rows,
                                CagdRType *Compliance)
{
    int i, Count = Opt -> FEM.NodeCount;

    if (!ReadAnsysRows(Opt, "Displacements.csv", "NodeID,Ux,Uy,Uz", Rows,
                       Count, 3))
        return FALSE;
    *Compliance = 0.0;
    for (i = 0; i < Count; ++i) {
        OptNodeStruct *Node = &Opt -> FEM.Nodes[Rows[i].Index];

        memcpy(Node -> Displacement, Rows[i].Values,
               sizeof(Node -> Displacement));
        *Compliance += Node -> FixedForceY * Node -> Displacement[1];
    }
    return TRUE;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Imports integrated elastic energy and undeformed volume for every solid.  *
***************************************************************************/
static int ReadAnsysElementResults(OptWorkflowStateStruct *Opt,
                                   OptResultRowStruct *Rows,
                                   CagdRType *Energy, CagdRType *Volume)
{
    int i, Count = Opt -> FEM.ElementCount;

    *Energy = *Volume = 0.0;
    if (!ReadAnsysRows(Opt, "StrainEnergy.csv", "ElementID,StrainEnergy", Rows,
                       Count, 1))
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
                       Count, 1))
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
*   Reads the design-parameter summary that was produced by the solver.    *
*                                                                          *
* PARAMETERS:                                                              *
*   FileName:   CSV file to parse.                                         *
*   Deflection: Location to store the last deflection value.               *
*   Mass:       Location to store the last mass value.                     *
*                                                                          *
* RETURN VALUE:                                                            *
*   int: TRUE if the file was parsed successfully, FALSE otherwise.        *
***************************************************************************/

static int ReadLastRowOfDesignParameters(const char *FileName,
                                         CagdRType *Deflection,
                                         CagdRType *Mass)
{
    FILE *F;
    char Line[OPT_MAX_LINE];
    CagdRType LastDef = 0.0;
    CagdRType LastMass = 0.0;

    F = fopen(FileName, "r");
    if (F == NULL)
        return 0;

    while (fgets(Line, sizeof(Line), F) != NULL) {
        char *P = OptTrim(Line);
        char *Tok;
        int Col = 0;
        char *Parts[4] = { NULL, NULL, NULL, NULL };

        if (*P == '\0' || *P == '#' || strncmp(P, "Name", 4) == 0)
            continue;

        Tok = strtok(P, ",");
        while (Tok != NULL && Col < 4) {
            Parts[Col++] = Tok;
            Tok = strtok(NULL, ",");
        }

        if (Col >= 3) {
            CagdRType TmpDef, TmpMass;
            if (OptParseReal(Parts[1], &TmpDef) &&
                OptParseReal(Parts[2], &TmpMass)) {
                LastDef = TmpDef;
                LastMass = TmpMass;
            }
        }
    }

    fclose(F);
    *Deflection = LastDef;
    *Mass = LastMass;
    return 1;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Validates the result bundle before SED can change the solved design.      *
***************************************************************************/
static int ImportAnsysBenchmarkResults(OptWorkflowStateStruct *Opt)
{
    OptResultRowStruct *Rows;
    CagdRType Energy, Volume, Compliance, AnsysMass, Deflection, Mass;
    int Ok;

    if (!Opt -> AnsysForcesBuilt)
        return FALSE;
    Rows = BuildResultIndex(&Opt -> FEM, TRUE);
    if (Rows == NULL)
        return FALSE;
    Ok = ReadAnsysNodalResults(Opt, Rows, &Compliance);
    IritFree(Rows);
    if (!Ok)
        return FALSE;
    Rows = BuildResultIndex(&Opt -> FEM, FALSE);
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
    Opt -> MaxDef = Deflection;
    Opt -> Mass = AnsysMass;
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
* Reads one legacy tab-separated element field. Missing values stay zero.   *
***************************************************************************/
static int ReadLegacyElementField(const char *FileName,
                                   OptResultRowStruct *Rows,
                                   int Count, int Column)
{
    FILE *File = fopen(FileName, "r");
    char Line[OPT_MAX_LINE];
    int Ok;

    if (File == NULL)
        return FALSE;
    /* The first line contains the field labels. */
    if (fgets(Line, sizeof(Line), File) != NULL) {
        while (fgets(Line, sizeof(Line), File) != NULL) {
            char *IdText = strtok(OptTrim(Line), "\t");
            char *ValueText = strtok(NULL, "\t"), *End;
            OptResultRowStruct *Row;
            long Id;

            if (IdText == NULL || ValueText == NULL)
                continue;
            errno = 0;
            Id = strtol(IdText, &End, 10);
            if (End == IdText || errno == ERANGE || Id <= 0 || Id > INT_MAX)
                continue;
            Row = FindResultRow(Rows, Count, (int) Id);
            if (Row != NULL)
                Row -> Values[Column] = (CagdRType) atof(OptTrim(ValueText));
        }
    }
    Ok = !ferror(File);
    fclose(File);
    return Ok;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Loads the legacy SED and volume tables onto the persistent FE elements.   *
***************************************************************************/
static int ReadLegacyElementResults(OptWorkflowStateStruct *Opt)
{
    int i, Count = Opt -> FEM.ElementCount, Ok;
    OptResultRowStruct *Rows = BuildResultIndex(&Opt -> FEM, FALSE);

    if (Rows == NULL)
        return FALSE;
    Ok = ReadLegacyElementField(Opt -> Config.SedFile, Rows, Count, 0);
    if (!Ok)
        fprintf(stderr, "Failed to parse SED file: %s\n", Opt -> Config.SedFile);
    else {
        Ok = ReadLegacyElementField(Opt -> Config.VolumeFile, Rows, Count, 1);
        if (!Ok)
            fprintf(stderr, "Failed to parse volume file: %s\n",
                    Opt -> Config.VolumeFile);
    }
    for (i = 0; Ok && i < Count; ++i) {
        OptElementStruct *Elem = &Opt -> FEM.Elements[Rows[i].Index];

        Elem -> SED = Rows[i].Values[0];
        Elem -> Volume = Rows[i].Values[1];
        Elem -> StrainEnergy = Elem -> SED * Elem -> Volume;
        Elem -> ComplianceContribution = 2.0 * Elem -> StrainEnergy;
    }
    IritFree(Rows);
    return Ok;
}
