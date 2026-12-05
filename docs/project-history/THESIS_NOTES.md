# Thesis Notes

This file collects technically supportable material for a future thesis. Draft
claims must remain tied to code, experiment logs, solver output, or figures.

## System contribution

The current system integrates parametric lattice generation, heterogeneous
local sizing, finite-element analysis, and iterative design updates. Its
multi-body extension assigns each macro body an independent trivariate map and
lattice resolution while maintaining global tile indices for combined analysis.

## Mesh-to-design result transfer

Generated geometry is tagged with global tile and subtile identifiers. During
export, an ordered ownership table is constructed. After analysis, element
results are assigned back through this table and aggregated into the persistent
tile/subtile design structure. This mechanism connects solver-space quantities
such as strain-energy density and element volume to parametric design variables.

Potential thesis figure:

`macro body -> tile -> subtile -> exported patch -> FE elements -> solver result -> thickness update`

### Persistent-topology invariant

Status update, 2026-10-27: the imported cleanup makes this model more explicit.
`OptFEMModelStruct` owns nodes and elements; subtiles retain permanent element
IDs; and neighbour groups are discovered once and reused. It rejects
`remove_thin_tiles=true` because geometry removal would violate the fixed
topology invariant. These implementation facts still require fresh runtime
evidence on this machine.

The optimization now treats node IDs, element IDs, C3D8 connectivity, exported
patch order, and element-to-subtile ownership as persistent topology. Later INP
files update node coordinates and are rejected if their topology differs. This
is appropriate only while lattice layout, mesh sampling, and export ordering
remain fixed. The implementation was compile-checked and its C3D8 parsing
assumption was checked against one existing 229,376-element INP; a complete
multi-iteration runtime experiment is still required.

## Multi-body method currently implemented

Historical note: the following method was implemented through commit
`4ceb75b`, but it is not present in the active 2026-10-27 imported cleanup,
which executes only the first configured U/V/W count set.

Status update, 2026-10-28: multi-body generation is active again with a
simpler boundary-adapter design. The optimization owns one logical lattice;
IRIT is called once per macro trivariate; body-local callback coordinates are
translated into global lattice indices; and exported FEM order is mapped back
to that same lattice. This is implemented and compile-checked, but a complete
multi-body runtime experiment is still required.

- Load multiple trivariate macro bodies from one ITD input.
- Validate that each body has configured U/V/W lattice counts.
- Assign a global tile-offset range to every body.
- Generate lattice geometry independently in each body's parameterization.
- Combine generated body geometry into one export.
- Preserve global body/tile/subtile identity during result mapping.

## Known limitation: body-interface continuity

The revised neighbour-matching algorithm represents continuous bodies as
consecutive ranges on one selected U, V, or W axis of a global integer lattice.
Counts on the other two axes must match. It can therefore equalize thicknesses
across those logical interfaces. Compatible parameter orientation and physical
coincidence of the macro-body interfaces are assumed rather than geometrically
verified.

This leaves three unproven properties:

1. Geometric contact or watertightness between generated body lattices.
2. Tangent or derivative continuity at the interface.
3. Finite-element load transfer through a conforming or coupled interface.

This limitation is a suitable thesis motivation for validating the logical
correspondence in world space and adding a geometric/solver coupling method.

## Tile counts per deformation-map span

The macro-map knot spans provide parametric regions for varying local lattice
resolution. Positive integer counts define uniform subdivision within each
span. Prefix sums link consecutive span-local coordinates to a single
body-local tile grid and then to the existing global design-variable indices.

For exact composition, scalar axes in segmented bodies retain the requested
total. Each span boundary is assigned the nearest cumulative tile count
subject to a minimum of one tile in every span. The Winglet joint's four
equal V spans receive the scalar total of five as `[1,2,1,1]`.

On an affine B-spline box with unequal knot spans, the generated world-space
tile bounds matched the requested subdivisions in global FFD and exact local
tiling. The curved IRIT torus exported in both deformation modes with all
14 expected tile indices. Two geometry exports with different thicknesses
retained FE connectivity and patch ownership in synthetic global FFD,
exact local, and mixed two-body fixtures. This experiment covers geometry
and export bookkeeping. Multi-body interface load-transfer remains open.

## Proposed interface-continuity research task

Develop a correspondence method that maps boundary lattice connection points
from each body's parametric domain into common world coordinates. Pair points
within a scale-aware tolerance, account for reversed parameter directions, and
represent matched members with shared or constrained thickness variables.
Geometry and analysis continuity must then be established by node merging,
watertight construction, or an explicit solver coupling.

### Winglet interface orientation

Inspection of `C:\IRIT\ASAF\RUN\TEMP_SET\Winglet_knots.itd` on
2026-11-27 verified that the WINGTV and JOINTTV V-min boundaries use
identical U/W knot vectors and control-point coordinates when W is reversed
on one side. The minimum-to-minimum correspondence differs from the
optimizer's implicit first-body V-max to second-body V-min correspondence.
The matching macro faces establish positional coincidence for this model.
They do not establish tile or finite-element connectivity.

## Skin-boundary observation

For the curved Winglet case, approximate/global FFD deformation produced
negative-Jacobian skin trivariates. Exact local deformation was selected for
the repaired path. This is an engineering observation, not yet a general proof;
future experiments should record geometry, deformation settings, Jacobian
statistics, runtime, and failure counts.

Implementation update, 2026-11-19: exterior skin thickness is independently
configurable on the six parametric sides. The configuration is applied only
at the unified lattice's outer boundaries, allowing open, asymmetric, or
closed skins without introducing intentional internal interface skins. This
is compile-verified but still requires geometry and solver validation.

