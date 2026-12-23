#ifndef IRIT_OPT_CONFIG_H
#define IRIT_OPT_CONFIG_H

#include "inc_irit/cagd_lib.h"

#define IRIT_OPT_MAX_PATH 1024
#define IRIT_OPT_MAX_NAME 128
#define IRIT_OPT_FACE_COUNT 6

enum OptParametricFace {
    OPT_FACE_U_MIN = 0,
    OPT_FACE_U_MAX = 1,
    OPT_FACE_V_MIN = 2,
    OPT_FACE_V_MAX = 3,
    OPT_FACE_W_MIN = 4,
    OPT_FACE_W_MAX = 5
};

typedef struct OptLatticeSegmentsStruct {
    int *Counts;                /* Positive repeat counts in knot-span order. */
    int Length;                 /* Zero for an unbracketed body count. */
} OptLatticeSegmentsStruct;

typedef struct OptConfigStruct {
    char MacroShapePath[IRIT_OPT_MAX_PATH];
    int SimulationType;
    int LatticeType;
    /* U-min, U-max, V-min, V-max, W-min, W-max; zero disables a face. */
    CagdRType SkinFaceThickness[IRIT_OPT_FACE_COUNT];
    int FemSupportBodyIndex;
    int FemSupportFace;
    CagdBType FemSupportDofs[3];
    int FemPressureBodyIndex;
    int FemPressureFace;
    CagdRType FemPressurePa;
    CagdRType AnsysFixedForceY;
    CagdRType AnsysTipVFraction;
    int LatticeCountU, LatticeCountV, LatticeCountW;
    int *LatticeCountLists[3];   /* U/V/W arrays of per-body total counts. */
    int LatticeCountListLengths[3];
    int BodyStackAxis;          /* 0=U, 1=V, 2=W, -1=infer from counts. */
    CagdBType UseMicroStructFFD;
    CagdRType InitialThickness;
    int MeshSample;
    int MaxIterations;
    int ConvergenceIterations;
    CagdRType ThicknessChangeTolerance;
    CagdRType TargetVolumeFraction;
    CagdRType TargetVolumeFractionTol;
    int OptimizationAlgorithm;
    int MmaMaximizeCompliance;        /* Fixed-force ANSYS algorithm 1. */
    CagdRType MmaVolumeTolerance;     /* Fraction below baseline, 0 = 0.005. */
    CagdBType GeometryOnly;

    char BaseFolder[IRIT_OPT_MAX_PATH];
    char WorkDir[IRIT_OPT_MAX_PATH];
    char AnsysExe[IRIT_OPT_MAX_PATH];
    char AnsysProject[IRIT_OPT_MAX_PATH];
    char AnsysJournal[IRIT_OPT_MAX_PATH];
    char InpFile[IRIT_OPT_MAX_PATH];
    char ItdOutputFile[IRIT_OPT_MAX_PATH];
    char SedFile[IRIT_OPT_MAX_PATH];
    char DataNewFile[IRIT_OPT_MAX_PATH];
    char DataPrevFile[IRIT_OPT_MAX_PATH];
    char DesignParametersFile[IRIT_OPT_MAX_PATH];
    char SummaryFile[IRIT_OPT_MAX_PATH];
    char VolumeFile[IRIT_OPT_MAX_PATH];
    CagdRType Scale, Density, YoungsModulus, PoissonRatio, SedValue;
    CagdRType MinimumThickness, SafetyFactorSed;
    CagdBType RemoveThinTiles;
    /* Optional per-axis arrays indexed like LatticeCountLists. Each
     * bracketed entry sums to the corresponding per-body total. */
    OptLatticeSegmentsStruct *LatticeSegments[3];
    char MmaResumeFolder[IRIT_OPT_MAX_PATH];
} OptConfigStruct;

int IritOptRun(const OptConfigStruct *Config);

#endif
