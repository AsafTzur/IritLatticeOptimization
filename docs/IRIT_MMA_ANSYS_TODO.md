# IRIT lattice optimization — ANSYS + MMA implementation TODO

## Goal and scope

Implement sensitivity-based minimum-compliance lattice thickness optimization in the current local `test.c` workflow, using **ANSYS Workbench, not CalculiX**, with a fixed baseline volume constraint. Use semi-analytical differentiation of local element energy at frozen nodal displacements. Preserve the existing SED-based algorithm as a selectable baseline. Work against the latest local source tree, not an older uploaded snapshot.

## Before the first MMA run

1. Build the `test` project in the Visual Studio 2022 IRIT solution as
   Debug x64 or Release x64. Its `test-nlopt.targets` import discovers
   NLopt 2.11.0 under `.build\dependencies` and places `nlopt.dll` beside
   `testD64.exe` or `test64.exe`. An existing NLopt installation can be
   selected with `IRIT_MMA_NLOPT_DIR`. Use the same x64 NLopt release for
   its header, import library, and DLL. The C optimizer calls NLopt directly
   and invokes Workbench for structural solves.

   The Visual Studio project file lives in the parent IRIT tree. If its
   `windowsVC2022/test/test.vcxproj` lacks the import, add this line before
   the `Microsoft.Cpp.targets` import.

   ```xml
   <Import Project="..\..\test\test-nlopt.targets" />
   ```

   For a command-line build, run `build-ansys-mma.cmd` from the Visual
   Studio 2022 x64 Native Tools Command Prompt. It builds
   `.build\mma-release\test64.exe` and deploys the DLL alongside it.
   The script uses the existing IRIT x64 Release libraries under
   `..\windowsVC2022\lib64` and the corresponding third-party libraries.
   Use `IRIT_MMA_IRIT_DIR`, `IRIT_MMA_NLOPT_DIR`, or
   `IRIT_MMA_THIRD_PARTY_DIR` when those installations are elsewhere.
2. Copy [the benchmark config](ansys-cantilever.opt_config.txt), set the run
   and working directories for the ANSYS machine, and copy `Beam1.itd` into
   `work_dir`. Keep the project and journal separate from the exported
   iteration files. Set `ansys_exe`, `ansys_project`, and `ansys_journal`
   to the Workbench batch executable, project, and journal on that machine.
3. Keep `simulation_type = 1`, `optimization_algorithm = 1`, and
   `use_microstructure_ffd = true`. The example
   uses the 30 × 75 × 300 mm aluminum beam, an unskinned type-0 FFD lattice,
   2 × 5 × 20 tiles, `mesh_sample = 4`, and a uniform seed of `0.1738`.
   Clamp W-min. Import the frozen −1,000 N global Y nodal load from W-max.
   The selected area spans the middle 20% of the tip in V.
