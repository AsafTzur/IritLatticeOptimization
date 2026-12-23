# Design Decisions

## D-027 — Recover MMA state by replaying archived solves

The existing archives include solved input decks, displacements, element
energies, volumes and reported mass. They omit a complete terminal optimizer
checkpoint. Use these results to reconstruct the same acceptance, move and
gradient history through the ordinary loop with a larger total solve budget.
Require matching decks before reusing a solved field. A fresh baseline at
the last thickness vector would reset the volume target and move history.
Replay trades local processing time and disk space for compatibility with
completed archives, including `20261222_223611`.

## D-026 — Use zero center shape on fixed-force MMA cross tiles

Recorded 2026-12-22. At equal arm radii, the two interior-junction
formulas meet when the type-0 center shape parameter is zero. Use that
value for the fixed-force algorithm 1 export and its local probes.
The standard center shape of 0.4 produced a 28.46% compliance-gradient
discrepancy in run `20261219_215626`. Retain the gradient check and the
existing geometry for other optimization modes. At the same nominal arm
thickness the two junction shapes have different volumes, so comparisons
between optimizers must also specify the geometry and starting mass.

## D-025 — Select the fixed-force MMA objective in the configuration

Date 2026-12-13, reconstructed from the source and completed run.
`mma_objective` selects compliance minimization or maximization. The
optimizer applies the same direction to the local model, predicted
improvement, solved-trial acceptance, and convergence. Minimization is the
default. `mma_volume_tolerance` sets the allowed shortfall from the solved
baseline volume, with the baseline volume as the upper bound.

