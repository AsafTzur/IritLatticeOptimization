# Project Context

Last reviewed: 2026-12-04

## Purpose

The project develops an IRIT-oriented iterative optimization workflow for
heterogeneous lattice structures. It generates lattice geometry inside one or
more trivariate macro bodies, exports a finite-element model, runs a structural
solver, maps solver results back to lattice design variables, and updates local
thicknesses over repeated iterations.

## Principal files

- `test.c`: optimization driver, geometry generation, solver integration,
  result mapping, design updates, and utility code.
- `opt_config.h`: the single flat public `OptConfigStruct` and the
  `IritOptRun(const OptConfigStruct *)` entry-point declaration.
- `optimization_config_parser.c/.h`: the current text-file adapter that
  initializes, populates, validates, and releases `OptConfigStruct` inputs.
- `legacy_fea.c/.h`: removable compatibility module containing the CalculiX
  backend and the temporary configuration-driven ANSYS INP additions.
- `ansys_results.c`: private solver result readers for the fixed-force ANSYS
  CSV bundle, Mechanical directional deformation text exports, the legacy
  SED and volume tables, and the design summary CSV.
- `ansys_mma.c`, `ansys_mma_mesh.c`, and `ansys_hex8.c`: fixed-force
  algorithm 1 workflow, local IRIT geometry derivatives, and the elastic
  C3D8 energy and volume evaluator.
- `opt_config.txt`: editable run, material, optimization, and path settings.

The `t1` directory contains older comparison copies. It is not a substitute
for version control, and its files must not be assumed to be authoritative
without checking their timestamps and contents.

## Runtime workflow

Fixed-force MMA can extend a completed, budget-limited archive through the
optional `mma_resume_folder` setting. `max_iterations` is the total solve
budget across the original and continued work. See the
[restart procedure](../IRIT_MMA_ANSYS_TODO.md#continue-a-completed-mma-run).

1. Parse and validate the unified configuration.
2. Resolve default paths relative to `root_folder`.
3. Load every trivariate macro body from the configured ITD file.
4. Assign per-body lattice counts and non-overlapping global tile offsets.
5. Allocate the persistent global tile/subtile design structure.
6. Generate each body's microstructure and combine the results for export.
7. Record the exported geometry-patch-to-tile/subtile ownership map.
8. Export ITD and INP geometry; initialize FE topology on the first export and
   verify the same topology on later exports while updating node coordinates.
9. Run ANSYS or CalculiX.
10. Read element SED/volume results through persistent element-to-subtile
    associations.
11. Update thickness design variables and match neighbours on the combined
    global grid, including interfaces on the selected U, V, or W stack axis.
12. Record results and repeat until convergence or the iteration limit.

For skinned cross tiles, generated trivariates carry explicit lattice or
passive-skin ownership. Both groups remain in the same INP model, but only
lattice-owned elements bind to subtiles and participate in design updates.
Passive-skin patch ownership is validated across iterations and its fixed
volume is separated from the evolving lattice-volume constraint.

Exterior skin is configured as six thicknesses ordered U-min, U-max, V-min,
V-max, W-min, W-max. Zero disables a face. Skin is generated only on the
corresponding boundary of the unified global tile grid, not on internal tile
or consecutive-body interfaces.

Skinned tiles retain common-degree elevation for control-point FFD. Exact
composition uses the native tile representation. Neither path inserts
additional uniform knots.

`target_volume_fraction = 0` skips the initial volume-fitting loop; a positive
fraction enables it. There is no separate target-volume enable flag.

The temporary structural FEM adapter reads material properties, pressure, and
support/load regions from `OptConfigStruct`. Regions are specified by a
zero-based macro-body index and one of six parametric faces; support DOFs are
fixed-translation flags in X/Y/Z order.

The opt-in ANSYS cantilever mode uses fixed global Y nodal loads from the
centered W-max tip band and consumes the result bundle from Workbench.
Algorithm 1 calls NLopt from C and checks local geometry sensitivities
against full ANSYS solves before accepting thickness updates. It supports
both compliance objective directions under a baseline-volume constraint.
The SED modes can use the same benchmark. The ordinary pressure workflow
retains its existing result format. See the [ANSYS checklist](../IRIT_MMA_ANSYS_TODO.md).

Fixed-force algorithm 1 requires type-0 control-point FFD and an x64 build
with NLopt. The executable reads an explicit config path when supplied and
otherwise uses `opt_config.txt` from its working directory. Each solve
archive copies work-directory files, so a copied config may differ from the
configuration used at launch.

## Terminology

### Body

One trivariate macro-shape map loaded from the ITD input. Each body can have
its own U, V, and W tile counts. Each axis entry may be a scalar or a
bracketed list with one positive count per deformation-map knot span.
Top-level commas separate bodies in ITD order. The sum of a bracketed entry
is the body tile count used for global indexing and stack-axis validation.

Span placement follows parametric knot order. In global FFD, unbracketed
axes keep uniform whole-domain spacing. For a segmented body using exact
local tiling, unbracketed axes keep their tile totals and place a tile
boundary on each knot. Each span needs at least one tile. A bracketed list
controls the distribution explicitly.

### Tile and subtile

A tile is one lattice cell. A subtile is a generated component or design
variable within that tile, such as one face arm or diagonal rod.

### Mesh ownership

Mesh ownership is bookkeeping, not filesystem ownership and not an additional
mesh. It maps an exported geometry patch—and therefore its ordered finite
elements—back to the global tile and subtile that generated it. The optimizer
uses this map to accumulate solver quantities into the correct design variable.

### Continuity

Three different continuity requirements must remain distinct:

- Design continuity: paired interface members use compatible thicknesses.
- Geometric continuity: generated solids meet without gaps or overlaps.
- Analysis continuity: the finite-element mesh is conforming or otherwise
  coupled across the interface.

Matching thickness values alone does not prove geometric or analysis
continuity.

## Current multi-body limitation

Status update, 2026-10-27: the active imported cleanup parses multiple U/V/W
count values but executes only the first set. The selected-axis multi-body
implementation described below remains available in Git history through commit
`4ceb75b`, but it is not active in the current source.

Status update, 2026-10-28: superseded. The active implementation resolves all
body count sets into one logical lattice and calls IRIT separately for every
macro trivariate. Optimization data remains body-independent. Counts must
match on the two non-stack axes. This restores logical cross-interface
neighbour matching but still does not establish geometric or FE continuity.

Bodies are placed consecutively on one configured logical U, V, or W stack
axis; counts on the other axes must match. Design-thickness matching crosses
those logical interfaces. There is still no verification of compatible
parameter orientation, geometry weld, node merge, or solver coupling generated
by `test.c`. Geometric and analysis continuity are therefore not guaranteed.

## Required future cross-body interface workflow

1. Identify touching body-face pairs.
2. Verify positional coincidence of the macro-body interfaces.
3. Determine parameter orientation, including reversed U/V directions.
4. Match compatible interface grids or define a nonmatching correspondence.
5. Compare connection points in world coordinates.
6. Build persistent cross-body adjacency records.
7. Share or constrain paired interface thickness variables.
8. Join geometry and create a conforming mesh, or define an explicit solver
   coupling when a conforming mesh is not possible.
9. Validate positional continuity, requested tangent continuity, watertightness,
   and solver connectivity.

## Verification status

- The source was inspected to establish the current workflow and limitations.
- The October 23 history was reconstructed from timestamped local copies
  because no Git repository existed at the time.
- No new multi-body interface-continuity implementation or runtime validation
  has been completed as of this review.

