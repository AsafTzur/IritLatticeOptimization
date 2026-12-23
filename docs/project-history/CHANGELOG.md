# Changelog

## 2026-12-23 — Continue a budget-limited fixed-force MMA run

Added the optional `mma_resume_folder` setting in `opt_config.h` and
`optimization_config_parser.c`. In `ansys_mma.c` the optimizer rebuilds its
state from archived FE results using the existing optimization loop. The
resume path requires a finished budget-limited run, a larger total budget,
and matching solver decks. It writes a new archive. See the
[launch example](../IRIT_MMA_ANSYS_TODO.md#continue-a-completed-mma-run).

A PowerShell archive check verified the 50-solve finish marker, 2 × 10 × 40
lattice header and 250 required nonempty files in `20261222_223611`.
Applying the move update to the archived designs at solves 46–49 reproduced
all 2,900 solve-49 move limits exactly. The 4,800 solve-50 arm entries
also agreed within each shared variable group.
MSVC `cl /TC /Zs` with the Release x64/NLopt defines checked `test.c`
and `optimization_config_parser.c` and exited 0. `git diff --check` was
clean. This source-only verification did not exercise a resumed solve.

Updated the MMA startup message in `test.c` to print the selected archive
or uniform starting thickness. Added resume guidance to `opt_config.txt`
and the ANSYS cantilever example. Set the external Release-folder
`opt_config.txt` to resume `20261222_223611` with a total budget of 100.
Readback matched the archived 2 × 10 × 40 lattice, mesh sample and 50-solve
finish record. The MSVC syntax check passed again after the driver edit.

## 2026-12-22 — Allow larger fixed-force MMA solve budgets

Removed the fixed ceiling of 50 from the fixed-force algorithm 1 checks in
`optimization_config_parser.c`. The benchmark config still specifies 50.
The [ANSYS checklist](../IRIT_MMA_ANSYS_TODO.md) now identifies this as a
benchmark setting. Source inspection confirmed the positive-budget check
and the use of `MaxIterations` in the solve loop. The user requested no
compilation or executable tests while an optimization was running.

## 2026-12-22 — Use zero center shape for fixed-force MMA

Recorded the December 19 change to `test.c`. For fixed-force algorithm 1,
`PreProcessTile` passes zero center shape on all six type-0 cross arms.
Both exported designs and local sensitivity probes use this callback.
`RunWorkflow` prints the selected junction geometry. The SED geometry and
the MMA gradient acceptance criteria retain their previous settings.

The Release x64 build (`.build/mass250-check/build-release.cmd`) completed.
An isolated native MAPDL verification accepted the first MMA update after
26 solves. The subsequent user run `20261219_233841` recorded 12 passing
gradient checks and 25 accepted updates in 50 solves.

## 2026-12-19 — Record the current fixed-force geometry and MMA launch

Reconstructed from the working-tree diff and archived results. `test.c`
now uses the standard type-0 cross-tile center shape (0.4) for fixed-force
runs. The earlier benchmark overrode it to zero. The historical 250 g
calibration and gradient comparisons used the zero-center-shape geometry.
See [D-022](DECISIONS.md#d-022--qualify-ansys-mma-on-the-solved-cantilever).

Documented the result files, compliance definition, and the need to pass the
same config explicitly to Debug and Release in the
[ANSYS checklist](../IRIT_MMA_ANSYS_TODO.md). Both installed x64 binaries
generated Beam1 in geometry-only mode with the TEMP_SET settings. Both
rejected the Release shortcut's settings because they disable FFD.

Rebuilt the checked-out Release x64 source with
`.build/mass250-check/build-release.cmd`. An inline `py -3 -` test of the
rebuilt executable exported the mesh with each MMA objective and rejected
fixed-force algorithm 1 with FFD disabled. The same script parsed the
standalone MAPDL adapter. The build emitted C4201, C4100, C4101, and LNK4098.
These checks started no structural solve.

## 2026-12-14 — Export full-precision displacements from Workbench

Saved a native APDL Commands object named
`IRIT high-precision displacement export` under Solution in the active
Beam1 Workbench project. It writes the solved nodal displacement vector
in metres to the existing `TEMP_SET/Displacements.csv` input using
explicit scientific formatting. This removes reliance on the Workbench
display precision for the MMA displacement data. The C importer and the
gradient method remain the same.

Verified the APDL export on the saved result in a Workbench project copy.
The generated input deck places the export after the structural solve.
The same deck also completed a fresh isolated MAPDL baseline solve with
zero solver errors. Its output passed the C element check and all 898
local gradients computed successfully. An isolated Workbench batch baseline
also produced its native CSV at the five-digit display setting and passed
the same C replay with all 898 local gradients.

## 2026-12-14 — Remove the unsupported Workbench core-count setting

Removed `MinimumNumberOfCores` from the active
`C:/irit/Asaf/RUN/ANSYS_SET/RunWB.wbjn`. The installed Workbench reported
that the property was unsupported during run `20261214_211819`. The same
attempt lost its shared ANSYS license and failed during model attachment.
A model-only batch run on a project copy completed the external-model
refresh and exported the SOLID185 B-bar input. No solve was launched.

## 2026-12-14 — Link NLopt in the Visual Studio test project

The active `../windowsVC2022/test/test.vcxproj` imports
`test-nlopt.targets`. An x64 build discovers the installed NLopt header,
import library, and DLL, defines `HAVE_NLOPT`, and deploys the matching
DLL beside the executable. The existing C implementation calls
`NLOPT_LD_MMA` directly. `test.c` also identifies the Visual Studio build
option in its diagnostic for an executable built without NLopt.

Removed the experimental `ansys_mapdl_script` setting from `opt_config.h`
and `optimization_config_parser.c` and its Python dispatch from
`legacy_fea.c`. The native Workbench batch invocation supplies structural
results to the same optimizer.

Built the actual Visual Studio project with MSBuild in Debug x64 and
Release x64 and rebuilt the command-line Release executable. `dumpbin
/imports` showed direct `nlopt_create` and `nlopt_optimize` imports in both
Visual Studio executables. The deployed DLL matched the local NLopt
2.11.0 binary by SHA-256. Both executables exited 0 and exported Beam1 in
`--geometry-only` runs. No optimization or ANSYS solve was launched.

## 2026-12-13 — Run fixed-mass compliance maximization with ANSYS MAPDL

Reconstructed on 2026-12-14 from the local source diff, Saturday Codex
session, and archived run. The work is present in the local worktree.
`opt_config.h`, `optimization_config_parser.c`, and `opt_config.txt` expose
the MMA objective and volume tolerance. `ansys_mma.c` applies the objective
direction to proposal, acceptance, and convergence. `legacy_fea.c` invokes
the optional `run-cantilever-mapdl.py` batch adapter, which saves the solver
report and exports the solver-reported mass in the design-parameter CSV.
`build-ansys-mma.cmd` discovers the local NLopt 2.11.0 installation, and
`test.c` points users of a build without NLopt to that script. The 250 g
example now uses the 50-solve limit.

The session built Release x64 and launched
`py -3.14 .build/mma-cantilever/run.py`. The saved run completed 50 MAPDL
solves, passed 12 finite-difference comparisons, and accepted the baseline
and 25 updates. The optimizer stopped at the solve budget and restored the
best INP. See the [benchmark record](THESIS_NOTES.md#fixed-mass-mma-compliance-maximization).

## 2026-12-12 — Report maximum deformation from the nodal vectors

`ansys_results.c` now computes the maximum magnitude of the validated nodal
displacement vectors for fixed-force ANSYS. `Summary.csv` reports the value in
its existing `MaxDeflectionMm` column. The design-parameter CSV still supplies
the mass check. It can have a zero or blank deformation parameter. The reader
keeps empty CSV fields in place and preserves the legacy two-value call.
`docs/IRIT_MMA_ANSYS_TODO.md` describes the result sources and units.

Built Release x64 with `.build/mass250-check/build-release.cmd` and rebuilt
the replay harness with `.build/sed-repair/run-build.cmd`. Ran `py -3.14
.build/deformation-check/check.py`. The production workflow reported
5.88025939776 mm from the archived combined displacement CSV and from the
three directional text files with a blank deformation before the mass column.
Both cases reproduced the archived mass and compliance. The check also wrote
two corrected summary copies for the December 12 archives. No new solve ran.

## 2026-12-12 — Diagnose and retune fixed-force algorithm 3 SED

The archived `20261212_204243` Beam1 run used a 2,200 Pa effective SED target
and finished its logged iterations at 435.92 g and 0.59331 J, from 164.39 g
and 5.87930 J. Its `SED.txt` contains only a header. The fixed-force importer
computed SED from the Mechanical element strain energy and volume tables.

`test.c` now writes `SubtileSED.csv` under each fixed-force algorithm 3
iteration archive. The report records SED and its effective target in Pa, the
solved thickness, and the next thickness after neighbour matching. The console
reports the number of arms above and below target. `opt_config.txt` documents
the units and update direction. The SED ratio and clamp retain their existing
values. In `C:/irit/Asaf/RUN/TEMP_SET/opt_config.txt`, changed only `sed_value`
from 20 to 120,000 (132,000 Pa effective). The original is saved under
`.build/sed-repair`.

Built Release x64 with `.build/mass250-check/build-release.cmd`. Replayed the
baseline through `ProcessIterationData` with the new target and integrated
the next mesh at 107.29 g. ANSYS MAPDL batch solves of both meshes returned
5.62975 J and 8.80978 J with zero solver errors. A full Workbench optimization
was outside this verification.

## 2026-12-10 - Prepare a calibrated 250 g MMA configuration

The user's latest run used algorithm 3 and grew from 164 g to about 615 g.
Added `docs/ansys-cantilever-250g.opt_config.txt` with algorithm 1, calibrated
starting thickness 0.125572768378, minimum thickness 0.04, an 80-solve budget,
and thickness tolerance 0.0005. Existing MMA uses 5% relative moves and accepts
99.5-100% baseline volume, giving approximately 248.75-250 g at fixed density.
See `docs/ansys-250g-tuning.md` for evidence and usage. These settings do not
change the user's active TEMP_SET configuration automatically.

`ansys_mma.c` now restores `Strain Energy.txt` and `Volume.txt`, matching the
current production importer, instead of requiring unavailable element CSVs.
Built `.build/mass250-check/run-build.cmd`; geometry calibration integrated
the exported mesh at 0.250000002265 kg. A no-solve harness call to the actual
`RestoreMmaDesign` using archived Run_1 passed its full import and energy/mass
checks. Compiler warnings C4201, C4100, C4101 and LNK4098 remain. No full MMA
optimization or new ANSYS solve was run.

## 2026-12-10 - Accept ANSI and UTF-8 Mechanical volume headers

`ReadAnsysElementResults` was rejecting the current `Volume.txt`: Mechanical
wrote superscript 3 as byte B3, whereas the source header used UTF-8 C2 B3.
`ansys_results.c` now accepts both explicit byte sequences, independently of
the compiler source code page, and prints the actual unexpected header on
failure. Unit conversions and complete element-ID validation remain required.
The shared design-summary parser also now maps mass/deformation using the
Workbench description row, preserving the legacy order for unlabeled files.

Built the production-reader harness using `.build/element-check/run-build.cmd`
(compiler/linker warnings C4201, C4100, C4101 and LNK4098). Reading the live
TEMP_SET exports succeeded for all 45,360 elements: energy 2.93964353549 J,
volume 6.08862456000e-5 m^3, reported mass 0.164393057438 kg, deformation 0 m.
`py -3 .build/element-check/check.py` passed identical ANSI/UTF-8 imports and
rejection of an incorrect cm^3 header. No full optimization run was performed.

This log records material project changes. Entries made before local source
control is initialized may be reconstructed from local files and timestamps.

## 2026-12-10 — Read Mechanical text element results in benchmark mode

`ansys_results.c` now uses the existing ID-indexed table parser for Mechanical's
`Strain Energy.txt` and `Volume.txt` exports in fixed-force benchmark mode.
It requires fresh files with the expected tab-separated headers and converts
mJ to J and mm³ to m³ before the existing energy and mass consistency checks.

## 2026-12-05 — Read Mechanical directional deformation for ANSYS MMA

`ansys_results.c` now imports current `X_Deformation.txt`,
`Y_Deformation.txt`, and `Z_Deformation.txt` when the solver has not
provided a current combined CSV. It validates a complete row set for
each axis by INP node ID, reads mm or m from the headers, and writes
`Displacements.csv` in metres after all three components validate.
`test.c` documents the nodal displacement units, and `ansys_mma.c`
uses the same CSV filename for accepted-design restoration.
See [D-023](DECISIONS.md#d-023--normalize-mechanical-directional-deformation-on-import).

The Release x64 build with NLopt linked successfully. A harness using the
production reader matched all 223,584 nodes in the supplied ANSYS texts
and independently checked all converted values and CSV readback. It also
checked shuffled sparse IDs, mixed mm/m units, stale CSV fallback, and
rejection of stale or missing axis files and malformed tables. This check
used the existing exports and did not launch a structural solve.

## 2026-12-04 — Enable fixed-force ANSYS MMA

`ansys_mma.c` gives fixed-force algorithm 1 its own validation, trial
acceptance, and solve-budget workflow. `ansys_mma_mesh.c` maps local IRIT
tile samples to persistent FE nodes and differentiates frozen-displacement
energy and element volume. `ansys_hex8.c` implements the B-bar benchmark
element model. The optimizer shares neighbour thicknesses, checks measured
element output and full-solve finite differences, screens candidate volume,
and retains the best feasible solved design. The ordinary pressure workflow
retains its previous geometry and update rules.

The fixed-force cross-tile benchmark uses zero center-shape parameter to
remove the jump at equal arm radii. The example uniform start of 0.1738
gives approximately 0.4456 kg on the full benchmark mesh. Added a Release
x64 Windows build script and the first-run checklist.

The published build script compiled and linked with NLopt 2.11.0. A
separate build without NLopt also linked. The Hex8 analytical fixture
passed rigid translation, uniform strain, volume, and inverted-element
checks. The synthetic solver uses a fixed one-mode displacement basis and
the available element evaluator. The reduced and full Beam1 benchmarks
each passed 12 finite-difference checks and accepted 26 designs in 50
solves. The full `run-mma.py full` fixture finished at 99.55% of baseline
mass, retained identical nodal load records, and restored its archived
best INP byte for byte. The legacy pressure, SED, geometry-only, and
invalid-export fixtures passed. No live ANSYS solve ran in this workspace.

## 2026-12-04 — Consolidate solver result readers

Moved the design summary and legacy SED/volume import out of `test.c` into
`ansys_results.c`. Both result formats share the mesh ID index. Legacy
element values are assigned during import so the driver aggregates solved
elements into subtiles without retaining parser state. The fixed-force
summary is read once, and `legacy_fea.c` owns the pre-solve INP check.

Release x64 with NLopt linked using `.build/ansys-mma/build.cmd`. The
`run-fixtures.py` suite passed. A before-and-after run using out-of-order,
sparse legacy tables with repeated IDs produced identical thickness CSVs
and matching iteration summary values. No live structural solve was run.

## 2026-12-04 — Reuse INP loads in ANSYS compliance checks

The fixed-force ANSYS path reuses the nodal force vector written by IRIT for
`F·u` and checks it against integrated ANSYS strain energy. `ansys_results.c`,
`test.c`, and `legacy_fea.c` drop the required force, reaction, and completion
CSV inputs. The importer checks that the displacement, energy, volume and
existing summary outputs were written after the current solver launch.

Ran `.build/ansys-mma/build.cmd` and `run-fixtures.py`. Release x64 with
NLopt and two synthetic SED iterations passed with only the four result
files. The reader rejected a volume file retained from the previous solve.
Geometry-only and legacy pressure fixtures passed. Live Workbench remains
unverified.

## 2026-12-04 — Add the fixed-force ANSYS validation path

`ansys_results.c` imports nodal displacement and applied force, integrated
strain energy, undeformed volume, and clamp reaction. It checks freshness,
mesh IDs, load, work–energy consistency, and reported mass before permitting
a design update. `test.c` groups these results using existing FE ownership,
reports compliance and volume against the first solved design, and archives
the validated iteration. The ANSYS adapter writes baseline tip face-area
weights as frozen nodal forces and verifies successive INP connectivity.
Configuration adds an opt-in force and centered tip fraction. The existing
pressure and geometry-only modes remain selectable.

Visual C++ Release x64 compiled and linked with NLopt. A synthetic result
exporter exercised two SED iterations on Beam1 and preserved the 1,000 N
nodal load across the thickness change. The geometry-only mesh matched the
earlier export apart from the embedded path. Pressure mode and rejection of
stale, malformed, and physically inconsistent fixture results were tested.
Workbench execution and the sensitivity-based MMA update are pending.

## 2026-12-04 — Promote the active optimization baseline

The active `test.c` retains per-span tiling and the compact skin geometry
described below. It computes the macro-map volume in the dedicated volume
mode and skips the per-iteration ITD export. INP export continues through
the same path. Release x64 compilation and linking with NLopt succeeded
using the local Visual C++ toolchain and installed IRIT libraries.

## 2026-11-27 — Remove uniform skin-tile knot refinement

`test.c` now retains common-degree elevation for FFD skin tiles and
composes native trivariates in exact mode. Both modes omit uniform knot
insertion. The inserted knots had increased the cost of FFD and volume
integration. Exact composition also propagated those knots into a form
that IRIT's INP exporter subdivided, multiplying the element count.
`opt_config.txt` explains the deformation setting.

Visual C++ 2022 built the change. On the Winglet with two 0.1 W-face skins
and `mesh_sample = 4`, the instrumented 120-tile FFD case took 31.73 s
before and 3.36 s with degree elevation alone. The rebuilt executable
exported 500 tiles in 14.77 s. All 121,500 C3D8 elements had positive
Jacobians at the center and eight Gauss points. Corner samples flagged
16 lattice elements in the 500-tile case and zero skin elements. A
120-tile FFD run preserved FEM connectivity and 240 passive-skin patch
assignments across a 5% thickness change.

On the exact skinned box, the new path exported and bound the expected 154
elements in 1.52 s. The previous export contained 7,098 elements. Each new
node was within 1.62e-12 model units of a previous node. The reduced
25-tile Winglet exact case took 76.16 s with the native trivariates. The
old path reached only its first tile callback in a 95-second test.

## 2026-11-27 — Distribute scalar counts across spans in exact local tiling

The Winglet run exited at initialization with exact local tiling because the
second body's uniform five-tile V grid crossed its four knot spans.
`test.c` now derives a positive count for each span while preserving the
scalar total. It reports the distribution when it adjusts the uniform grid
and identifies the minimum valid total when the count is too small.
`opt_config.txt` now describes the exact placement rule.

Visual C++ 2022 compiled and linked the change. The exact nonaligned
synthetic fixture exported all 14 tiles and the insufficient-count fixture
reported the required minimum. The segmented, scalar, and multi-body smoke
cases passed. The copied Winglet configuration completed exact geometry
and INP export and bound all 22,680 elements to 120 tiles.

## 2026-11-27 — Support tile counts per deformation-map knot span

- `optimization_config_parser.c` and `opt_config.h` accept mixed scalar and
  bracketed U/V/W body entries and retain both per-body totals and span
  counts. `opt_config.txt` documents the syntax.
- `test.c` validates each list against the body's knot spans, places tiles
  using the requested repeats, and maps them to the unified lattice for
  thickness, skin, FEM selections, and patch ownership. Exact local tiling
  passes interval counts to IRIT and translates span-local callback indices.
  Global FFD adjusts placement on bracketed axes.
- Visual C++ 2022 compiled and linked the updated executable. Geometry-only
  checks covered mixed entries, all three axes, two bodies, both deformation
  modes on the IRIT torus, and invalid count configurations. Three scalar
  fixtures reproduced the previous executable's CSV, ITD, and INP
  byte-for-byte. A two-export binding check after a thickness change passed
  for mixed global FFD, exact local, and mixed two-body configurations.
  The exact skinned fixture exported seven passive patches, one per
  exterior V-min tile. No external structural solver ran.

## 2026-11-20 — Remove superseded FEM proposal files

Removed `inp_fem_params.h`, `InpFEMParams_examples.txt`, and
`PASSIVE_SKIN_REPAIR_SUMMARY.md` from the active tree. The implemented flat
`OptConfigStruct` and configuration-driven compatibility adapter are now the
active definitions; durable implementation history remains under
`docs/project-history/` and in Git history.

## 2026-11-20 — Remove stale comments and unused ANSYS writer

Purpose: restore accurate function documentation after the solver and
configuration refactors and keep the active C sources aligned with the local
IRIT comment style.

Changes:

- Removed the unused Cartesian cantilever ANSYS INP writer and its declaration.
- Renamed the active writer from its obsolete Winglet-specific name to
  `AddAnsysStructuralDefinition` and updated diagnostics and INP block markers.
- Removed orphaned configuration-parser and lattice-count comment blocks from
  `test.c`.
- Corrected the comment attached to CalculiX cleanup, documented previously
  undocumented ownership/topology helpers, and added parser-helper comments.
- Renamed the general face-count constant so it no longer implies skin-only
  use, and made fixed real-array parsing require the documented brackets.

Verification:

- Visual C++ and whitespace results are recorded in the current handoff.

## 2026-11-19 — Read active structural FEM definitions from configuration

Purpose: remove Winglet-specific material, support, and pressure constants
from the active ANSYS INP augmentation path.

Changes:

- Added configurable zero-based support and pressure body indices, six-way
  parametric face selections, fixed translational DOFs, and pressure in Pa.
- Generalized pre-deformation SUPPORT/PRESSURE tagging from V/W-specific logic
  to U-min/U-max/V-min/V-max/W-min/W-max selections.
- Changed the ANSYS writer to use configured Young's modulus, Poisson ratio,
  density, pressure, and support DOFs.
- Added validation for FEM values and for body indices after loading the macro
  shape's actual trivariate count.

Verification:

- Visual C++ 2022 compiled `test.c` and `optimization_config_parser.c` in x64
  C mode with `/W4`; only the existing IRIT nameless-union warnings appeared.
- No generated-INP or ANSYS runtime validation was performed.

## 2026-11-19 — Export Winglet material when SUPPORT is missing

- In `legacy_fea.c`, continue writing the Winglet material and solid section
  when the exported support surface is missing or empty. Emit `SUPPORT_NODES`
  and its boundary condition only when support nodes are available.
- The Winglet test pressure is set to 5 kPa in `legacy_fea.c`.
- The material and section cards were verified in the existing INP after a
  direct edit. The updated exporter was not run.

## 2026-11-19 — Move the Winglet support to V-max

- Changed `OPT_SUPPORT_SIDE` in `test.c` to select the first body's parametric
  V-max face. The Winglet INP writer still fixes translations 1–3 at the
  selected solid-element nodes.
- The inspected V-max output contained no `SUPPORT` tag in the ITD and no
  `SUPPORT` surface in the INP. The failing selection check remains unverified.

## 2026-11-19 — Check per-tile skin presence directly

- In `test.c`, track whether any of the six configured faces applies positive
  skin thickness to the current tile and use that flag to gate refinement.
  Keep the maximum applied thickness for passive-skin classification.
- `git diff --check` passed for the source edit. No build or solver run was
  performed.

## 2026-11-19 — Use zero target fraction to skip initial volume fitting

Purpose: remove the redundant `use_target_volume` configuration switch.

Changes:

- Removed `UseTargetVolume` from `OptConfigStruct` and removed parsing of
  `use_target_volume`.
- Changed workflow dispatch so `target_volume_fraction > 0` runs the initial
  fitting loop, while zero starts directly from `initial_thickness`.
- Added explicit validation that the fraction is in `[0, 1]` and its relative
  tolerance is in `[0, 1)`.
- Updated `opt_config.txt` to use `target_volume_fraction = 0`.

Verification:

- Visual C++ compilation and whitespace validation are recorded with the
  accompanying six-face skin change below.

## 2026-11-19 — Configure skin thickness independently on six outer faces

Purpose: allow a run to select any combination of U/V/W minimum and maximum
exterior skins, including different thicknesses on opposing faces.

Changes:

- Replaced scalar `SkinThickness` with the fixed six-entry
  `SkinFaceThickness` configuration array ordered U-min, U-max, V-min, V-max,
  W-min, W-max.
- Added bracketed `skin_face_thickness` parsing and validation requiring six
  finite values between 0 and 0.5; nonzero skin remains limited to lattice
  type 0.
- Applied each value to the corresponding four IRIT face-corner boundary
  parameters only when the tile lies on that outer global lattice boundary.
- Kept per-tile passive-skin ownership detection and refinement active only
  when that tile actually receives a configured skin.

Verification:

- Visual C++ 2022 compiled `test.c` and `optimization_config_parser.c` in x64
  C mode with `/W4`; only the existing IRIT nameless-union warnings and the
  existing constant-condition warning were emitted.
- `git diff --check` reported no whitespace errors.
- No complete geometry or solver run was performed.

## 2026-11-19 — Isolate legacy solver and INP augmentation code

Purpose: compact the optimization driver and make the CalculiX backend and
temporary hard-coded ANSYS INP additions independently removable.

Changes:

- Moved the CalculiX runner, output conversion, and process helpers from
  `test.c` into `legacy_fea.c`.
- Moved the current cantilever/winglet INP rewriting and UVW SUPPORT/PRESSURE
  face-tagging code into the same compatibility module.
- Added `legacy_fea.h`; `test.c` now contains one private implementation
  include and retains the existing simulation-dispatch behavior.
- Listed the compatibility files in `test.vcxproj` without compiling
  `legacy_fea.c` separately.

Verification:

- Visual C++ 2022 compiled `test.c` and `optimization_config_parser.c` in x64
  C mode with `/W4`; only the existing IRIT nameless-union warnings and the
  existing constant-condition warning were emitted.
- `git diff --check` reported no whitespace errors.
- No ANSYS or CalculiX runtime analysis was performed.

## 2026-11-13 — Separate passive skin from optimizable lattice ownership

Purpose: keep full-face skin in the structural model while preventing its
elements, volume, and solver results from entering lattice design updates.

Changes:

- Added explicit lattice/passive-skin ownership metadata to synthesized tile
  trivariates before deformation.
- Identified full-face skin trivariates geometrically in the undeformed unit
  tile, then carried tile and subtile identity through the generated geometry.
- Rebuilt an export-order patch-owner table from the final scaled geometry and
  changed FEM binding to consume all patches while binding only lattice patches
  to persistent subtiles.
- Marked passive-skin FEM elements explicitly and excluded them from subtile
  SED, volume, compliance, sensitivity, and thickness updates.
- Added cross-iteration ownership validation so changed patch counts or
  lattice/skin ordering stop the workflow.
- Separated fixed skin volume from evolving lattice volume and subtracted the
  fixed contribution from MMA's total-volume target.

Verification:

- Visual C++ 2022 compiled `test.c` and `optimization_config_parser.c` directly
  in x64 C mode with `/W4`; only existing external-header and CRT warnings were
  emitted.
- `git diff --check` reported no whitespace errors.
- The tracked `test.vcxproj` could not start because its imported
  `..\IRIT_SM\GlobalRules.props` file is absent at this repository location.
- No complete skinned optimization or solver run was performed.

## 2026-11-11 — Align INP FEM schema with pre-mesh IRIT selections

Purpose: represent FEM conditions as ITD-resident geometric definitions rather
than mesh IDs that do not exist until INP export.

Changes:

- Replaced explicit node, element, and element-face arrays in
  `inp_fem_params.h` with named `INP_FEM_REGION` records.
- Regions select the owning or named child object and use the existing
  `IritTrivTVBndryType` masks, including combined selections such as U-min plus
  W-max.
- Added node-set, surface-set, and volume-set region kinds for conversion by
  the INP exporter after meshing.
- Changed every support, load, thermal condition, and result request to refer
  to a named region.

Verification:

- Confirmed the schema uses IRIT's public trivariate-boundary type and contains
  no pre-generated node or element IDs.
- The proposal remains intentionally separate from the current optimizer and
  has not been integrated into IRIT's ITD serializer or INP exporter.

## 2026-11-11 — Define portable INP FEM analysis-attribute schema

Purpose: provide the IRIT ITD-attribute implementation with a complete,
standalone data contract for producing solver-ready ANSYS INP analysis data.

Changes:

- Added `inp_fem_params.h` with the versioned `INP_FEM_PARAMS` root structure.
- Defined structural material, support, load, set, and requested-result records.
- Defined steady-state thermal material, prescribed temperature, heat load,
  convection, radiation, set, and requested-result records.
- Used explicit SI field names and count-plus-array representation so the data
  can be serialized without depending on the current optimizer configuration.

Verification:

- Header structure and include guards were inspected; it is intentionally not
  integrated into or compiled by the current optimizer yet.

## 2026-11-11 — Remove goto-based cleanup paths

Purpose: satisfy the code-review requirement to avoid `goto` while preserving
the callable optimization entry point and all resource cleanup behavior.

Changes:

- Removed all 45 `goto` statements from `test.c` and
  `optimization_config_parser.c`.
- Replaced simple error jumps with direct cleanup and return paths.
- Added shared cleanup helpers for temporary INP rewriting, CalculiX resources,
  and generated IRIT microstructure objects.
- Replaced the SED-update loop jump with an explicit loop-termination flag.
- Kept failures local to the current function; no process-level `exit()` calls
  were introduced.

Verification:

- Source search found no remaining `goto` statements or former cleanup labels.
- `git diff --check -- test.c optimization_config_parser.c` reported no
  whitespace errors.
- Release x64 rebuilt and linked successfully with both `UseNLopt=false` and
  `UseNLopt=true`; both builds emitted only the existing `LNK4098` warning.

## 2026-11-11 — Make NLopt an optional build dependency

Purpose: allow geometry generation and non-MMA optimization algorithms to
build on machines without NLopt installed.

Changes:

- Guarded the NLopt header, MMA declarations, MMA dispatch, and MMA function
  definitions with `HAVE_NLOPT`.
- Added a clear runtime error when `optimization_algorithm = 1` is selected in
  a build that does not include NLopt.
- Added the `UseNLopt` Visual Studio project property. It defaults to `false`;
  setting `/p:UseNLopt=true` defines `HAVE_NLOPT` and adds the existing NLopt
  include path, library path, and `nlopt.lib` dependency.

Verification:

- Release x64 rebuilt and linked successfully with `UseNLopt=false`.
- Release x64 rebuilt and linked successfully with `UseNLopt=true`.
- Both builds emitted only the existing `LNK4098` runtime-library warning.

## 2026-11-11 — Extract text configuration parsing from test.c

Purpose: isolate the temporary text-file input mechanism from the optimization
engine so a future IRIT-script wrapper can provide the same configuration
structure directly.

Changes:

- Added `optimization_config_parser.c/.h` with configuration initialization,
  text-file loading, path resolution, validation, and owned-array cleanup.
- Removed the parser implementation and parser-only helpers from `test.c`.
- Kept `IritOptRun(const OptConfigStruct *)` parser-independent; file-based
  startup now calls `OptimizationConfigLoadFile()` and then passes the
  resulting structure to `IritOptRun()`.
- Added the parser translation unit to the local Visual Studio test project.

Verification:

- Visual C++ 2022 compiled `test.c` and `optimization_config_parser.c`
  together successfully through the Release x64 `ClCompile` target.
- `git diff --check` reported no whitespace errors in the three source/header
  files.

## 2026-11-11 — Increase skinned-tile refinement level

Purpose: preserve the current tested `test.c` setting before synchronizing the
latest source to GitHub.

Changes:

- Increased `OPT_SKIN_REFINE_LEVEL` from 2 to 4.

Verification:

- The current `test.c`, including this setting, compiled successfully with the
  Visual C++ 2022 Release x64 `ClCompile` target during the preceding repair.

## 2026-11-07 — Simplify configuration cleanup and make field growth atomic

Purpose: remove duplicated ownership cleanup and prevent partially resized
parallel scalar-field arrays.

Changes:

- Replaced the duplicated lattice-count-array cleanup loops with one
  `OptFreeConfigArrays()` helper used by caller and workflow configurations.
- Changed `ScalarFieldEnsureCapacity()` to allocate both replacement arrays
  before changing the field, copy existing values only after both allocations
  succeed, and then release the old arrays.

Verification:

- Visual C++ 2022 compiled the `test.c` translation unit successfully through
  the Release x64 `ClCompile` target.
- `git diff --check -- test.c` reported no whitespace errors.

## 2026-11-07 — Consolidate all configuration into one structure

Purpose: prepare the optimization entry point for a future IRIT-script wrapper
that supplies every setting through one C configuration object.

Changes:

- Replaced the nested `OptRunInputStruct` and `OptConfigInputStruct` types with
  one flat `OptConfigStruct` in `opt_config.h`.
- Moved `UseTargetVolume` and `GeometryOnly` into `OptConfigStruct`, removing
  the former global flag and separate `IritOptRun()` mode argument.
- Changed workflow state to own one deep-copied `OptConfigStruct`, including
  independent copies of the dynamic per-body lattice-count arrays.
- Updated parsing, defaults, path resolution, validation, and all workflow
  field access to use the same configuration object.

Verification:

- Visual C++ 2022 compiled the `test.c` translation unit successfully through
  the `ClCompile` MSBuild target in Release x64 configuration.
- `git diff --check -- test.c opt_config.h` reported no whitespace errors.

## 2026-11-07 — Repair skinned-tile degree unification

Purpose: remove linker failures caused by calls from `test.c` to private
`static` helpers in IRIT's executable layer.

Changes:

- Reimplemented the local uniform-degree adapter with the public
  `IritTrivTVsUniformCommonDegree` API.
- Preserved tile and trivariate attributes on the newly allocated geometry.
- Replaced and freed the original tile after successful degree unification.
- Kept the call site behind the user's `if (FALSE)` development toggle, so the
  behavior remains disabled until explicitly enabled.

Verification:

- Source search confirmed that `test.c` no longer references
  `IritMicroTileGetMaxOrder` or `IritMicroTileRaiseUniformDegree`.
- A full Visual Studio build was attempted but could not complete because
  MSBuild's `FileTracker` received an access-denied error in the environment.

## 2026-11-04 — Reduce the tracked repository to active project files

Purpose: keep the synchronized GitHub working tree focused on the active
optimization source, configuration, and durable project memory.

Changes:

- Added `No_Git/` to `.gitignore` for local comparison and archive material.
- Removed old IRIT test bundles, historical source copies, the imported cleanup
  package, and the obsolete HTML repair summary from the tracked tree.
- Retained `AGENTS.md` and `docs/project-history/` because they provide the
  cross-chat instructions and technical history required by the active
  project workflow.

Verification:

- The removal commit was scoped explicitly; active source/configuration files
  and unrelated uncommitted edits were not staged.
- Removed files remain recoverable from Git history and local copies under
  `No_Git/` where available.

## 2026-11-04 — Import ANSYS winglet INP support-face conversion

Purpose: retain the newer ANSYS-compatible INP generation from `test1.c`
without restoring its cancelled passive-skin optimization mapping.

Changes:

- Added compile-time selection of the supported macro body and its parametric
  V-min or V-max boundary.
- Exported `SUPPORT` as an element-face surface and converted its C3D8 faces
  through the persistent FEM connectivity into a unique `SUPPORT_NODES` set.
- Applied the ANSYS `*BOUNDARY` card to `SUPPORT_NODES` while preserving the
  `PRESSURE` element surface used by `*DSLOAD`.
- Kept the strict `test.c` element-to-subtile binder. The unverified
  `SET_n`-range inference and passive-skin branch from `test1.c` were not
  imported.

Verification:

- Source search confirmed that `SUPPORT_NODES` and the selectable support-side
  path are present in `test.c`.
- Source search confirmed that `ReadGeneratedTileElementRanges`, the
  `Skin-aware topology mapping` diagnostics, and the passive-skin branch remain
  absent from `test.c`.
- `git diff --check -- test.c` reported no whitespace errors after cleanup.
- Compilation was not run because `cl.exe` was not available on the active
  command-runner PATH.

## 2026-11-02 — Remove unsuccessful skin-element exclusion attempt

Purpose: return the optimizer's FEM ownership mapping to a clean baseline
before redesigning how passive skin elements are distinguished from lattice
elements.

Changes:

- Removed the skin-aware `SET_n` range parser from `test.c`.
- Removed the branch that assumed each generated tile set stored all lattice
  elements first and all skin elements afterward.
- Restored strict one-to-one FEM binding: the element count must equal
  `tile count * subtile count * mesh sample` before elements are assigned to
  lattice design variables.
- Preserved skin geometry generation, INP export, material assignment, and
  solver participation. No replacement skin-exclusion method was introduced.

Behavioral consequence:

- A skinned model with additional FEM elements now stops with the existing
  mesh/order mismatch instead of silently classifying elements by an
  unverified export-order assumption.

Verification:

- Confirmed by source search that the `ReadGeneratedTileElementRanges` helper,
  skin-aware mapping messages, passive-skin branch, and its cleanup label are
  absent from `test.c`.
- `git diff --check` reached the working tree and reported only two existing
  trailing-whitespace lines in unrelated portions of the broader uncommitted
  `test.c` changes; this rollback introduced no reported whitespace error.
- Compilation was not run because `cl.exe` was not available on the active
  command-runner PATH.

## 2026-10-28 — Configurable microstructure FFD mode

Purpose: allow the run configuration to select the existing approximate/global
FFD microstructure path without recompiling `test.c`.

Changes:

- Added `use_microstructure_ffd = true|false` to `opt_config.txt` and
  `OptRunInputStruct`.
- `GenerateMicroStructures()` now reads the setting instead of using a local
  hard-coded `UseMicroStructFFD` constant.
- Defaulted the setting to `true`, preserving the currently selected behavior.
- Kept `UseFFDTileAggregation` internal and unchanged.

Verification:

- Visual C++ 2022 compiled `test.c` successfully with `/W4`; only the existing
  nameless-union warnings from IRIT's `mvar_lib.h` were emitted.

## 2026-10-28 — Unified-lattice multi-body IRIT generation

Purpose: support macro-shape files containing multiple trivariates without
making the optimization lattice, design update, or neighbour model body-aware.

Changes:

- Load every macro-shape trivariate in ITD order and require one configured
  U/V/W count value per trivariate.
- Validate that counts differ on at most one stack axis; infer that axis when
  possible and accept `body_stack_axis = u|v|w` for explicit or ambiguous
  equal-count layouts.
- Resolve the count lists into one unified logical U/V/W lattice. Existing
  tile/subtile allocation, design updates, CSV data, and neighbour-group
  construction continue to operate on that single lattice.
- Call the IRIT tiler separately for each trivariate. The callback translates
  body-local tile coordinates through a temporary grid origin and reads the
  corresponding thickness from the unified list.
- Combine all generated body objects before the single ITD/INP export.
- Bind the exported FEM elements in per-body generation order back into their
  canonical global tiles, preserving the persistent element-ID mapping.
- Kept the manual four-element skin-boundary assignment that replaced the
  ineffective `memcpy` during interactive validation.

Verification:

- Visual C++ 2022 compiled `test.c` successfully with `/W4`, `__WINNT__`, and
  the configured IRIT/NLopt include paths. Only existing nameless-union
  warnings from `mvar_lib.h` were emitted.
- `git diff --check` reported no whitespace errors.
- Synthetic two-body U-, V-, and W-stack layouts produced complete unique
  global-index coverage (84/84, 72/72, and 54/54 tiles respectively).
- No complete multi-body geometry, solver, or optimization run was performed.

## 2026-10-27 — Import persistent-topology cleanup from external ChatGPT work

Purpose: replace the tracked implementation with the newer cleanup package
prepared on another machine while retaining its source bundle and recording
the behavioral tradeoffs in the base repository.

Changes:

- Replaced `test.c`, `opt_config.h`, and `opt_config.txt` with the versions from
  `persistent_topology_cleanup/`.
- Introduced explicit FEM and lattice model containers, permanent per-subtile
  element-ID ownership, and persistent neighbour groups built once per run.
- Changed INP processing so topology is parsed and bound after the first real
  geometry export and is not reread on later iterations.
- Rejected `remove_thin_tiles=true`, because removing geometry would invalidate
  the fixed finite-element topology.
- Retained the supplied cleanup package as import provenance.
- Intentionally replaced the later multi-body stack-axis implementation: the
  imported version parses multiple U/V/W values but executes only the first
  count set. Cross-body neighbour matching is therefore no longer active.

Verification:

- Pending compilation and Git whitespace checks in this session.

## 2026-10-24 — Selectable U/V/W multi-body stack axis

Purpose: allow the user to join continuous bodies along any one logical axis,
while rejecting layouts that vary on more than the selected axis.

Changes:

- Added `body_stack_axis = u|v|w` to the public run configuration; `-1`
  remains available programmatically for unambiguous inference.
- Replaced the W-only body origin with a three-component logical grid origin.
- Required counts on both non-stack axes to be identical across all bodies;
  differences outside the selected axis are reported as configuration errors.
- Changed CSV writing, ASAF updating, IRIT thickness lookup, geometry tagging,
  and tile ownership naming to use canonical global flat-grid indices.
- Kept `NeighbourMatchingB_V2()` body-independent over the global grid.

Verification:

- Visual C++ 2022 compilation succeeded with only existing external-header
  warnings.
- Synthetic U-, V-, and W-stacked two-body layouts each produced complete,
  unique global index coverage; a non-selected-axis difference was detected.
- `git diff --check` reported no whitespace errors.
- No complete multi-body optimization run was performed.

## 2026-10-24 — Global-W multi-body neighbour matching

Purpose: treat continuous macro bodies as consecutive W ranges of one logical
3D lattice so thickness matching uses the same flattened structure everywhere.

Changes:

- Added global U/V/W lattice counts to the workflow state.
- Required every continuous body to use identical U and V tile counts; W is
  allowed to differ and global W is their sum.
- Recorded each body's cumulative logical W origin and verified that its
  existing flat `TileOffset` equals the corresponding global-grid offset.
- Replaced body-local `NeighbourMatchingB()` with
  `NeighbourMatchingB_V2()`, which traverses and sorts one flattened global
  `(U,V,W)` grid and therefore averages members across consecutive body W
  interfaces.

Verification:

- Visual C++ 2022 compilation succeeded. Only existing IRIT/Windows header
  warnings were emitted.
- A synthetic two-body layout (`U=2`, `V=1`, body W counts `1,2`) verified the
  cumulative offsets, six-tile global flattening, and shared logical coordinate
  of the first body's W+ and second body's W- interface members.
- `git diff --check` reported no whitespace errors.
- No complete multi-body optimization run was performed.

## 2026-10-24 — Persistent finite-element topology

Purpose: retain the optimization model's node, element, and element-to-subtile
topology across iterations while allowing geometry coordinates, solver fields,
and thickness design variables to change.

Changes:

- Extended `OptElementStruct` with the eight persistent C3D8 node IDs.
- Changed repeated INP parsing to update node coordinates in place and verify
  that node IDs, element IDs, element connectivity, and counts remain stable.
- Removed per-iteration destruction of the node and element arrays.
- Bound element pointers to subtiles once and preserved those associations
  while clearing only solver-derived tile/subtile values.
- Preserved the first exported mesh-ownership sequence and verified every later
  geometry generation against it.
- Created Git baseline commit `e94f17c` before the refactor so the change has a
  reviewable before/after history.

Verification:

- Compiled `test.c` successfully with Visual C++ 2022 using the IRIT Windows
  defines and local NLopt headers. Only existing IRIT/Windows header warnings
  were emitted.
- Scanned `C:\IRIT\ASAF\RUN\TEMP_SET\optimized_geo.inp`: 340,948 sequential
  nodes and 229,376 sequential C3D8 elements were found; every element row had
  one element ID and eight node IDs.
- A complete multi-iteration optimization run was not performed.

## 2026-10-24 — Local Git history initialized

Purpose: provide exact, recoverable, line-by-line history without depending on
Visual Studio integration or a GitHub account.

Changes:

- Initialized a standalone Git repository at `C:\irit\irit\test`.
- Added `.gitignore` rules for compiler, Visual Studio, CalculiX, ANSYS, and
  temporary generated files.
- Kept source files, reference examples, historical comparison copies,
  configuration, and project documentation eligible for tracking.
- Used repository-local author identity `Asaf Tzur <asaf.tzur@local>` for the
  initial offline snapshot; this placeholder should be changed before pushing
  to a hosted service if a different public commit identity is desired.

Verification:

- Git repository root and tracked-file status checked from the command line.
- No GitHub remote was created; the repository remains only on this computer.

## 2026-10-24 — Durable project documentation established

Purpose: preserve technical context, change history, design decisions, and
thesis-relevant evidence on the local computer for use in future work.

Changes:

- Added root `AGENTS.md` with mandatory documentation and recording rules.
- Added the `docs/project-history` documentation set.
- Clarified the meaning of mesh ownership and documented that it was existing
  behavior, not a newly invented system.
- Documented the current absence of cross-body continuity enforcement.
- Corrected `test_c_repairs_2026-10-23.html` to describe the October 23
  multi-body change as consolidation/refactoring.

Verification:

- Compared the current `test.c` with timestamped copies under `t1`.
- Inspected body loading, tile offsets, geometry collection, mesh ownership,
  solver-result mapping, and neighbour matching in the current source.

## 2026-10-23 — Configuration and workflow refactor

Status: reconstructed from `t1/test - Copy.c`, the current files, and local
timestamps; there was no Git history proving the exact edit sequence.

Changes:

- Moved public configuration structures into `opt_config.h`.
- Added the callable `IritOptRun()` entry point.
- Added default-path resolution from `root_folder` while retaining selected
  explicit path overrides.
- Added configuration copying and cleanup for per-body count arrays.
- Added validation for the macro-shape `.itd` filename and skin thickness.
- Added workflow finish-reason recording and distinguished iteration failure
  from ordinary continuation.
- Consolidated the existing multi-body and mesh-ownership implementation into
  `test.c`; this was primarily relocation/refactoring, not a new ownership
  concept.
- Replaced generic auxiliary comments with more precise descriptions of the
  associated code.

Verification evidence:

- Current `test.c` modification time: 2026-10-23 23:54:46 local time.
- Comparison against `t1/test - Copy.c` showed 735 insertions and 210 deletions.
- No full runtime multi-body continuity test is recorded.

## 2026-10-21 — Skin-boundary repair

Purpose: apply a configurable exterior skin without out-of-bounds boundary
array access, unintended internal sheets, or the known approximate-FFD failure.

Problem observed:

- An early attempt wrote `BPrm->Bndry[4]`, although the boundary array has
  exactly four entries indexed 0 through 3. IRIT creates a face skin only when
  all four corner thicknesses are positive.
- Setting all four values to `0.05` while using approximate/global FFD mapping
  produced many negative-Jacobian trivariates on the curved Winglet map and
  stopped before processing the second body.

Repair recorded at the time:

- `PreProcessTile1FaceParam` accepted
  `const CagdRType SkinThickness[4]` and copied exactly four values into the
  boundary structure.
- Lattice type 0 used four-value uniform-skin and no-skin arrays.
- Skin was assigned only to exterior V-min and V-max faces; interior V faces
  and all U/W faces used zero thickness to avoid internal solid sheets.
- Exact local deformation was selected because the approximate/global FFD
  path inverted skin trivariates on the Winglet deformation map.

Verification recorded at the time:

- The old negative-Jacobian failure was reproduced.
- Compilation of the repaired source was reported successful.
- A freshly rebuilt executable was still required for runtime verification;
  no completed runtime validation was recorded.

Later evolution: the skin thickness and FFD choice subsequently became
configuration-driven, and the implementation changed from the originally
recorded `memcpy` form. The durable invariant remains that there must be no
`Bndry[4]` access and every face boundary uses exactly four corner values.