Benchmark, 2026-11-27. The Winglet with 0.1 skin on W-min and W-max exported
500 tiles in 14.77 s using control-point FFD and common-degree elevation.
All 121,500 C3D8 elements had positive sampled Jacobians at the center and
eight Gauss points. Nonpositive corner samples occurred in 16 lattice
elements and zero skin elements. These are mesh sign checks. Solver
convergence and skin-to-lattice load transfer remain open.

In exact composition, uniform knot insertion produced avoidable subdivision.
In a box regression fixture, the export went from 7,098 to the expected
154 elements after preserving the native tile representation. Node samples
from the new mesh coincided with positions in the denser mesh to 1.62e-12
model units. This supports the distinction between refining a representation
and changing its geometric map.

## Passive-skin optimization ownership

The skin must participate in structural analysis while remaining outside the
lattice design-variable update. An attempted method that classified a fixed
prefix of each generated tile's FEM range as lattice and the remainder as skin
was removed on 2026-11-02 because the export ordering was not established as a
stable identity contract. This negative result supports using explicit
geometry-to-element ownership metadata and validating complete, disjoint
lattice and skin element sets before optimization results are aggregated.

Implementation update, 2026-11-13: the optimizer now classifies full-face skin
trivariates in the undeformed unit tile, carries explicit owner metadata through
deformation, and reconstructs the final export-order ownership table before INP
binding. Skin elements remain in the connected analysis model but are excluded
from subtile SED, volume, compliance, sensitivity, and thickness updates. Fixed
skin volume is separated from evolving lattice volume for the MMA target. This
method is compile-verified but still needs a complete skinned solver run and
evidence that the intended skin/lattice interface transfers load correctly.

## Configuration-driven structural boundary definitions

Implementation update, 2026-11-19: the temporary ANSYS adapter now selects
support and pressure surfaces before deformation using macro-body identity and
parametric U/V/W boundary identity. Material constants, pressure, and fixed
translational DOFs are configuration inputs. This avoids reconstructing
regions from deformed Cartesian coordinates, but generated-INP and solver
validation remain outstanding.

## Cantilever MMA benchmark planning

On 2026-12-02, the supplied `Beam1.itd` matched the SHA-256 of
`C:/irit/Asaf/RUN/Arch/20261017_111645/Run_1/defMap.itd`. The archived INP
used a 30 × 75 × 300 mm envelope, aluminum at 70 GPa with Poisson ratio
0.33 and density 2,700 kg/m³, a W-min clamp, and a resultant of −1,000 N
in Y. Its 96 loaded tip nodes span a wider band than the proposed central
20% face selection. Summing the archived element results gives a mass of
0.44542 kg and twice the elastic strain energy of 1.25570 J. The archive
provides a scale and load reference. A new uniform baseline is needed for
the matched-load compliance comparison.

Scratch geometry exports used an unskinned type-0 cross lattice, a 2 × 5 × 20
U/V/W tile grid, a 0.015 geometry scale, and `mesh_sample = 4`. With uniform
thickness 0.1372, both deformation modes exported 37,800 C3D8 elements with
identical connectivity. The maximum node coordinate difference was 6.16e−15 m.
Integrating the exported element Jacobians gave about 0.44632 kg. The same
18 of 90 W-max element faces had centroids within the central V band across
all six scratch exports. Uniform thicknesses 0.04, 0.10, 0.126, 0.1372, and
0.22 had positive sampled Jacobians at all Gauss points and corners in the
exact exports. Heterogeneous thicknesses and compliance remain unverified on
this setup.

For the fixed-force MMA benchmark, the IRIT type-0 cross at constant
nonzero center shape showed a finite change in junction volume when the
first arm radius changed from the all-equal case. With zero center shape,
both junction formulas agree in the limit of equal radii. The full Beam1
mesh at 0.1738 uses about 0.4456 kg with this setting. Compare optimized and
uniform results using the same junction rule and force vector.

The local compliance derivative is computed from changes in the energy of
the affected tiles at frozen displacement. The code checks volumetric and
elastic energy agreement before using the derivatives and qualifies them
with full-solve differences. Local samples reproduce the INP, including
node correspondences at merged interfaces. See
[D-022](DECISIONS.md#d-022--qualify-ansys-mma-on-the-solved-cantilever).

The full Beam1 workflow test used a synthetic one-mode solver backed by the
local element evaluator. It retained the INP loads across all 26 accepted
designs, used 50 solves including 24 probes, and saved a final mass ratio
of 0.99547. The normalized compliance of 0.62915 measures the synthetic
model. The live ANSYS element and sensitivity check is still needed for
benchmark evidence. [Run summary](../cantilever-mma-plan.html#verification)

## Evidence still needed

- For the fixed-load ANSYS cantilever, compare force work, twice integrated
  elastic strain energy, and mass computed from undeformed element volumes.
  Clamp reaction balance can help diagnose the first Workbench model. The
  force-work check uses the load vector prescribed by the optimizer.
  Synthetic files exercised the import on two IRIT meshes after an SED update.
  Live ANSYS element-formulation and sensitivity checks remain pending.

- Reproducible build command and compiler/linker configuration.
- Baseline single-body and multi-body input datasets.
- Solver versions and complete run configurations.
- Interface gap and overlap measurements.
- Mesh-connectivity checks at body interfaces.
- Convergence plots and objective/volume histories.
- Comparison of exact deformation and approximate/global FFD paths.
- Screenshots or rendered figures tied to named experiment runs.

## Writing rule

Do not convert an implementation intention into a thesis claim. Use wording
such as “implemented,” “verified,” “observed,” or “proposed” only when the
corresponding evidence level is recorded.

