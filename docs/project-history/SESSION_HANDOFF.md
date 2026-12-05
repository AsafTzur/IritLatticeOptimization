# Session Handoff

## 2026-12-04 cantilever MMA implementation

The user asked to run algorithm 1, push the implementation, and obtain a
first-run checklist for the machine with ANSYS. The
[runnable example](../ansys-cantilever.opt_config.txt) and
[first-run checklist](../IRIT_MMA_ANSYS_TODO.md#before-the-first-mma-run)
use Beam1, 0.1738 uniform thickness, and a 50-solve cap.

`ansys_mma.c` owns the workflow, trust bounds, acceptance, and history.
`ansys_mma_mesh.c` owns the local geometry derivatives and sample mapping.
`ansys_hex8.c` evaluates the B-bar model, which is checked against solver
exports. `test.c` dispatches the fixed-force workflow and gives the cross
junction a consistent expansion across equal and unequal radii. See
[D-022](DECISIONS.md#d-022--qualify-ansys-mma-on-the-solved-cantilever).

Build with `build-ansys-mma.cmd` from the x64 Visual Studio tools prompt.
Ran the published build, `run-fixtures.py`, the Hex8 analytical fixture, and
`run-mma.py small` and `run-mma.py full` under `.build/ansys-mma`. Both
synthetic benchmarks passed 12 gradient checks and accepted 26 designs
within the 50-solve cap. The full fixture finished at 99.55% of baseline
mass and restored the archived best INP byte for byte with frozen loads.
The [HTML report](../cantilever-mma-plan.html) records the run. The local
best INP, thicknesses and result tables are in
`.build/ansys-mma/latest-synthetic-result`.

The synthetic solver uses one fixed displacement basis and exercises the
optimization workflow.
The remaining external dependency is a live Workbench project and journal
that produce the four existing result files. The real element and gradient
checks must run on that machine. Keep the first solver input and output
with the run for inspection if qualification fails.

## 2026-12-04 fixed-force ANSYS validation

`main` was fast-forwarded and pushed to `be65e45`. The user then requested
the ANSYS Workbench checklist on `feature/mma-ansys`. That checklist
supersedes the earlier CalculiX plan as the implementation scope. See
[D-021](DECISIONS.md#d-021--validate-fixed-force-ansys-results-before-using-mma)
and the [result contract](../IRIT_MMA_ANSYS_TODO.md#fixed-force-ansys-result-contract).

`legacy_fea.c` generates frozen nodal loads from the centered tip face band.
`ansys_results.c` validates fresh solver CSVs, mesh IDs, force work, energy,
volume, and mass. `test.c` checks and archives the solved design
before the legacy SED update and records compliance and volume ratios. The
config schema/parser and the cantilever example expose the fixed-force path.

The user confirmed that the code already specifies the loaded nodes and
magnitudes. Compliance now uses those stored nodal forces. The exporter
needs only `Displacements.csv`, `StrainEnergy.csv`, `Volume.csv`, and the
existing `DesignParameters.csv`. It exports the final converged set before
the batch command exits. File timestamps are checked against solver launch.
The rebuilt Release x64 fixture completed two iterations on the four-file
contract and rejected the case that reused the previous volume file.

The subsequent result-reader cleanup moved the legacy SED, volume, and
design summary readers into `ansys_results.c`. The module populates FE
element results by mesh ID. `test.c` owns subtile aggregation and the
iteration loop, and `legacy_fea.c` checks INP correspondence before solving.
The Release x64 build and synthetic fixtures passed. A sparse legacy-table
comparison against the prior executable reproduced the thickness CSVs and
summary values.

Ran `.build/ansys-mma/build.cmd` and `run-fixtures.py`. Release x64 built
with NLopt. The installed Visual Studio project also built with
`UseNLopt=true`, prebuilt IRIT libraries, disabled project-reference builds,
and disabled file tracking after the dependency build hit a FileTracker
access error. The resulting executable exported the example in geometry-only
mode. The synthetic two-iteration run selected 18 of 90 faces,
changed thickness, preserved identical CLOAD rows, and imported reversed
CSV rows. The geometry-only mesh matched the original except for its path
header. The pressure regression and invalid result rejection cases passed.
Workbench, its project, and the journal were unavailable in the inspected
paths. The live result and element-formulation gates remain open. Obtain
the ANSYS CSV bundle and baseline solver input/output, then follow the
checklist before changing the MMA update.

## 2026-12-02 cantilever MMA plan

The [HTML plan](../cantilever-mma-plan.html) includes the setup, benchmark
evidence, design update, stopping criteria, and implementation sequence.

The request is for a plan to minimize compliance at the uniform beam's mass
with 20–50 optimization iterations. Implementation is intended for a new
Git branch. The current `feature/passive-skin-element-ownership` worktree has
pre-existing source and history edits. Preserve those changes when preparing
the implementation baseline.

Use `RUN/DefMaps/Beam1.itd`, `scale = 0.015`, aluminum, and the archived
1,000 N load in −Y. Clamp W-min and use the centered 20% of the W-max
element faces. Freeze baseline nodal force weights. The config shortcut points
to a Winglet setup, so stage a dedicated CalculiX run under `RUN`. See the
[cantilever benchmark observations](THESIS_NOTES.md#cantilever-mma-benchmark-planning)
for the archive comparison and measured starting design.

Plan one thickness per neighbour group. Compute full-model compliance from
solver energy and validate against force work. Use local C3D8 stiffness and
volume derivatives with an independent finite-difference check. Use the
installed NLopt MMA on normalized local models within adaptive move bounds.
Anchor a fixed mass to the uniform baseline, use FE volume during ordinary
steps, and audit IRIT volume at baseline, a checkpoint, and the final design.
Only accepted, solved thicknesses enter convergence history. Keep the best
feasible solved design and stop at 50 production FE evaluations at the latest.

The existing NLopt smoke executable reported 2.11.0. A two-variable
inequality-constrained DLL smoke test returned `NLOPT_XTOL_REACHED` at about
`[0.5, 0.5]`. Scratch `--geometry-only` exports and INP comparisons are
under `.build/mma-plan`. The handoff and thesis notes record this planning
work. No optimizer sources or active run files were edited, no branch was
created, and no new structural solve was performed.

## 2026-11-27 audit of exact Winglet segmentation

The active runtime configuration uses exact local tiling with
`lattice_count_u = [1,1,1,2,3], [1,1,1,2,3]`,
`lattice_count_v = 10, [1,1,2,1]`, and `lattice_count_w = 1, 1`.
Inspection of `Winglet_knots.itd` found identical five-span U knot vectors,
one V span on WINGTV, four V spans on JOINTTV, and one W span per body.
The configuration requests 80 wing tiles and 40 joint tiles. In exact mode
`test.c` passes those counts through the same IRIT interval mechanism as
`SegmentedTiling.c`. The example additionally requests low-order fitting
with `ApproxLowOrder = 4`. The optimizer uses value 2, which bypasses
that fit in the installed IRIT source.

An ITD control-net comparison found that WINGTV V-min and JOINTTV V-min
are coincident after reversing W. Their closest aligned control nets match
exactly and share the same U/W knots and degrees. The rectangular logical
stack instead places the first body's V-max next to the second body's
V-min, so its default neighbour pairing does not describe this seam.
See [the Winglet interface observation](THESIS_NOTES.md#winglet-interface-orientation).

## 2026-11-27 Winglet skin generation performance

The user's active Winglet run used exact local tiling with 120 tiles and
0.1 skin on W-min and W-max. It was still generating after several minutes.
The code raised degree and inserted four knots per span in all three axes
of every patch in a skinned tile. IRIT's exact composition subdivides at
interior knots and the INP exporter subdivides at C1 discontinuities.
The advisor's multiple-wall example in `../scripts/micro2strct.irt` passes
the tile directly to `MicroStrct`. See [D-020](DECISIONS.md#d-020--keep-compact-trivariates-for-skin-deformation).

`test.c` removes knot insertion and retains degree elevation for FFD
only. `opt_config.txt` documents the mode choice. Ran the Visual C++ build,
the paired benchmark, `final_checks.py`, and the C3D8 center, Gauss, and
corner checks under `.build/skinperf`. The 500-tile FFD build exported in
14.77 s at mesh sample 4. The exact box bound 154 elements and the 120-tile
FFD Winglet bound 29,160 elements on two exports after a thickness change.
Corner sampling flagged 16 lattice elements on the 500-tile case. An
external solver was outside the benchmark.

## 2026-11-27 segmented tiling

Implemented one scalar or one span list per body and axis. For example,
`lattice_count_u = [1,2,3,1], 5` gives body 1 seven U tiles across four spans
and uses the scalar setting for body 2. `test.c` uses the totals for global
indexing, validates list lengths against knot spans, and reuses the existing
tile IDs for ownership and FEM selections. The configuration schema, parser,
and template are updated. See [D-019](DECISIONS.md#d-019--keep-segmented-placement-at-the-geometry-boundary).

Ran `cmd.exe /d /c .build\segmented\build.cmd` and the local Python geometry,
tile-bounds, skin, and baseline checks under `.build/segmented`. The executable
linked with the same warnings as the scalar baseline. The geometry checks
passed for mixed inputs, three bracketed axes, two bodies, curved maps, and
rejected malformed or mismatched counts. The two-export `bind_check.exe`
verified persistent connectivity and patch ownership for 14, 21, and
18 tiles in the three unskinned fixtures. No ANSYS or CalculiX solve ran.

The reported instant exit with `use_microstructure_ffd = false` was
reproduced with the VS runtime config and `Winglet_knots.itd` copied into the
workspace. The second body has four V spans and scalar count five. The
original validation rejected the uniform grid. `test.c` now retains the
scalar total and assigns at least one tile per span, so the Winglet
configuration resolves to `[1,2,1,1]` in V. Updated the template comments and
the D-019 record. Rebuilt with `.build/segmented/build.cmd` and ran the
geometry smoke suite with the new nonaligned and insufficient-count cases.
The copied Winglet configuration completed exact export and initialized
persistent topology with 120 tiles and 22,680 elements. The run log is at
`.build/segmented/winglet_exact/run.log`.
Geometric and FE continuity across distinct macro bodies remains unverified.

## 2026-11-19 Winglet support and material export

The first body's support selector was switched to V-max. The inspected V-max
ITD and INP lacked support tags, while an earlier V-min INP had 208 support
nodes. To diagnose V-max, check whether the callback reaches the last V tile
row and whether candidate unit-tile faces pass the local Y=1 bounding-box
test. The selector constants must be integers because the tagger takes an
`int`.

`legacy_fea.c` writes the PA 2200 material and section even if SUPPORT is
missing, and emits a clamp only when support nodes are available. The material
and section were also added directly to the inspected generated INP. `test.c`
uses `HasSkin` to gate tile refinement. The staged whitespace check passed.
No build or solver run was performed for these edits.

## 2026-11-20 superseded proposal-file removal

The standalone `inp_fem_params.h` proposal, its compact example text, and the
old passive-skin repair summary were removed from the active tree in the
version prepared for commit. Their earlier contents remain available in Git
history; current configuration is defined by `opt_config.h` and loaded through
`optimization_config_parser.c/.h`.

## 2026-11-20 source-comment and compatibility cleanup

Removed the unused old cantilever ANSYS writer, renamed the configured writer
to `AddAnsysStructuralDefinition`, corrected stale Winglet diagnostics and
misattached comments, and documented the previously undocumented parser,
ownership, topology, and mesh-growth helpers. The general parametric-face
count is now named `IRIT_OPT_FACE_COUNT`, and fixed real arrays require the
documented bracket syntax. Visual C++ 2022 compiled `test.c` and
`optimization_config_parser.c` in x64 C mode with `/W4`; only the existing
IRIT nameless-union warnings appeared. `git diff --check` reported no
whitespace errors.

## 2026-11-19 configuration-driven FEM definitions

The active ANSYS augmentation now reads `fem_support_body`,
`fem_support_face`, `fem_support_dofs`, `fem_pressure_body`,
`fem_pressure_face`, and `fem_pressure_pa` from `opt_config.txt`. Face values
are `u_min`, `u_max`, `v_min`, `v_max`, `w_min`, or `w_max`; body indices are
zero based. Existing `youngs_modulus`, `poisson_ratio`, and `density` now feed
the exported material instead of being bypassed by Winglet constants. Direct
x64 compilation succeeded with existing external-header warnings. No INP or
ANSYS runtime was performed.

## 2026-11-19 target-volume flag removal

`use_target_volume` and `OptConfigStruct.UseTargetVolume` were removed. The
initial target-volume fitting loop now runs only when
`target_volume_fraction > 0`; zero starts directly from the configured initial
thickness. The fraction and tolerance now receive explicit range validation.

## 2026-11-19 six-face skin configuration

The former scalar `skin_thickness` setting was replaced by
`skin_face_thickness = [U-min, U-max, V-min, V-max, W-min, W-max]`. Each
positive entry is passed uniformly to the four IRIT boundary parameters of
that face only for tiles on the corresponding outer global-grid boundary;
zero disables it. The parser requires six finite values in `[0, 0.5]`, and
skin remains supported only for lattice type 0. Direct Visual C++ x64
compilation succeeded with existing warnings; no geometry or solver run was
performed.

## 2026-11-19 legacy FEA extraction

The CalculiX backend and the current hard-coded ANSYS INP augmentation were
moved out of `test.c` into `legacy_fea.c/.h`, including solver process helpers
and UVW SUPPORT/PRESSURE face tagging. `test.c` privately includes the
implementation after defining its internal workflow structures, preserving
behavior without publishing those internals. Visual C++ x64 compilation of
`test.c` and `optimization_config_parser.c` succeeded with existing warnings;
no solver runtime was performed. The compatibility module is intended to be
deleted when IRIT emits complete `InpFEMParams`-driven analysis data and the
CalculiX path is retired.

## 2026-11-19 compact INP FEM parameter examples

Added `InpFEMParams_examples.txt` with concise proposed IRIT list payloads for
standalone structural and steady-state thermal INP export. The examples cover
SI units, materials, geometric regions, supports or thermal conditions, loads,
and result requests. Token spelling and list parsing remain proposals because
the schema is still not connected to the IRIT serializer or INP exporter.

## 2026-11-18 beam-gradient diagnosis

For a reported 20-by-1-by-2 beam whose long direction is logical U, source
inspection found that the active ANSYS path is still the hard-coded winglet
load case. `RunSimulation()` calls `AddAnsysAnalysisDefinitionWinglet()`.
Support selection marks every tile in logical row V=0 and selects its local
V-min face. With `lattice_count_v = 1`, that clamps one face of every tile
along the complete 20-tile length rather than clamping the U-min beam end.
Pressure selection is separately hard-coded to W-min tiles of zero-based body
index 1, so it is absent for a single-body beam or applied to the wrong region
for a multi-body beam. This load case does not create the expected cantilever
bending-moment gradient and is the leading explanation for the repetitive,
non-tapered optimized geometry. The generic fallback is also axis-specific: it
fixes minimum global Z and loads maximum global Z, so it is not automatically
correct for a U-long beam. No source code was changed and no run files from the
reported experiment were available for result-level validation.

## 2026-11-13 passive-skin ownership repair

Work is on branch `feature/passive-skin-element-ownership`. `test.c` now tags
each synthesized tile trivariate with explicit lattice/passive-skin ownership,
tile index, and subtile index before deformation. The final scaled geometry is
traversed in INP export order to build a patch-owner table. FEM binding consumes
all patches, binds only lattice patches to subtiles, and marks skin elements as
passive so they remain in the structural solve without contributing to design
updates. Later iterations verify that patch ownership has not changed.

Fixed skin volume is computed separately from lattice volume and subtracted
from MMA's total-volume target. A direct Visual C++ 2022 x64 `/W4` compile of
`test.c` and `optimization_config_parser.c` succeeded with existing warnings.
The tracked `test.vcxproj` could not start because its imported
`..\IRIT_SM\GlobalRules.props` is missing at this repository location. No
complete skinned geometry/solver/optimization run has yet been performed.

## 2026-11-11 geometric-region correction to INP FEM schema

`inp_fem_params.h` now models pre-mesh ITD selections rather than generated
mesh IDs. Named `INP_FEM_REGION` records use `IritTrivTVBndryType` masks and
are classified as node, surface, or volume regions. All analysis conditions
and result requests reference those names for resolution during INP export.

## 2026-11-11 INP FEM attribute schema

`inp_fem_params.h` is a standalone proposal for the advisor's ITD attribute
feature. Its versioned `INP_FEM_PARAMS` root describes node, element, and
surface sets; structural or steady-state thermal analysis data; and result
requests. It has not been connected to the optimizer or IRIT serializer.

## 2026-11-11 goto removal

All 45 `goto` statements were removed from `test.c` and
`optimization_config_parser.c`. Error paths now clean their owned resources and
return from the current function; the callable `IritOptRun()` workflow is not
terminated with process-level `exit()`. Release x64 rebuilds succeeded with
NLopt disabled and enabled, with only the existing `LNK4098` warning.

## 2026-11-11 optional NLopt build

NLopt/MMA is guarded by `HAVE_NLOPT`. The local Visual Studio test project has
a `UseNLopt` property that defaults to `false`; pass `/p:UseNLopt=true` to
compile and link MMA. Release x64 rebuilds succeeded in both modes, with only
the existing `LNK4098` warning.

## 2026-11-11 configuration parser extraction

The text configuration implementation now lives in
`optimization_config_parser.c/.h`. `test.c` calls
`OptimizationConfigLoadFile()` only in its command-line adapter; the core
`IritOptRun(const OptConfigStruct *)` entry point remains independent and uses
`OptimizationConfigValidate()`. This is the intended boundary for a future
IRIT-script adapter that constructs `OptConfigStruct` directly. Both source
files compiled successfully with the Release x64 `ClCompile` target.

## 2026-11-11 current skinned-tile refinement setting

`OPT_SKIN_REFINE_LEVEL` is 4 in the current `test.c`. This source state was
prepared for synchronization to GitHub together with the preceding unified
configuration and degree-unification commits.

## 2026-11-07 memory-helper cleanup

Configuration lattice-count arrays now use one shared cleanup helper for both
caller and workflow-owned configurations. Scalar-field capacity growth is now
atomic across its values and validity arrays. Release x64 `ClCompile` compiled
`test.c` successfully after the repair.

## 2026-11-07 unified configuration structure

All externally supplied settings now live directly in one flat
`OptConfigStruct`. `UseTargetVolume` and `GeometryOnly` are fields of that
structure, and `IritOptRun()` now takes only `const OptConfigStruct *`. The
workflow owns one deep copy, including copied lattice-count arrays. The Release
x64 Visual C++ `ClCompile` target compiled `test.c` successfully. The future
IRIT-language wrapper still needs to translate script objects into this C
structure; that wrapper is not part of this change.

## 2026-11-07 skinned-tile degree-unification repair

`test.c` now implements its local uniform-degree adapter through the public
`IritTrivTVsUniformCommonDegree` API instead of calling IRIT-private `static`
helpers that caused unresolved external symbols. The caller replaces and frees
the original tile on success. The block is currently disabled by the user's
`if (FALSE)` toggle. Source inspection passed; a full build was blocked by an
MSBuild `FileTracker` access-denied error.

## 2026-11-04 repository scope cleanup

The GitHub working tree was reduced to the active source, configuration, and
durable project records. Local historical/comparison material belongs in
`No_Git/`, which is ignored. `AGENTS.md` and `docs/project-history/` remain
tracked because they provide the instructions and persistent context future
Codex sessions must read. The former standalone skin-boundary log was merged
into the main changelog and removed.

## 2026-11-04 GitHub remote established

The existing local repository is connected to
`https://github.com/AsafTzur/IritLatticeOptimization.git` as `origin`.
Local `main` tracks `origin/main`. The selective ANSYS import commit
`3dffef6` was pushed and verified through `git ls-remote`. Uncommitted local
deletions, configuration/history edits, comparison directories, and
`test1.c` were not included in that push.

## 2026-11-04 selective `test1.c` import

The ANSYS winglet INP functionality from `test1.c` was selectively ported
into `test.c`. The support boundary can target V-min or V-max on a configured
macro body. Exported C3D8 `SUPPORT` faces are converted through persistent FEM
connectivity into `SUPPORT_NODES`, which is used by the ANSYS `*BOUNDARY`
card; the `PRESSURE` surface remains available to `*DSLOAD`.

The cancelled passive-skin optimization attempt in `test1.c` was deliberately
not imported. `test.c` still uses strict one-to-one FEM ownership and contains
no `ReadGeneratedTileElementRanges` helper or `SET_n`-based skin classification.
Compilation was not run because `cl.exe` was unavailable on the command-runner
PATH. A full generated-INP/ANSYS import test is still required.

## 2026-11-02 skin-optimization rollback

The user's objective is to keep the exterior skin in geometry and structural
simulation while excluding its elements, SED, stress, and volume from lattice
design updates. The first attempted implementation was judged unsuitable and
has been removed before redesign.

The removed code parsed IRIT-generated `SET_n` element ranges and assumed that
each range contained a fixed lattice/core prefix followed by passive skin
elements. `test.c` now uses the prior strict binder again: all FEM elements
must map one-to-one to lattice subtiles. Consequently, a skinned model that
adds elements is expected to fail with a mesh/order mismatch. This is an
intentional safe baseline, not the final skin-separation solution.

Skin generation, refinement, INP export, material assignment, and participation
in ANSYS/CalculiX were not removed. The next repair should establish explicit,
validated skin-versus-lattice FEM ownership rather than infer identity from
element order.

Verification in this session: source search found no remaining fragments of
the removed mapping. `git diff --check` reported two pre-existing trailing
spaces elsewhere in the broader uncommitted `test.c`; the rollback added none.
No compilation was run because `cl.exe` was unavailable on the command-runner
PATH.

## Current objective

Import the newer `persistent_topology_cleanup` package prepared on another
machine, replace the base implementation coherently, verify it, and preserve
the result in the base repository's Git history.

## 2026-10-27 imported working state

The package replaces `test.c`, `opt_config.h`, and `opt_config.txt` together.
It introduces explicit FEM/lattice model containers, stable element IDs on
subtiles, one-time INP topology binding, and persistent neighbour groups. It
requires fixed topology and rejects `remove_thin_tiles=true`.

This import intentionally removes the active selected-axis multi-body behavior
from commit `4ceb75b`: multiple count values remain parseable, but execution
uses only the first U/V/W set. The former implementation remains recoverable
from Git history. The complete supplied folder is retained as provenance.

## 2026-10-28 unified-lattice multi-body implementation

The active source now loads all macro trivariates, validates one U/V/W count
set per body, resolves one stack axis, and allocates the same single logical
lattice used by the ordinary optimization pipeline. Only the geometry adapter
loops over bodies. Its callbacks add a temporary per-call grid origin before
looking up unified thickness data. Generated body objects are combined for one
export, and persistent FEM ownership mirrors that per-body export order while
storing results on canonical global tiles.

`body_stack_axis = u|v|w` is optional when exactly one count list varies and is
required when multiple bodies use identical count sets. Counts on the other
two axes must match. Compilation succeeded with Visual C++ 2022 and only
existing external-header warnings. No complete multi-body runtime run has yet
been performed, and geometric/FE interface continuity remains unverified.

The approximate/global FFD choice is now configured with
`use_microstructure_ffd = true|false`; it defaults to `true`. The separate
tile-aggregation switch remains internal.

## User's proposed model

The established optimization loop is:

1. Build an initially uniform tiled model.
2. Write the INP and flattened CSV representation.
3. Run the simulation.
4. Read and process the solver's flat text-output lists.
5. Update the design.
6. Perform neighbour-thickness matching.
7. Create the next INP and preserve the prior design in CSV.
8. Begin the next iteration from the last design point.

For multiple bodies, the user wants this same loop and data structure reused.
Their central hypothesis is that the primary multi-body difference should be
how the flat solver-result list is mapped back into the 3D tile structure.

## Working interpretation

Use one logical tiled design structure for all bodies, with stable global
tile/element indices and explicit body ownership. Maintain a mapping between
each flat solver/CSV entry and its body plus local 3D tile location. Map solver
results through that table, then reuse the existing update, matching, INP, CSV,
and iteration code.

Flat-list reconstruction is central, but it is not sufficient by itself. The
unified representation must also carry mesh/body ownership and cross-body
interface neighbour relationships. Neighbour matching must traverse valid
neighbours across body interfaces if continuous tiles are required.

## Known current limitation

The project instructions state that current multi-body generation processes
each macro body separately. Neighbour-thickness matching is independent within
each body and does not guarantee geometric or finite-element continuity across
body interfaces. Therefore, the user's proposed unified behavior is not yet
known to be fully implemented.

## Requested next work

After reopening Codex:

1. Read the four core project-history files and this handoff.
2. Search the implementation and trace the single-body and multi-body paths.
3. Identify precisely where solver flat lists are mapped into the 3D structure.
4. Determine which multi-body branches are redundant and whether body/interface
   ownership already exists in the data structure.
5. Report findings before changing source code, unless the user explicitly asks
   for implementation.

## Environment issue in this session

The command runner could not launch PowerShell commands and returned:

`Failed to create unified exec process: helper_unknown_error: setup refresh had errors`

This occurred even for harmless read-only commands outside `.git`, so it did
not appear to be a Git permission problem. Direct patching remained available.
Consequently, no fresh code inspection or test execution was completed in this
session, and no claim of tested behavior should be inferred.

### Subsequent recovery

The project-history files and `test.c` were later read successfully by running
read-only commands through the approved elevated execution path. Ordinary
sandboxed process startup still returned `helper_unknown_error`; this was a
command-runner/sandbox setup problem, not missing history files or `.git`
permission.

Fresh source inspection confirmed:

- one persistent global `TileStructure` is allocated for `TotalTiles`;
- every body owns a non-overlapping global range through `TileOffset` and
  `TileCount`;
- generated patches are tagged with global tile/subtile identity, and the
  ordered `MeshOwners` table maps flat finite elements back into that global
  structure;
- the earlier design CSV traversal was `body -> W -> V -> U -> subtile`;
- `NeighbourMatchingB()` still groups and matches entries separately for each
  body, so cross-body neighbours remain the main missing relationship.

No source code was changed and no build or runtime test was performed during
this inspection.

## Instruction change made

`AGENTS.md` was extended with a cross-chat continuity policy requiring future
project-related chats to read the core history files and this handoff, maintain
concise working state, and avoid claiming memory that is not present in the
active conversation or workspace records.

## Persistent-topology implementation

The immediate implemented step toward the simplified pipeline is to keep FE
topology persistent across iterations. `test.c` now stores all eight node IDs
for each C3D8 element, updates node coordinates in place when a new INP is
read, and verifies node IDs, element IDs, connectivity, counts, exported patch
order, and mesh ownership against the first iteration. Subtile element pointers
remain valid because the element array is no longer freed or reallocated after
initialization. Solver-derived values are still cleared and recomputed, and
thickness remains the evolving design variable.

Validation performed:

- Visual C++ 2022 compile of `test.c`: successful; only pre-existing external
  header warnings.
- Existing 36 MB INP scan: 340,948 nodes, 229,376 C3D8 elements, sequential
  IDs, and zero malformed connectivity rows.
- No full optimization or two-iteration runtime validation was run.

Git baseline commit: `e94f17c` (`Establish IRIT optimization baseline`). The
persistent-topology change is tracked separately from that baseline.

The unified multi-body logical-grid refactor now supports a user-selected U, V,
or W stack axis through `body_stack_axis`. Bodies appear consecutively on that
axis in ITD order; counts on the other two axes must match, and differences are
configuration errors. The public API may use `-1` for inference only when one
count list differs unambiguously.

CSV serialization, ASAF updating, IRIT thickness lookup, geometry tagging, and
tile ownership now share canonical global U-fast indices. This mapping is
necessary for U and V stacking, where body-contiguous blocks are not global
flat-grid order. `NeighbourMatchingB_V2()` remains one body-independent pass.

Compilation succeeded. Synthetic U-, V-, and W-stacked layouts each produced
complete unique index coverage, and an invalid non-selected-axis difference was
detected. A complete multi-body runtime validation remains outstanding. This
does not prove macro-interface coincidence, compatible orientation, geometry
welding, merged nodes, or solver coupling.