4. Confirm that Workbench imports the IRIT C3D8 mesh with unchanged
   connectivity and uses linear elasticity and small displacements. The
   implemented local model covers nonlayered, displacement-formulation
   SOLID185 with the B-bar option (`KEYOPT(2)=0`, `KEYOPT(3)=0`, and
   `KEYOPT(6)=0`). Verify the actual settings in the solver input and save
   `ds.dat` and the solver output for the first run. Avoid remeshing or
   additional applied loads. [ANSYS SOLID185 theory](https://ansyshelp.ansys.com/public/Views/Secured/corp/v242/en/ans_thry/thy_el185.html)
5. Set the journal to solve the INP for the current iteration and write the
   results below before the batch command exits. Verify original IRIT IDs,
   global displacement components, and integrated element energy. Convert
   N·mm to J and mm³ to m³ for the element CSVs. The optimizer converts
   millimetres from Mechanical's directional deformation text exports.
   The Beam1 Workbench project uses a native Solution Commands (APDL)
   object to write `Displacements.csv` in metres at high precision.
   If using directional text exports instead, set Workbench's Number of
   Significant Digits to 10 under Tools → Options → Appearance. Five-digit
   displacement exports failed the local element energy check on Beam1. Then run
   `.build\mma-release\test64.exe "path\to\opt_config.txt"`. Pass the same
   absolute config path when comparing Debug and Release. With no argument
   the executable opens `opt_config.txt` from its working directory.

Set `mma_objective = minimize_compliance` for a stiffer design at roughly
constant mass, or `maximize_compliance` for a more flexible design under the
same loads. The default `mma_volume_tolerance = 0.005` allows accepted
designs from 99.5% to 100% of baseline volume. Set the uniform starting
thickness for the current geometry to obtain the desired baseline mass.

Algorithm 1 automatically checks element energies and volumes against ANSYS.
The first solve establishes the uniform baseline. The next 12 solves check
six gradients in pairs. The first design trial can be solved at solve 14.
Before accepting the first feasible heterogeneous trial, the workflow uses
another 12 solves to check its gradients. A first trial that passes all
checks can therefore become the first accepted update at solve 26.
The console reports the check number and phase. The checks count against
the configured `max_iterations` budget (50 for this benchmark). The
`Run_N` folders contain all structural solves,
including the small gradient probes. `MMABest.csv` is available from the
baseline onward. Its `Run` field identifies the archived accepted design
to open. `MMAHistory.csv` identifies validation solves, rejected trials,
and accepted updates. The accepted designs use the configured baseline
volume band. A validation
failure ends the run with the last accepted solved design restored to
`work_dir`.

### Continue a completed MMA run

Use the same launch configuration, working directory, optimizer settings,
and Workbench model as the completed run. For 50 more structural solves
after the 800-tile run, change these two settings in a copy of the
configuration that launched it:

```ini
mma_resume_folder = C:\irit\Asaf\RUN\20261222_223611
max_iterations = 100
```

Launch the rebuilt executable with that configuration. The source archive
must end with `MMA solve budget reached`. The optimizer creates a new run
folder and replays the original solve sequence, comparing each regenerated
INP byte for byte before importing the archived ANSYS results. This
reconstructs the baseline, gradients, thickness and move history, and
convergence counters. Replay includes local geometry and gradient work.
In the new summary, `replay` identifies reused results. Keep enough disk
space for another copy of the original solve folders and the new solves.
For this example the first new Workbench solve is 51, and the total limit
is 100. Usual convergence and failure conditions still apply. Omit
`mma_resume_folder` for a fresh optimization.

## Fixed-force ANSYS result contract

The branch adds an opt-in fixed-force ANSYS path for the unskinned Beam1
benchmark. Set `optimization_algorithm = 0` for an SED comparison.
The first INP selects the central tip band across global Y, uses baseline face
areas to distribute the force, and freezes the resulting `*CLOAD` entries by
node ID. The configured `fem_pressure_face` still identifies the candidate tip
surface. Workbench must apply the imported nodal forces and clamp in the
first load step of a linear-static analysis with homogeneous supports.

Place the files below in `work_dir` beside `optimized_geo.inp` after each
successful solve. The optimizer then archives the validated files under
`Run_<iteration>`. Write CSVs with decimal points and original IRIT IDs in any
row order. Use enough significant digits to preserve the energy and volume
checks, preferably at least 12. If Mechanical renumbers the mesh, remap
solver IDs back to the INP IDs in the export and provide the mapping for the
baseline audit.

| File | Header | Contents |
| --- | --- | --- |
| `Displacements.csv` | `NodeID,Ux,Uy,Uz` | One row per node. Use global components in m. |
| `Strain Energy.txt` | `Element Number` and `Strain Energy (mJ)` | Tab-separated integrated elastic strain energy per element. |
| `Volume.txt` | `Element Number` and `Volume (mm³)` | Tab-separated undeformed volume per element. |
| `DesignParameters.csv` | `Name,P1,P2` | Existing summary with total mass in kg. The reader identifies the mass column by the Workbench description when present. |

Mechanical can supply displacements as `X_Deformation.txt`,
`Y_Deformation.txt`, and `Z_Deformation.txt`. Export signed directional
results in global X, Y, and Z, with one row for every INP node in each file.
Use the tab-separated `Node Number` and `Directional Deformation (mm)` or
`Directional Deformation (m)` headers. The optimizer uses a current
`Displacements.csv` when it is present. Otherwise it validates all three
text files, joins the rows by node ID, converts each component to metres
according to its header, and writes `Displacements.csv` for the run archive
and MMA restoration.

`Summary.csv` reports `MaxDeflectionMm` as the largest magnitude of the
three-component displacement vector at a node, converted to millimetres.
The fixed-force path uses this result when the Workbench parameter is zero
or blank as well.

Generate the inputs anew from the same final converged result set and
finish exporting before the Workbench batch command exits. The executable
records the solve start internally and rejects output files that predate it.
Keep the existing stress and deformation exports for the reference comparison.

For the first baseline, save Mechanical's solver input `ds.dat` and solver
output or an equivalent record of the solid types, element connectivity,
actual KEYOPT values, result set, and units. The C3D8 INP alone cannot identify
the formulation Workbench actually solved. [ANSYS SOLID185 element reference](https://ansyshelp.ansys.com/public/Views/Secured/corp/v261/en/ans_elem/Hlp_E_SOLID185.html)

The C path computes `ComplianceJ` as `F·u` from the loads in the INP and
their corresponding signed nodal displacements. This is the standard
linear-static compliance `uᵀKu` because `Ku = F`. The importer checks it
against twice the integrated elastic strain energy and `ρV` against reported
mass. The initial tolerance is 0.1% for each comparison. During baseline
commissioning, inspect the imported load in Workbench and use the clamp
reaction as an optional equilibrium check. The fixed-force SED path uses Pa
for `sed_value`. The legacy pressure path retains its prior result format
and settings.

`Run_N/opt_config.txt`, when present, is a copy of the work-directory file.
The executable can read its input config from a separate path. Retain that
file and the launch command when a run needs to be reproduced.

The standalone [MAPDL benchmark adapter](../run-cantilever-mapdl.py) emits
the same result bundle from a fixed-force INP for offline comparisons. Run
it from the intended output directory with the MAPDL executable, INP path,
and design-parameter CSV path as its three arguments.

## Implementation status

- [x] Add the fixed-load INP path, strict CSV readers, compliance and volume summaries, and archive handling for the SED validation lane.
- [x] Check successive IRIT INP node IDs, element IDs, and connectivity before reusing the frozen load vector.
- [x] Implement algorithm 1 with shared thicknesses, local C3D8 sensitivities, automatic finite-difference checks, and a fixed baseline volume band.
- [ ] Verify the live Workbench load import and run the existing SED algorithm with real result exports.
- [ ] Run the new algorithm 1 qualification on the live Workbench model and review its sensitivity comparisons.

### Instructions for Codex

- [ ] Inspect the current Git status, `test.c`, related modules, configuration files, ANSYS journal/export scripts, and existing NLopt integration before editing. Preserve unrelated changes; do not overwrite existing working implementations.
- [ ] Follow the repository's coding standards (`coding.std` where applicable). Adapt proposed function and field names to the actual code; reuse existing functionality instead of duplicating it.
- [ ] Implement and test each stage separately. Build Release x64 with the existing IRIT/NLopt setup; record actual test results and blockers. Do not claim validation that has not been run.
- [ ] Keep the existing geometry-only and SED optimization modes operational. Do not introduce CalculiX-specific dependencies into the ANSYS workflow.

## 1. ANSYS result extraction

- [ ] Export all three directional displacement components for every FEM node through `Displacements.csv` or the three Mechanical text files above.
- [ ] Export integrated elastic strain energy per element in `Strain Energy.txt`.
- [ ] Export undeformed volume per element in `Volume.txt`.
- [ ] Retain existing equivalent stress, maximum deformation and total mass outputs.
- [x] Reuse the prescribed nodal force vectors written to the INP.
- [ ] Confirm Workbench applies the prescribed nodal loads during baseline commissioning.
- [ ] For the initial cantilever benchmark, use fixed nodal loads and homogeneous displacement constraints; freeze the loaded node correspondence and force weights across designs. Do not silently change production pressure-load behavior.
- [ ] Verify ANSYS node/element IDs against the IRIT INP IDs; establish explicit correspondence if ANSYS renumbers the mesh.
- [ ] Verify consistent units for coordinates, displacements, forces, material properties, energy and volume. Record the actual ANSYS element type, connectivity and KEYOPT settings.
- [ ] Ensure exports belong to the current successfully solved load step and iteration; reject stale or incomplete output.

## 2. Extend C data structures

- [ ] `OptNodeStruct`: add `Ux, Uy, Uz, Fx, Fy, Fz` (or equivalent existing vector fields).
- [ ] `OptElementStruct`: add `Volume`, `StrainEnergy`; retain `SED` and stress fields.
- [ ] `OptSubTileStruct`: add aggregated `Volume`, `StrainEnergy`.
- [ ] Introduce or reuse `OptDesignVariableStruct`: independent thickness, previous two accepted thicknesses, `dCdt`, `dVdt`, bounds, member arms and affected element IDs.
- [ ] `OptWorkflowStateStruct`: store `Compliance`, `BaselineCompliance`, `TotalVolume`, `TargetVolume`, `LastThicknessChange`, accepted-design history and candidate state as needed.
- [ ] Add result file paths and optimization settings to `OptConfigInputStruct` / actual config parser and `opt_config.txt` as appropriate.
- [ ] Update allocation, initialization, reset and cleanup functions; distinguish missing results from valid zero values.

## 3. Import and process ANSYS results

Relevant existing functions may include `ReadSimulationData()`, `ReadINP()`, `InitDataArray()` and `ProcessIterationData()`.

- [ ] Implement vector displacement reader (`ReadNodalDisplacements()`) and energy/volume readers (`ReadElementStrainEnergy()`, `ReadElementVolume()`) or reuse equivalent functionality.
- [ ] Populate node and element structures by ID, never by file row order; validate completeness, duplicates, finite values and positive volumes.
- [ ] Calculate element SED: `SED_e = Energy_e / Volume_e`.
- [ ] Aggregate volume and energy per subtile; calculate volume-weighted SED: `SED_i = sum(Energy_e) / sum(Volume_e)`.
- [ ] Calculate compliance: `C = sum_j(Fx_j*Ux_j + Fy_j*Uy_j + Fz_j*Uz_j)`.
- [ ] Calculate total volume `V = sum_e Volume_e` and mass `M = rho*V` for constant density. Count each physical element once.
- [ ] Compare calculated mass against ANSYS and verify `C ≈ 2*sum_e Energy_e` for the linear-elastic fixed-force benchmark with zero prescribed displacements. Use clamp reactions as an optional baseline equilibrium diagnostic.
- [ ] Archive new result files per iteration.

**Gate:** the result checks used by the SED baseline also run in algorithm 1 before sensitivity qualification begins.

## 4. Geometry-to-FEM mapping

Relevant functions may include `InitDataArray()`, `NeighbourMatching()`, `NeighbourMatchingB()`, IRIT geometry generation and INP export.

- [ ] Audit existing mapping; do not assume consecutive element IDs or nested-loop ordering correspond to geometry arms.
- [ ] Establish persistent identifiers for body, tile UVW indices, subtile/arm, trivariate and parametric mesh sample.
- [ ] Map FEM elements to generating trivariates and tile/subtile owners explicitly.
- [ ] Identify every element affected by a thickness variable, including junctions and neighbouring tiles. Ownership and sensitivity dependencies are distinct.
- [ ] Convert neighbour matching into shared independent design-variable groups. Apply the common thickness before geometry generation; avoid post-MMA averaging that changes volume.
- [ ] Verify original and perturbed mesh connectivity, node correspondence and DOF ordering, including shared interface nodes and multibody cases.
- [ ] Disable topology-changing tile removal for the first MMA benchmark.
- [ ] Test one-variable perturbations and verify that the intended physical arms and junctions change, not unrelated tiles.

## 5. Internal FEM element evaluator

Proposed interface (adapt to actual ANSYS element formulation):

```c
static int EvaluateHex8(
    const CagdRType Coords[8][3],
    const CagdRType Displacements[8][3],
    CagdRType E,
    CagdRType Nu,
    CagdRType *Volume,
    CagdRType *StrainEnergy);
```

- [ ] Identify actual ANSYS element type, integration scheme, node ordering and KEYOPTs before implementing. SOLID185 formulations may differ from standard fully integrated Hex8 (e.g. B-bar, enhanced strain or reduced integration).
- [ ] Implement the applicable shape functions and derivatives, Gaussian integration, Jacobian and inverse, strain-displacement matrix B and isotropic elastic constitutive matrix D.
- [ ] Calculate volume and frozen-displacement elastic strain energy with the formulation consistent with ANSYS.
- [ ] Reject nonpositive or invalid Jacobians; check mesh quality.
- [ ] Test simple element cases (rigid translation, uniform strain and distorted elements).
- [ ] Compare internal element volumes and energies against ANSYS for the uniform and a heterogeneous lattice. Do not assume a conventional Hex8 evaluator reproduces ANSYS automatically.

For standard fully integrated Hex8, the reference equations are:

```text
V_e = sum_g det(J_g) * w_g
Eps_g = B_g * u_e
Energy_e = 0.5 * sum_g (Eps_g^T * D * Eps_g) * det(J_g) * w_g
```

**Gate:** validate the actual element formulation before relying on derivatives.

## 6. Numerical sensitivity calculations

Suggested functions: `ComputeSensitivities()`, `PerturbDesignVariable()`, `EvaluateAffectedElements()`.

- [ ] For each independent thickness variable, perturb it by `+h` and `-h` (initial `h = 0.001*t_i`). Use one-sided differences near bounds when necessary.
- [ ] Regenerate only affected tiles and trivariates where possible; preserve FFD and deformation settings.
- [ ] Evaluate perturbed mesh coordinates at corresponding parametric samples and verify connectivity and validity.
- [ ] Reuse original ANSYS nodal displacement vectors at corresponding DOFs. Do not perform a new global equilibrium solve for routine sensitivities.
- [ ] Evaluate original/perturbed energy and volume with the same internal evaluator. Never subtract ANSYS energy from internally calculated perturbed energy unless equivalence has been established.
- [ ] Sum contributions of all affected elements once per design variable; calculate `dCdt` and `dVdt` using the equations below.
- [ ] Restore original geometry and thickness after each perturbation; avoid side effects on accepted state.
- [ ] Test perturbation sizes 0.01%, 0.1%, 1%; choose a numerically stable range.
- [ ] Validate at least six representative sensitivities against full ANSYS finite differences (clamp, midspan, load end and different arm orientations), and repeat checks on a heterogeneous design.
- [ ] Record gradient signs, magnitudes and errors; investigate discrepancies before proceeding.
- [ ] Profile cost; parallelize independent perturbations only if IRIT thread safety and ownership permit.

### Sensitivity equations

For linear elasticity, fixed applied nodal forces and homogeneous displacement constraints:

```text
K(t) * u = F
C = F^T * u
dC/dt_i = -u^T * (dK/dt_i) * u
```

Central differences using frozen displacements:

```text
U_plus  = sum of affected-element energies at geometry(t_i + h), using original u
U_minus = sum of affected-element energies at geometry(t_i - h), using original u
V_plus  = sum of affected-element volumes at geometry(t_i + h)
V_minus = sum of affected-element volumes at geometry(t_i - h)

dCdt[i] = -2 * (U_plus - U_minus) / (2*h)
dVdt[i] =      (V_plus - V_minus) / (2*h)
```

For validation only, re-solve ANSYS at perturbed thicknesses and compare `(C_plus - C_minus)/(2*h)` and the corresponding volume derivative. If loads vary with geometry, the fixed-force formula is insufficient; the compliance derivative also contains `2*u^T*dF/dt_i` under the stated linear assumptions.

**Gate:** do not enable MMA production runs until sensitivities agree with full ANSYS finite differences to a justified tolerance.

## 7. MMA design update

- [ ] Preserve the existing `DesignUpdate()` implementation as `DesignUpdate_Old()` or retain its existing legacy name and selectable mode.
- [ ] Implement or revise `DesignUpdate_MMA()` using the existing NLopt integration and `NLOPT_LD_MMA`.
- [ ] Prepare independent thickness, compliance-gradient and volume-gradient arrays.
- [ ] Implement normalized local objective and volume models anchored at the last accepted, solved design. At minimum, use first-order models with consistent callback values and gradients:

```text
C_model(t) = C_k + sum_i dCdt[i]*(t[i]-t_k[i])
V_model(t) = V_k + sum_i dVdt[i]*(t[i]-t_k[i])
f(t)       = C_model(t)/C_0
g_upper(t) = V_model(t)/V_0 - 1
g_lower(t) = 0.995 - V_model(t)/V_0
```

- [ ] Supply normalized derivatives to callbacks, including the negative sign for the lower-volume constraint.
- [ ] Fix `V_0` and `C_0` at the initial uniform solved baseline. Never reset the target to current volume.
- [ ] Apply global thickness bounds and per-iteration move limits; ensure the local subproblem is feasible or handle infeasibility explicitly.
- [ ] Obtain the full candidate thickness vector from MMA; check return status, finite values, bounds and predicted constraint feasibility.
- [ ] Apply candidate thicknesses to shared member arms without averaging afterward.
- [ ] Retain the last two accepted thickness vectors and adapt external move limits for oscillation. NLopt's internal asymptote history must not be assumed to persist between separate local optimization calls.
- [ ] Preserve the old algorithm for comparison. Do not call ANSYS for every local callback evaluation.

### Provisional benchmark parameters

| Parameter | Initial value |
|---|---:|
| Initial thickness | 0.1738 |
| Minimum thickness | 0.04 |
| Maximum thickness | 0.22 |
| Relative sensitivity perturbation | 0.001 (0.1%) |
| Initial relative move limit | 0.05 (5%) |
| Maximum relative move limit | 0.10 (10%) |
| Allowed volume band | 99.5–100% of baseline |
| Absolute thickness change tolerance | 0.001 |
| Maximum structural evaluations | 50 |

These settings are provisional and specific to the initial cantilever benchmark.

## 8. Workflow, acceptance and convergence

Relevant functions may include `RunWorkflow()`, `RunIRITIntegrated()`, `RunAnsysBatch()`, `ProcessIterationData()`, `EndConditionMet()` and `CreateLegacyDataFile()`.

- [ ] Import and validate all results before evaluating convergence.
- [ ] Establish and preserve baseline compliance and volume.
- [ ] Calculate sensitivities at the last accepted solved design before invoking MMA.
- [ ] Generate candidate geometry, verify node/element correspondence, Jacobians and actual candidate volume before launching ANSYS.
- [ ] Run ANSYS on the candidate; calculate measured compliance and volume.
- [ ] Accept feasible candidates with adequate objective improvement; reject invalid or poorly predicted steps and reduce move limits. Define numerical acceptance tolerances and handle near-convergence explicitly.
- [ ] Preserve and restore last accepted geometry, thicknesses and result state on rejection. Count rejected structural evaluations in the budget.
- [ ] Replace deflection-only stopping logic for MMA mode with volume feasibility, relative compliance change and maximum absolute thickness change. Use the benchmark plan's minimum 20 accepted designs (including baseline), three consecutive accepted updates with thickness change <= 0.001, and 50 structural evaluations cap, subject to documented early failure/stagnation handling.
- [ ] Save per-iteration compliance, mass, volume, predicted/measured improvement, gradient arrays, thickness history, move limits, acceptance and solver status.
- [ ] Save the best feasible solved design and termination reason, not merely the last proposed thickness vector.
- [ ] Compare uniform baseline, original SED algorithm and MMA on identical geometry, material, load, supports, mesh settings and volume target. Check final designs on a finer mesh.
- [ ] Measure total runtime, ANSYS solve count and sensitivity runtime. Report objective improvement and feasibility; do not assume MMA is faster than OC or the existing SED method without benchmarking.

## Intended workflow

```text
RunWorkflow()
  Generate IRIT lattice and mesh
  Run ANSYS
  Import and validate results
  Compute compliance and volume
  Accept/reject solved candidate (if applicable)
  Check convergence / evaluation budget
  Compute local sensitivities at accepted design
  DesignUpdate_MMA()
  Validate candidate geometry and volume
  Write next thickness vector
  Repeat
```

## Completion checklist / deliverables

- [ ] Working ANSYS export and result readers; energy and mass consistency report.
- [ ] Verified geometry-to-FEM mapping and shared neighbour variables.
- [ ] Validated local element evaluator and finite-difference gradient comparison report.
- [ ] Selectable legacy and MMA optimization modes; configuration examples.
- [ ] Release x64 build and regression results, including geometry-only mode.
- [ ] Benchmark history and best feasible design; list remaining limitations and actual uncompleted tasks.

## Original planning limitations

The project-uploaded `test.c` snapshot is older than the user's current local code and may not contain the latest FFD, multibody and MMA changes. Current ANSYS journal/export scripts were not available for inspection. Function names and structures above are proposed integration points, not verified current interfaces. No source code was modified or compiled in preparing this checklist. The actual ANSYS element formulation, ID mapping, load definition and gradient accuracy are the principal technical risks. The choice of Markdown and additional explicit validation gates is intended to make this handoff directly usable by Codex.