The December 13 benchmark used an experimental MAPDL script to solve the
exported model and write the shared ANSYS result bundle. On December 14 the
user requested a native route from `test.c`, and the Python adapter was
removed from the active workflow. The Workbench batch command supplies the
FE results. See the [benchmark record](THESIS_NOTES.md#fixed-mass-mma-compliance-maximization).

## D-024 — Keep algorithm 3 SED in Pa for fixed-force ANSYS

Date 2026-12-12. Keep the existing SED ratio and set its target in the same
units as the fixed-force result importer. The importer divides integrated
strain energy in joules by element volume in cubic metres. Log the effective
target and archive the arm values in `SubtileSED.csv`, with solved and next
thicknesses. The report records the inputs to the ratio update and keeps the
raw Mechanical exports available for inspection.

The 132,000 Pa effective target is a Beam1 calibration for a lighter, more
compliant first update. A prescribed final mass or compliance would need a
separate acceptance condition. See the [run evidence](THESIS_NOTES.md#fixed-force-sed-target-calibration).

## D-023 — Normalize Mechanical directional deformation on import

Date 2026-12-05. The fixed-force ANSYS importer accepts either the current
SI displacement CSV or all three current Mechanical directional text
exports. It matches every component to the original INP node ID and takes
the scale from the unit in each header. A missing unit leaves the physical
scale ambiguous and causes a validation failure. The importer writes the
existing SI CSV after all components validate. This keeps one displacement
format for archived and restored MMA designs while preserving compatibility
with journals that export the combined CSV directly.

Update, 2026-12-12. Use these normalized nodal vectors for fixed-force
`MaxDeflectionMm`. Take the largest vector magnitude and convert metres to
millimetres. The Workbench design-parameter summary supplies reported mass.
The nodal vectors supply deformation because the current Workbench summary
can report zero while the solved nodes have nonzero displacement.

## D-022 — Qualify ANSYS MMA on the solved cantilever

Algorithm 1 builds grouped thickness updates using a local B-bar energy
evaluator and independently checks that model against the current ANSYS
results. It checks six derivatives using full solves on both the uniform
and first heterogeneous design. Those solves count against the same cap.
The first implementation covers the axis-aligned, affine, unskinned cross
benchmark with fixed nodal loads. Local samples must match the original
mesh by position and agree at shared nodes.

IRIT's cross-tile generator uses different junction expansions for uniform
and unequal radii when the center-shape parameter is nonzero. A small change
from a uniform thickness then caused a finite volume jump. For the fixed-
force benchmark, zero center shape makes the two formulas agree at equal
radii and gives the SED and MMA comparisons the same geometry definition.
Measured volume is constrained to 99.5–100% of the new uniform baseline.

Update, 2026-12-19, reconstructed from the working-tree diff. The active
type-0 path now uses the standard 0.4 center shape for fixed-force models.
The earlier zero-center-shape qualification applies to that historical
geometry. The current geometry needs its own mass calibration and completed
gradient checks.

## D-021 — Validate fixed-force ANSYS results before using MMA

The first cantilever sensitivity check needs geometry-independent external
loads. The benchmark applies a fixed global Y nodal force vector weighted by
the baseline face areas. The established ANSYS pressure mode remains
selectable for production pressure cases. The benchmark only enables the
existing SED updates until actual Workbench results validate the element
formulation and independent finite differences. See the
[ANSYS checklist](../IRIT_MMA_ANSYS_TODO.md).

The result contract uses SI values and original IRIT mesh IDs. The exporter
writes the final converged result set before the Workbench batch returns.
The optimizer checks the result timestamps against solver launch, uses its
prescribed nodal forces for work, and compares work with elastic energy and
volume-derived mass with reported mass. Clamp reaction balance is an optional
baseline diagnostic.

## D-020 — Keep compact trivariates for skin deformation

Date: 2026-11-27

Decision. Use the native tile representation for exact composition and
common-degree elevation for FFD of skinned tiles. Omit uniform knot
insertion in both paths.

Reason. Exact composition preserves the shape of the native trivariates.
Artificial knots force IRIT's multivariate composition to subdivide and
can trigger further subdivision at INP export. Control-point FFD can change
with the input representation. On the Winglet, raw FFD yielded inverted
elements at sampled center/Gauss points. Elevating the degree without
knot insertion passed those points and met the runtime target. Corner
sampling still found a small number of distorted lattice elements.

## D-019 — Keep segmented placement at the geometry boundary

Date: 2026-11-27

Decision. Keep scalar per-body totals as the unified lattice dimensions.
Store bracketed span counts alongside those totals. Exact local tiling sends
the span counts to IRIT and combines span offsets with callback indices.
Global FFD retains one callback grid and adjusts the placement transform
on bracketed axes. Both methods use the same tile IDs for design variables,
skin, FEM face selection, and export ownership.

Reason. IRIT's global repeat mode consumes only the first interval count.
Using an entirely local grid for global FFD would also subdivide unbracketed
axes at every knot and could change their specified tile count.

Update, 2026-11-27. Exact local composition uses one deformation-map span
per tile. Earlier validation rejected a scalar when the uniform grid crossed
a knot. To keep mixed scalar and bracketed settings usable in both modes,
exact local tiling now rounds each span boundary to the nearest cumulative
uniform-grid index while reserving at least one tile per span. This keeps the
total stable and allows explicit lists to override the distribution.

## D-018 — Configure active structural regions in parametric space

Date: 2026-11-19

Decision: define the active support and pressure by zero-based macro-body index
plus one of six parametric faces. Keep material scalars in the existing flat
configuration and represent fixed support translations as `[X,Y,Z]` flags.

Reason: mesh node and element IDs do not exist before export, while body and
parametric-face identity are stable inputs to geometry generation. This also
removes the Winglet-only V-max/W-min assumptions from the active path.

## D-017 — Let zero target fraction disable initial volume fitting

Date: 2026-11-19

Decision: remove the separate `UseTargetVolume` boolean. A positive
`TargetVolumeFraction` enables the initial geometry-only fitting loop; zero
skips it and begins from `InitialThickness`.

Reason: the fraction already carries the enabled/disabled state, so a second
flag permits contradictory configurations without adding information.

## D-016 — Express exterior skin as six ordered face thicknesses

Date: 2026-11-19

Decision: configure exterior skin with one fixed array ordered
`[U-min, U-max, V-min, V-max, W-min, W-max]`. A zero disables that face; a
positive value is its thickness. Apply values only to tiles on the matching
outer boundary of the unified global lattice.

Reason: one array supports no skin, one-sided skin, unequal opposing skins,
and a closed skin without separate face flags. Global-boundary checks prevent
unwanted skins at internal tile and consecutive-body interfaces.

## D-015 — Isolate legacy FEA behavior behind one private include

Date: 2026-11-19

Decision: move the CalculiX backend and temporary hard-coded ANSYS INP
augmentation into `legacy_fea.c/.h`, included privately by `test.c` after its
workflow types are defined. Do not expose the optimizer's private workflow
structure as a new public cross-module contract merely to preserve code that
is expected to be removed.

Reason: the future IRIT `InpFEMParams` path should produce solver-ready INP
data directly, and CalculiX is not part of the intended workflow. The private
include compacts the main driver while preserving behavior and makes eventual
removal localized. A conventional separately compiled adapter can replace it
if this compatibility code becomes long-lived.

## D-014 — Carry explicit passive-skin ownership through one connected INP

Date: 2026-11-13

Decision: keep lattice and skin geometry in the same connected INP model, tag
each generated trivariate as lattice or passive skin before deformation, and
bind only explicitly lattice-owned FEM patches to optimization subtiles.

Reason: a separate independently meshed skin INP would still require node
merging or solver coupling, while splitting by element order would repeat the
unverified assumption rejected in D-010. Geometry-carried ownership preserves
one structural model and allows the skin to contribute stiffness without
receiving design updates.

Validation rule: every exported patch must have exactly one recognized owner;
all expected lattice subtiles must bind once; all remaining recognized patches
must be passive skin; and the mapping must remain identical across iterations.

## D-013 — Treat NLopt MMA as an optional build feature

Date: 2026-11-11

Decision: compile the MMA implementation only when `HAVE_NLOPT` is defined.
The Visual Studio test project controls this through `UseNLopt`, which defaults
to `false` for portability.

Reason: geometry generation and optimization algorithms 0, 2, and 3 do not
depend on NLopt and should remain buildable without its headers and library.
Algorithm 1 remains available in explicitly NLopt-enabled builds.

Update 2026-12-14. The active Visual Studio 2022 x64 test project enables
NLopt automatically when it finds the matching header, import library,
and DLL. It accepts an explicit `UseNLopt=false` override for builds that
do not use the library. The build copies the selected DLL beside the
executable, which calls NLopt directly.

## D-012 — Keep IritOptRun independent of the text parser

Date: 2026-11-11

Decision: text parsing is implemented in `optimization_config_parser.c`, while
the optimization engine accepts only a completed `OptConfigStruct` through
`IritOptRun(const OptConfigStruct *)`.

Reason: the text file is the current input adapter, not part of the optimizer's
core contract. A future IRIT-language wrapper can initialize and populate the
same structure, validate it, and call `IritOptRun()` without invoking or
depending on the text parser.

## D-011 — Expose one flat optimization configuration object

Date: 2026-11-07

Decision: every externally supplied run, lattice, solver, material, path, and
execution-mode setting is stored directly in `OptConfigStruct`; `IritOptRun()`
accepts only a pointer to that object.

Reason: the planned IRIT-script interconnection needs one unambiguous API
payload. Nested run/environment types, a process-global volume-search flag,
and a separate geometry-only argument created multiple configuration channels
and made scripted invocation state-dependent.

Ownership: callers own their configuration and count arrays. The workflow
deep-copies the complete structure and its dynamic count arrays, so runtime
updates and cleanup do not alter caller-owned input.

## D-010 — Reject export-order inference for passive skin elements

Date: 2026-11-02

Decision: Remove the attempted skin-exclusion logic that parsed generated
`SET_n` ranges and treated the first fixed number of elements in every tile
range as lattice elements, with the remainder treated as passive skin.

Reason: the approach depends on an unverified ordering convention and does not
carry explicit geometry-to-FEM identity for skin versus optimizable lattice
members. A wrong classification can feed skin SED, stress, or volume into a
lattice design variable without an obvious failure. Until a replacement uses
explicit, validated ownership metadata, extra skin elements must trigger the
strict mesh/order mismatch.

Scope: skin remains part of geometry, the INP model, and structural analysis.
This decision concerns only classification for optimization and does not
define the replacement method.

## D-001 — Store durable project records beside the source

Date: 2026-10-24

Decision: Keep root instructions in `AGENTS.md` and detailed records in
`docs/project-history` under `C:\irit\irit\test`.

Reason: Future Codex work launched from the project directory can discover the
instructions and read the same records as the source. The records remain local
and can later be committed to Git without requiring GitHub.

## D-002 — Treat mesh ownership as result-mapping metadata

Date: 2026-10-24

Decision: Use “mesh ownership” only for the mapping from ordered exported
geometry/finite elements to global tile and subtile indices.

Reason: The name can otherwise be mistaken for mesh creation, memory ownership,
or geometric joining. The mechanism is used when assigning solver results to
the design structure and does not enforce body-interface continuity.

## D-003 — Do not claim that current multi-body support is continuous

Date: 2026-10-24

Decision: Describe the present feature as multi-body loading, indexing,
generation, export, and result mapping—not cross-body geometric continuity.

Reason: `NeighbourMatchingB()` processes each body independently. No current
step creates cross-body adjacency, welds geometry, merges mesh nodes, or adds
solver coupling.

Status update, 2026-10-24: the body-local design-matching portion was
superseded by D-006. The absence of a geometry weld, merged mesh nodes, or
solver coupling remains true.

## D-004 — Keep continuity requirements separate

Date: 2026-10-24

Decision: Evaluate design-variable continuity, geometric continuity, and
finite-element connectivity independently.

Reason: Equal thickness parameters do not prove that solids meet, and solids
that appear to meet do not prove that the solver mesh transfers load across the
interface.

## Open decision — Interface continuity target

Before implementation, choose the required geometric target:

- C0/positional continuity: bodies meet without a gap.
- G1/tangent continuity: tangent planes align visually/geometrically.
- C1 parametric continuity: first derivatives also match under a compatible
  parameterization.

The finite-element connection strategy must also be selected: conforming merged
nodes versus an explicit tied/contact/coupling formulation.

## D-005 — Persist and verify finite-element topology

Date: 2026-10-24

Decision: Allocate node and element containers on the first generated INP,
retain element connectivity and element-to-subtile pointers for the entire
optimization, and treat later INP files as coordinate updates that must pass a
strict topology comparison.

Reason: Thickness changes deform the generated node coordinates but, with a
fixed lattice layout and mesh sampling, should not change node IDs, element
IDs, C3D8 connectivity, patch order, or ownership. Preserving this invariant
removes redundant topology reconstruction and prevents silent result-mapping
errors. A detected topology change aborts processing rather than leaving stale
pointers active.

## D-006 — Model continuous bodies as consecutive global W ranges

Date: 2026-10-24

Decision: Require identical U/V lattice counts for all continuous bodies,
allow W counts to differ, and interpret body order as consecutive ranges in a
single global W direction. Run neighbour matching on the resulting flattened
global grid without body boundaries.

Reason: With U-fast storage, concatenating body blocks of size
`U * V * BodyW` is exactly the flattening of one grid sized
`U * V * sum(BodyW)`. This preserves the established tile structure and CSV
order while allowing logical interface members to be matched. It assumes
compatible parameter orientation and does not by itself establish geometric
or finite-element continuity.

Status update, 2026-10-24: superseded by D-007, which generalizes the same
logical-grid model to a user-selected U, V, or W stack axis.

## D-007 — Allow exactly one selected multi-body stack axis

Date: 2026-10-24

Decision: Let the user select U, V, or W through `body_stack_axis`. Bodies are
placed consecutively on that logical axis in ITD order. Counts on the other two
axes must be identical; any difference there is an error. If the public API
leaves the axis at `-1`, infer it only when exactly one count list differs.

Reason: A canonical global 3D structure and flattening should be independent of
how IRIT divides the macro geometry. Explicit body-local-to-global indexing is
required for U and V stacking because body-contiguous storage is equivalent to
global U-fast flattening only for W stacking.

Status update, 2026-10-27: superseded in the active implementation by D-008.
The imported persistent-topology cleanup executes only the first configured
U/V/W count set, so the multi-body stack-axis behavior remains in Git history
but is not present in the current source.

## D-008 — Adopt fixed-topology single-body cleanup

Date: 2026-10-27

Decision: Adopt the externally prepared persistent-topology cleanup as the
active implementation. Store FEM topology in an explicit model, store stable
element IDs on subtiles, build neighbour groups once, and reject thin-tile
removal during an optimization run.

Reason: This makes the fixed-topology invariant explicit and removes repeated
topology parsing, pointer rebinding, and geometric neighbour discovery. The
tradeoff accepted by importing this version is that only the first configured
U/V/W count set is executed; prior multi-body stack-axis support is preserved
in Git history for possible later integration.

Status update, 2026-10-28: the single-body execution restriction is superseded
by D-009. The explicit persistent FEM/lattice containers and fixed-topology
requirements remain active.

## D-009 — Keep multi-body handling at the IRIT generation boundary

Date: 2026-10-28

Decision: Represent all configured macro bodies as one rectangular logical
U/V/W lattice. Keep tiles, subtiles, neighbour groups, design updates, solver
results, and CSV data body-independent. Call IRIT once per macro trivariate and
translate each callback's local tile coordinate into the unified lattice.

Reason: Body partitioning is a property of the macro-shape parameterization,
not of the optimization variables. Restricting body-specific logic to loading,
validation, IRIT dispatch, and export-order FEM binding lets the established
single-lattice optimization pipeline remain unchanged.

Limitation: matching counts on the two non-stack axes provides a logical
correspondence only. It does not verify coincident faces, parameter direction,
watertight geometry, merged mesh nodes, or solver coupling.

