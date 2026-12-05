/***************************************************************************
*  Small-strain elastic C3D8 evaluation for the ANSYS cantilever benchmark. *
***************************************************************************/

static const int Hex8Corners[8][3] = {
    { 0, 0, 0 }, { 1, 0, 0 }, { 1, 1, 0 }, { 0, 1, 0 },
    { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 }
};

/***************************************************************************
* DESCRIPTION:                                                             *
* Evaluates the Jacobian and displacement gradient at one sample point.     *
***************************************************************************/
static int Hex8Kinematics(const CagdRType X[8][3],
                          const CagdRType U[8][3], const CagdRType R[3],
                          CagdRType *Det, CagdRType Grad[3][3])
{
    CagdRType J[3][3] = { { 0 } }, Du[3][3] = { { 0 } };
    CagdRType Cof[3][3];
    int n, i, j, k;

    for (n = 0; n < 8; ++n) {
        CagdRType S[3], D[3];

        for (i = 0; i < 3; ++i) {
            S[i] = 2.0 * Hex8Corners[n][i] - 1.0;
            D[i] = 1.0 + S[i] * R[i];
        }
        for (j = 0; j < 3; ++j) {
            CagdRType DN = S[j] * D[(j + 1) % 3] * D[(j + 2) % 3] / 8.0;

            for (i = 0; i < 3; ++i) {
                J[i][j] += (X[n][i] - X[0][i]) * DN;
                if (U != NULL)
                    Du[i][j] += (U[n][i] - U[0][i]) * DN;
            }
        }
    }
    for (i = 0; i < 3; ++i) {
        int A = (i + 1) % 3, B = (i + 2) % 3;

        for (j = 0; j < 3; ++j) {
            int C = (j + 1) % 3, D = (j + 2) % 3;

            Cof[i][j] = J[A][C] * J[B][D] - J[A][D] * J[B][C];
        }
    }
    *Det = J[0][0] * Cof[0][0] + J[0][1] * Cof[0][1] + J[0][2] * Cof[0][2];
    if (!isfinite(*Det) || *Det <= 0.0)
        return FALSE;
    if (U != NULL) {
        for (i = 0; i < 3; ++i) {
            for (j = 0; j < 3; ++j) {
                Grad[i][j] = 0.0;
                for (k = 0; k < 3; ++k)
                    Grad[i][j] += Du[i][k] * Cof[j][k] / *Det;
            }
        }
    }
    return TRUE;
}

/***************************************************************************
* DESCRIPTION:                                                             *
* Integrates shear and deviatoric strain at eight Gauss points and uses     *
* element-mean dilatation for the bulk term. Solver energies independently  *
* qualify this B-bar model before its derivatives can drive an update.      *
***************************************************************************/
static int EvaluateAnsysHex8(const CagdRType X[8][3],
                              const CagdRType U[8][3],
                              CagdRType Shear, CagdRType Bulk,
                              CagdRType *Volume, CagdRType *Energy)
{
    const CagdRType G = 0.57735026918962576451;
    CagdRType VolumeStrain = 0.0;
    int p, i, j;

    *Volume = *Energy = 0.0;
    for (p = 0; p < 8; ++p) {
        CagdRType R[3], Grad[3][3], Det, Trace, Norm = 0.0;

        for (i = 0; i < 3; ++i)
            R[i] = (2.0 * Hex8Corners[p][i] - 1.0) * G;
        if (!Hex8Kinematics(X, U, R, &Det, Grad))
            return FALSE;
        *Volume += Det;
        if (U == NULL)
            continue;
        Trace = Grad[0][0] + Grad[1][1] + Grad[2][2];
        for (i = 0; i < 3; ++i) {
            CagdRType Normal = Grad[i][i] - Trace / 3.0;

            Norm += Normal * Normal;
            for (j = 0; j < i; ++j) {
                CagdRType EngineeringShear = Grad[i][j] + Grad[j][i];

                Norm += 0.5 * EngineeringShear * EngineeringShear;
            }
        }
        *Energy += Shear * Norm * Det;
        VolumeStrain += Trace * Det;
    }
    *Energy += 0.5 * Bulk * VolumeStrain * VolumeStrain / *Volume;
    return isfinite(*Volume) && isfinite(*Energy);
}
