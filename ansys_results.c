/***************************************************************************
*           ANSYS and legacy solver result readers for the optimizer.       *
***************************************************************************/

typedef struct OptResultRowStruct {
    int Id, Index;
    CagdBType Seen;
    CagdRType Values[3];
} OptResultRowStruct;

static const char AnsysDisplacementCsv[] = "Displacements.csv";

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
           !(Result.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
           CompareFileTime(&Result.ftLastWriteTime,
                           &Opt -> AnsysSolveStarted) >= 0;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Opens a result file written by the current ANSYS invocation.              *
***************************************************************************/
static FILE *OpenCurrentAnsysResult(const OptWorkflowStateStruct *Opt,
                                   const char *Name)
{
    char Path[OPT_MAX_PATH];
    FILE *File;

    OptPathJoin(Path, sizeof(Path), Opt -> Config.WorkDir, Name);
    if (!AnsysResultIsCurrent(Opt, Path)) {
        fprintf(stderr, "ANSYS: output is missing or predates this solve: "
                "%s.\n", Path);
        return NULL;
    }
    File = fopen(Path, "r");
    if (File == NULL)
        fprintf(stderr, "ANSYS: cannot open %s.\n", Path);
    return File;
}

/* Skips an optional UTF-8 BOM and trims a result header. */
static char *AnsysHeaderText(char *Line)
{
    if (strncmp(Line, "\xef\xbb\xbf", 3) == 0)
        Line += 3;
    return OptTrim(Line);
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
static int ReadAnsysResultRows(FILE *File, const char *Name,
                              OptResultRowStruct *Rows, int Count,
                              char Separator, int FirstColumn, int Columns)
{
    char Line[OPT_MAX_LINE];
    int i, LineNumber = 1, Found = 0, Ok = TRUE;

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
        while (*End != Separator && isspace((unsigned char) *End))
            ++End;
        Row = FindResultRow(Rows, Count, (int) Id);
        if (*End != Separator || Row == NULL || Row -> Seen ||
            (Separator == '\t' && strchr(End + 1, '\t') != NULL) ||
            !ParseAnsysValues(End + 1, Columns,
                              &Row -> Values[FirstColumn])) {
            Ok = FALSE;
            break;
        }
        Row -> Seen = TRUE;
        ++Found;
    }
    if (ferror(File))
        Ok = FALSE;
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

/* Reads a benchmark CSV with a fixed header and finite values. */
static int ReadAnsysRows(const OptWorkflowStateStruct *Opt, const char *Name,
                         const char *Header, OptResultRowStruct *Rows,
                         int Count, int Columns)
{
    FILE *File = OpenCurrentAnsysResult(Opt, Name);
    char Line[OPT_MAX_LINE];
    int Ok = FALSE;

    if (File == NULL)
        return FALSE;
    if (fgets(Line, sizeof(Line), File) != NULL &&
        strcmp(AnsysHeaderText(Line), Header) == 0)
        Ok = ReadAnsysResultRows(File, Name, Rows, Count, ',', 0, Columns);
    else
        fprintf(stderr, "ANSYS: cannot read %s with header %s.\n",
                Name, Header);
    fclose(File);
    return Ok;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Reads one Mechanical directional result and converts its header unit to m.*
***************************************************************************/
static int ReadAnsysDirectionalResult(const OptWorkflowStateStruct *Opt,
                                      const char *Name, OptResultRowStruct *Rows,
                                      int Count, int Axis)
{
    FILE *File = OpenCurrentAnsysResult(Opt, Name);
    char Line[OPT_MAX_LINE];
    CagdRType Scale = 0.0;
    int i, Ok = FALSE;

    if (File == NULL)
        return FALSE;
    if (fgets(Line, sizeof(Line), File) != NULL) {
        char *Text = AnsysHeaderText(Line);
        char *Tab = strchr(Text, '\t');

        if (Tab != NULL) {
            *Tab = '\0';
            if (strcmp(OptTrim(Text), "Node Number") == 0) {
                const char *ValueHeader = OptTrim(Tab + 1);

                if (strcmp(ValueHeader, "Directional Deformation (mm)") == 0)
                    Scale = 1.0e-3;
                else if (strcmp(ValueHeader, "Directional Deformation (m)") == 0)
                    Scale = 1.0;
            }
        }
    }
    if (Scale == 0.0)
        fprintf(stderr, "ANSYS: %s must have a Node Number and Directional "
                "Deformation (mm or m) tab-separated header.\n", Name);
    else
        Ok = ReadAnsysResultRows(File, Name, Rows, Count, '\t', Axis, 1);
    fclose(File);
    for (i = 0; Ok && i < Count; ++i)
        Rows[i].Values[Axis] *= Scale;
    return Ok;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Publishes the SI CSV used by both the solver reader and MMA restoration.  *
***************************************************************************/
static int WriteAnsysDisplacementCsv(const char *Path,
                                     const OptResultRowStruct *Rows, int Count)
{
    char TempPath[OPT_MAX_PATH];
    int i, Ok;
    FILE *File;

    if (snprintf(TempPath, sizeof(TempPath), "%s.tmp", Path) >=
        (int) sizeof(TempPath))
        return FALSE;
    File = fopen(TempPath, "w");
    if (File == NULL) {
        fprintf(stderr, "ANSYS: cannot create %s.\n", TempPath);
        return FALSE;
    }
    Ok = fputs("NodeID,Ux,Uy,Uz\n", File) >= 0;
    for (i = 0; Ok && i < Count; ++i)
        Ok = fprintf(File, "%d,%.17g,%.17g,%.17g\n", Rows[i].Id,
                     (double) Rows[i].Values[0], (double) Rows[i].Values[1],
                     (double) Rows[i].Values[2]) >= 0;
    Ok = fclose(File) == 0 && Ok;
    if (!Ok || !MoveFileExA(TempPath, Path, MOVEFILE_REPLACE_EXISTING)) {
        fprintf(stderr, "ANSYS: cannot write %s.\n", Path);
        DeleteFileA(TempPath);
        return FALSE;
    }
    return TRUE;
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
* Imports displacements and computes force work and the largest nodal      *
* displacement magnitude in millimetres.                                   *
***************************************************************************/
static int ReadAnsysNodalResults(OptWorkflowStateStruct *Opt,
                                OptResultRowStruct *Rows,
                                CagdRType *Compliance,
                                CagdRType *MaxDeflectionMm)
{
    const char *DirectionalFiles[] = {
        "X_Deformation.txt", "Y_Deformation.txt", "Z_Deformation.txt"
    };
    char Path[OPT_MAX_PATH];
    int i, Count = Opt -> FEM.NodeCount;
    CagdRType MaxDeflectionM = 0.0;

    OptPathJoin(Path, sizeof(Path), Opt -> Config.WorkDir, AnsysDisplacementCsv);
    if (AnsysResultIsCurrent(Opt, Path)) {
        if (!ReadAnsysRows(Opt, AnsysDisplacementCsv, "NodeID,Ux,Uy,Uz",
                           Rows, Count, 3))
            return FALSE;
    }
    else {
        for (i = 0; i < 3; ++i) {
            if (!ReadAnsysDirectionalResult(Opt, DirectionalFiles[i],
                                            Rows, Count, i))
                return FALSE;
        }
        if (!WriteAnsysDisplacementCsv(Path, Rows, Count))
            return FALSE;
    }
    *Compliance = 0.0;
    for (i = 0; i < Count; ++i) {
        OptNodeStruct *Node = &Opt -> FEM.Nodes[Rows[i].Index];
        const CagdRType *U = Rows[i].Values;
        CagdRType Magnitude = hypot(hypot(U[0], U[1]), U[2]);

        memcpy(Node -> Displacement, U, sizeof(Node -> Displacement));
        *Compliance += Node -> FixedForceY * Node -> Displacement[1];
        MaxDeflectionM = IRIT_MAX(MaxDeflectionM, Magnitude);
    }
    *MaxDeflectionMm = MaxDeflectionM * 1000.0;
    return TRUE;
}

/* Reads a current tab-separated Mechanical element table through the same
 * ID-complete parser used for benchmark CSV results. */
static int ReadAnsysElementTable(const OptWorkflowStateStruct *Opt,
                                const char *Name, const char *Header,
                                const char *AlternateHeader,
                                OptResultRowStruct *Rows, int Count)
{
    FILE *File = OpenCurrentAnsysResult(Opt, Name);
    char Line[OPT_MAX_LINE];
    int Ok = FALSE;

    if (File == NULL)
        return FALSE;
    if (fgets(Line, sizeof(Line), File) != NULL) {
        const char *Text = AnsysHeaderText(Line);

        if (strcmp(Text, Header) == 0 ||
            (AlternateHeader != NULL && strcmp(Text, AlternateHeader) == 0))
            Ok = ReadAnsysResultRows(File, Name, Rows, Count, '\t', 0, 1);
        else
            fprintf(stderr, "ANSYS: unexpected header in %s: %s.\n",
                    Name, Text);
    }
    else
        fprintf(stderr, "ANSYS: cannot read %s with header %s.\n",
                Name, Header);
    fclose(File);
    return Ok;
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
    if (!ReadAnsysElementTable(Opt, "Strain Energy.txt",
                               "Element Number\tStrain Energy (mJ)",
                               NULL, Rows, Count))
        return FALSE;
    for (i = 0; i < Count; ++i) {
        CagdRType Value = Rows[i].Values[0] * 1.0e-3;

        if (Value < 0.0) {
            fprintf(stderr, "ANSYS: negative strain energy for element %d.\n",
                    Rows[i].Id);
            return FALSE;
        }
        Opt -> FEM.Elements[Rows[i].Index].StrainEnergy = Value;
        *Energy += Value;
    }
    /* Mechanical can export superscript 3 as Windows ANSI or UTF-8.
     * Explicit bytes also avoid compiler source-code-page dependence. */
    if (!ReadAnsysElementTable(Opt, "Volume.txt",
                               "Element Number\tVolume (mm\xb3)",
                               "Element Number\tVolume (mm\xc2\xb3)",
                               Rows, Count))
        return FALSE;
    for (i = 0; i < Count; ++i) {
        OptElementStruct *Elem = &Opt -> FEM.Elements[Rows[i].Index];

        Elem -> Volume = Rows[i].Values[0] * 1.0e-9;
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
*   Deflection: Optional location to store the last deflection value.       *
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
    int DeflectionColumn = 1;
    int MassColumn = 2;

    F = fopen(FileName, "r");
    if (F == NULL)
        return 0;

    while (fgets(Line, sizeof(Line), F) != NULL) {
        char *P = OptTrim(Line);
        char *Tok;
        int Col = 0;
        char *Parts[4] = { NULL, NULL, NULL, NULL };

        if (*P == '\0')
            continue;

        /* Mechanical writes parameter descriptions in a comment row, e.g.
         * "# ,P1 - Geometry Mass [kg],P2 - Total Deformation Maximum [m]".
         * Use those labels to map the data columns; the P1/P2 order varies
         * between the older benchmark and current Workbench templates.
         */
        if (*P == '#') {
            Tok = strtok(P + 1, ",");
            Col = 0;
            while (Tok != NULL && Col < 4) {
                if (strstr(Tok, "Deformation") != NULL ||
                    strstr(Tok, "Deflection") != NULL)
                    DeflectionColumn = Col;
                if (strstr(Tok, "Mass") != NULL)
                    MassColumn = Col;
                ++Col;
                Tok = strtok(NULL, ",");
            }
            continue;
        }
        if (strncmp(P, "Name", 4) == 0)
            continue;

        /* Keep empty fields so a blank deformation cannot shift the mass. */
        while (P != NULL && Col < 4) {
            char *Comma = strchr(P, ',');

            if (Comma != NULL)
                *Comma = '\0';
            Parts[Col++] = P;
            P = Comma != NULL ? Comma + 1 : NULL;
        }

        if (MassColumn < Col) {
            CagdRType TmpDef = 0.0, TmpMass;

            if (OptParseReal(Parts[MassColumn], &TmpMass) &&
                (Deflection == NULL ||
                 (DeflectionColumn < Col &&
                  OptParseReal(Parts[DeflectionColumn], &TmpDef)))) {
                LastDef = TmpDef;
                LastMass = TmpMass;
            }
        }
    }

    fclose(F);
    if (Deflection != NULL)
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
    CagdRType Energy, Volume, Compliance, AnsysMass, MaxDeflectionMm, Mass;
    int Ok;

    if (!Opt -> AnsysForcesBuilt)
        return FALSE;
    Rows = BuildResultIndex(&Opt -> FEM, TRUE);
    if (Rows == NULL)
        return FALSE;
    Ok = ReadAnsysNodalResults(Opt, Rows, &Compliance, &MaxDeflectionMm);
    IritFree(Rows);
    if (!Ok || !isfinite(MaxDeflectionMm))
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
                                       NULL, &AnsysMass)) {
        fprintf(stderr, "ANSYS: missing, stale or invalid design parameters.\n");
        return FALSE;
    }
    Mass = Opt -> Config.Density * Volume;
    if (!isfinite(Compliance) || Compliance <= 0.0 ||
        !isfinite(Energy) || !isfinite(Mass) || Mass <= 0.0 ||
        !isfinite(AnsysMass) ||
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
    Opt -> MaxDef = MaxDeflectionMm;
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
