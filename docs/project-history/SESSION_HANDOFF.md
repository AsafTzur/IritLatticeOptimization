# Session Handoff

## 2026-12-23 — Extend an archived MMA run

Added archive replay to the MMA workflow. The example in the
[ANSYS checklist](../IRIT_MMA_ANSYS_TODO.md#continue-a-completed-mma-run)
extends `20261222_223611` from 50 to at most 100 structural solves.
Use the original 2 × 10 × 40 launch settings. The actual geometry header
and all required solver files were checked. Source changes and verification
are recorded in the [changelog](CHANGELOG.md#2026-12-23--continue-a-budget-limited-fixed-force-mma-run).
The Release config at `C:\irit\irit\windowsVC2022\ntbin64\opt_config.txt`
now selects this archive and budget. Rebuild Release x64 before using it.

## 2026-12-22 — Allow user-selected MMA solve budgets

Removed the parser ceiling identified below. The solve loop already uses
the configured budget. Reviewed the validation and loop in source. The
user requested no build during run `20261222_223611`. A rebuild is still
needed to use a budget above 50. See the
[changelog](CHANGELOG.md#2026-12-22--allow-larger-fixed-force-mma-solve-budgets).

Monitored the existing executable through process exit on December 23.
Its archive recorded `MMA solve budget reached` at solve 50, with 26
accepted designs including the baseline. Reported completion in chat.
Email delivery needs a configured outbound sender.

## 2026-12-22 — Publish the MMA junction fix and Beam1 benchmark

Pushed the December 19 `test.c` fix in `9735044` on `feature/mma-ansys`.
The [junction decision](DECISIONS.md#d-026--use-zero-center-shape-on-fixed-force-mma-cross-tiles)
limits the zero-center override to fixed-force MMA. Recorded the completed
user run and archived its three small result tables with the
[thesis benchmark](THESIS_NOTES.md#beam1-fixed-force-mma-compliance-minimization-december-1920-2026).
`Import-Csv` on the MMA history found 25 accepted proposals and 12 passed
gradient pairs. `Get-FileHash` verified each copied table against the
original. This publication used the existing results.

The user plans a finer lattice and a larger solve budget. The current
configuration validator in `optimization_config_parser.c` rejects
fixed-force algorithm 1 when `max_iterations > 50` before launching ANSYS.
Failure email was discussed. No mail sender or run monitor was configured.

## 2026-12-19 Assess an SED warm start for a replacement MMA workflow

The user asked for a code proposal and whether three solved SED designs can
provide the initial sensitivity matrix. A read-only `py -3 -` audit compared
the first three archived thickness vectors in two runs. In
`20261212_204243` both SED updates changed all 1,440 arm entries. The two
design differences from the baseline were independent, so the three solved
designs provide at most two directional secants for global compliance or
volume. They leave the individual sensitivities underdetermined. In
`20261219_215626` the two differences were collinear and affected the two
arms of one shared variable. The central compliance slope was -1.194 J per
thickness unit, while the one-sided slopes were -40.65 and +38.26. This
shows why a centered value alone can hide the geometry transition.

The proposal keeps SED as a source of a mass-feasible starting design.
First use a consistent cross-junction construction over the perturbation
range and validate a small number of grouped thickness variables with
central differences from full solves. Log baseline and perturbed results,
both one-sided slopes, and the centered slopes. Give only the resulting
responses, gradients, bounds, and optimizer state to the MMA update.
Recompute gradients as the accepted design changes. The full-resolution
path can later use a validated sensitivity provider in the same interface.
No production source changed and no new solver run was launched.

## 2026-12-19 Verify why Workbench MMA run 20261219_215626 stopped

The complete archive contains all three solves. The first central-difference
pair, for variable 188, failed the compliance gradient check before the first
MMA proposal. From `MMAHistory.csv` the local slope was -0.8541172 and the
ANSYS slope was -1.1939377 J per thickness unit. The relative difference
was 28.46%. Archived force work and twice the element strain energy agreed
for all three solves with the same 32 loads totaling 1,000 N.

An inline `py -3 -` audit built and ran a production-code replay under
`.build/mma-probe-215626-efpb7rpg`. It imported the saved baseline, passed
the C3D8 element comparison and reproduced the local slope. The local
volume slope of 3.29905e-6 m³ per thickness unit agreed with the full-solve
3.30007e-6. Increasing the relative probe from 0.0001 to 0.001 switched the
two affected cross tiles from the approximately equal-radius to different-
radius junction rule and reduced their combined volume by about 16.6%.
Matching the full-solve step (0.005) still gave a frozen-displacement slope
of -0.8567827. The replay used existing solver files and launched no ANSYS.
See the [experimental record](THESIS_NOTES.md#current-cross-tile-geometry).

The desired replacement boundary keeps geometry, ANSYS execution, and
result import outside the MMA update. The update requires the current
thickness vector, objective and constraint values and derivatives, bounds,
and its iteration state. FFD, SOLID185/B-bar, and invariant loads are
assumptions of the current sensitivity implementation. A design-dependent
load requires its contribution to the compliance derivative or external
differencing of the full analysis. No production source changed.

## 2026-12-19 Audit the MMA replacement boundary

The user asked which MMA-related lines are in the shared geometry,
optimization, and ANSYS blocks so they can replace MMA. Compared
`feature/mma-ansys` at `60f0579` with `be65e45` using `git diff`,
`git show`, `git log -S`, and `git blame`. This was a source audit.

- `b0a2565` added the fixed-force MMA workflow in `ansys_mma.c`, its
  geometry probes in `ansys_mma_mesh.c`, and its local C3D8 evaluator in
  `ansys_hex8.c`. These use private C includes and share
  `OptWorkflowStateStruct` with `test.c`.
- The shared geometry block skips CAD volume integration for fixed-force
  algorithm 1. MMA integrates exported element volumes instead. The
  `PreProcessTile` callback also has a generic quiet flag used by MMA
  probes. The historical zero-center-shape override was removed in
  `60f0579`.
- The main workflow dispatches fixed-force algorithm 1 before its ordinary
  iteration loop. The latter still calls the older `DesignUpdateMMA`,
  which predates the fixed-force branch. Replacing both algorithms requires
  addressing both entries. The objective settings and fixed-force
  algorithm-1 geometry and solve-budget checks also live in config code.
- The Workbench launch function predates both fixed-force setup commits.
  `RunSimulation` and INP augmentation support fixed loads, mesh
  correspondence, and result freshness. Fixed-force SED algorithms 0 and 3
  also use that infrastructure and the shared result reader and summary.
  The preparatory commits consolidated older result readers into the same
  module, so wholesale reversion would also affect the legacy solver path.

For a replaceable optimizer, keep algorithm dispatch at the workflow
boundary, pass the CAD volume request to the geometry block explicitly,
and keep load setup, solver execution, and result import shared. No C code
was changed and no build or ANSYS solve ran during this audit.

## 2026-12-19 Prepare the MMA branch changes for publication

The user requested documentation, a commit, and a push to
`feature/mma-ansys`. The worktree contains the MMA objective and result
import updates, the SED diagnostics, the standalone MAPDL benchmark adapter,
and the NLopt targets. The Visual Studio project import and the Workbench
project settings live outside this Git checkout. See the
[changelog](CHANGELOG.md#2026-12-19--record-the-current-fixed-force-geometry-and-mma-launch).

The current `test.c` leaves the type-0 center shape at 0.4. The previous
250 g calibration used zero center shape, so it is kept as a historical
example. Run `20261219_215626` archives a 238.082 g baseline at initial
thickness 0.1. Its completed first gradient pair failed before any thickness
update was accepted. See the diagnostic above. The Release rebuild
and geometry-only tests for both objectives passed with FFD enabled.

## 2026-12-19 Diagnose the Debug and Release MMA launch difference

The user asked why algorithm 1 works in Debug and fails in Release. Visual
Studio Debug x64 starts in `C:/irit/Asaf/RUN/TEMP_SET`, where `opt_config.txt`
sets `use_microstructure_ffd = true`. The Release shortcut starts in
`C:/irit/irit/windowsVC2022/ntbin64` with no config argument. Its local
`opt_config.txt` sets FFD to false. Fixed-force ANSYS MMA validates FFD at
config load, before generating geometry or calling ANSYS.

Ran both installed x64 executables with `--geometry-only` on scratch copies
of both configs, changing only their root paths. Both exited 1 with the
type-0 FFD validation error on the Release-folder config and exited 0 with
an exported INP on the TEMP_SET config. Both executable files contain
`nlopt_optimize`. The Release can use the same settings as Debug by passing
the full TEMP_SET config path. Neither config nor the shortcut was edited,
and the comparison started no ANSYS solve.

## 2026-12-14 Replace rounded Workbench displacement exports in MMA

Runs `20261214_213836` and `20261214_213943` still wrote the same
five-digit displacement values after the preference change. The
per-element check stopped before the first probe again.

The active `C:/irit/Asaf/RUN/ANSYS_SET/WB2.wbpj` now has a Solution
Commands object named `IRIT high-precision displacement export`. Native
MAPDL writes `TEMP_SET/Displacements.csv` after each solve using the
project's N-mm units converted to metres and explicit numerical formatting.
The C importer already prefers the fresh combined CSV. No changes were
made to the C gradient method, objective, or optimization config.

On a copied Workbench project, Execute Post Commands read the original
saved result and exported the same bytes as a direct MAPDL post run.
The input deck generated by Workbench places the export after `SOLVE`.
Ran that deck in isolation for one fresh baseline. It completed with
zero solver errors and produced a fresh CSV. A direct C replay passed the
element check and computed all 898 local gradients. Also ran the Workbench
batch baseline on a separate project copy with exports redirected and the
user's display precision at five digits. It produced all four input
files. The C replay accepted the baseline, reported a maximum checked
element energy error of 0.004935%, and computed all 898 local gradients.
Backups, logs, and input decks are under
[the native displacement check](../../.build/workbench-native-displacement).
The full-solve gradient probes and an MMA thickness update were outside
this repair verification.

## 2026-12-14 Repair Workbench result export precision for MMA

Run `C:/irit/Asaf/RUN/20261214_212722` used the repaired B-bar Workbench
settings and accepted its baseline. The five-digit result files failed
the C element check before the first full-solve gradient probe. The
normalized energy error was 0.5921% and the largest checked element error
was 95.65%, above the 10% limit.

Changed Workbench Appearance's Number of Significant Digits from 5 to 10
in the local ANSYS 2025 R1 user preferences. A separate model copy
re-exported the saved solution with the existing Mechanical exporter, and
the production C replay imported those directional files, passed the
element check, and computed all 898 local gradients. The maximum checked
element error dropped to 0.362%. No optimization or structural solve
ran. The next Workbench run still needs the full-solve gradient checks.
The preference backup, re-export, and native replay are in
[the precision diagnostic folder](../../.build/workbench-precision-212722).

## 2026-12-14 Diagnose the Workbench failure before the baseline solve

Run `C:/irit/Asaf/RUN/20261214_211819` stopped on its first structural
attempt. It archived no solved designs or gradient probes. The matching
Workbench log records a license connection reset, a shared-license error,
and failure to attach the geometry during the model update. It also
reports that `SolveProcessSettings.MinimumNumberOfCores` is unsupported.
Removed that one optional line from the active `RunWB.wbjn` and retained
the existing maximum-core setting.

Using Workbench batch mode, a project copy reread the external model and
completed the Model update with the corrected pre-solve journal. It
exported a SOLID185 input file with Element Control still Manual and no
`ETCON,SET`. No structural solve was started. The logs, original journal,
and input export are under
[the diagnostic folder](../../.build/workbench-baseline-211819).
The next full baseline solve and gradient checks remain unverified.

The fixed-force MMA method uses local thickness perturbations with the
solved displacement field held fixed. It validates six representative
gradients with two full ANSYS solves per variable. The archived full
Beam1 benchmark has 898 independent thickness variables.

## 2026-12-14 Repair the Workbench Beam1 element formulation

Saved the active project `C:/irit/Asaf/RUN/ANSYS_SET/WB2.wbpj` with
Mechanical Geometry Element Control set to Manual and the imported solid
body's Brick Integration Scheme set to Full. Used a one-time Workbench
maintenance journal, first on a project copy and then on the live project.
Both batch edits exited 0, saved the Mechanical database, and used
`WriteInputFile` to verify the settings without a solve. The runtime
journal and C source remain as before this project edit.

The new deck defines SOLID185 and leaves `KEYOPT(2)` at the default B-bar
value of 0. The input diff shows that the only solver-command change was
removing `ETCON,SET`, which previously switched the element to simplified
enhanced strain. No new solver output or optimization run was created.
The next Workbench run still needs to pass MMA's baseline and gradient
checks. The backup and verification deck are under
[the repair folder](../../.build/workbench-bbar-20261214_211355).

## 2026-12-14 Diagnose the one-solve Workbench MMA run

Run `C:/irit/Asaf/RUN/20261214_210630` solved and imported the Beam1 baseline
(5.879304 J, 164.393057 g). Its summary reports baseline element or gradient
validation failure. `MMAHistory.csv` has one baseline row and no probes.
The matching Workbench `solve.out` shows `ETCON,SET` resetting SOLID185
type 1 to `KEYOPT(2)=3`. The MMA C element evaluator uses B-bar formulation
(`KEYOPT(2)=0`).

Built `.build/workbench-mma-baseline/run-build.cmd` and replayed the
existing Workbench result bundle through `RestoreMmaDesign` and
`CheckMmaElementModel`. The normalized energy error was 6.693%, above
the 1% limit. Saturday's archived `KEYOPT(2)=0` MAPDL baseline passed the
same check. The first local gradient needs the baseline displacement
field and perturbed geometry. No earlier solved design is required.
No new ANSYS solve ran. The Workbench setting repair is recorded above.

## 2026-12-14 Native NLopt build from Visual Studio

The user wants to run their existing `test.c` with NLopt and the existing
ANSYS Workbench setup. The active `../windowsVC2022/test/test.vcxproj` now
imports `test-nlopt.targets`. Removed the optional Python MAPDL dispatch
from the C workflow. The earlier MAPDL results remain historical evidence.
See the [changelog](CHANGELOG.md#2026-12-14--link-nlopt-in-the-visual-studio-test-project).

Ran MSBuild `/t:Build /m:4 /p:Platform=x64` with Debug and Release on the
active project. Both builds succeeded and `dumpbin /imports` confirmed
direct NLopt calls in `windowsVC2022/ntbin64/testD64.exe` and `test64.exe`.
The deployed DLL matched NLopt 2.11.0. Both binaries exported their
geometry-only Beam1 smoke case under `.build/vs-nlopt-geometry-20261214_210355`.
The `.build/mass250-check/build-release.cmd` wrapper also rebuilt the
standalone Release executable. The active config already selects MMA with
default compliance minimization. No optimization was launched at the
user's request. Live Workbench MMA remains unverified end to end.

## 2026-12-14 Clarify the desired MMA objective

The user clarified that the goal is to increase stiffness at nearly constant
mass. The objective is `mma_objective = minimize_compliance`. The current
`C:/irit/Asaf/RUN/TEMP_SET/opt_config.txt` selects fixed-force ANSYS
algorithm 1 through Workbench and defaults to minimization. At the time of
that check, only the separate `.build/mma-release/test64.exe` imported
`nlopt.dll`. The Visual Studio repair is described above.

The user cancelled an isolated MAPDL minimization rerun. Its optimizer and
child processes were stopped during baseline finite-difference probes.
It produced no accepted MMA updates. The active config and source were
only inspected. The current Workbench MMA run remains unverified.

## 2026-12-14 Audit of the Saturday cantilever MMA run

The user asked whether Saturday's request for higher compliance at nearly
constant mass had run. The Codex turn ended without a final reply. The
separate Beam1 run completed at 00:26:58 local time on 2026-12-13.
The Saturday source changes are uncommitted. See the
[changelog](CHANGELOG.md#2026-12-13--run-fixed-mass-compliance-maximization-with-ansys-mapdl)
and [D-025](DECISIONS.md#d-025--select-the-fixed-force-mma-objective-in-the-configuration).

The session used `py -3.14 .build/mma-cantilever/run.py` and the rebuilt
`.build/mma-release/test64.exe` with NLopt 2.11.0. It ran in an isolated
folder with its own settings. Read `optimizer.log`, `Summary.csv`,
`MMAHistory.csv`, and `MMABest.csv` in the
[experiment folder](../../.build/mma-cantilever/beam-z5gtu0tf).
The log reports 50 MAPDL solves, 12 passed gradient checks, and 26 accepted
designs. The restored INP matched the archived Run_50 by SHA-256.
Compliance rose from 5.62975 J to 56.46533 J while mass changed from
164.39306 g to 164.38386 g.
The 50-solve cap ended the run. The audit launched no new solve. The
linearity and Workbench limitations are in the
[benchmark record](THESIS_NOTES.md#fixed-mass-mma-compliance-maximization).

## 2026-12-12 Restore maximum deformation in the run summary

The user reported missing maximum deformation. The Workbench parameter
reported zero despite nonzero displacement vectors. `ansys_results.c` now
reports the maximum magnitude of those vectors in the existing
`Summary.csv` column `MaxDeflectionMm`. The legacy summary call still reads
its two reported values. See [D-023](DECISIONS.md#d-023--normalize-mechanical-directional-deformation-on-import).

Rebuilt the Release x64 binary at `.build/mma-release/test64.exe` and ran
`py -3.14 .build/deformation-check/check.py` using the rebuilt replay harness.
The baseline returned 5.88025939776 mm through both displacement input formats,
including the case where the Workbench deformation field was blank before
mass. Mass and compliance matched the archive. Corrected copies for runs
`20261212_204243` (11 rows) and `20261212_205419` (7 rows) are under
`.build/deformation-check`. The original archive files were not edited.
No new Workbench solve was needed for this reporting fix.

## 2026-12-12 Algorithm 3 on the lighter Beam1 cantilever

The user wants to retain algorithm 3 and obtain a lighter, more compliant beam.
The matching archive is `C:/irit/Asaf/RUN/20261212_204243/Summary.csv`.
It went from 164.39 g and 5.87930 J to 435.92 g and 0.59331 J with an effective
target of 2,200 Pa. The later run `20261212_205419` used a target of 22 Pa and
reached 1,732.01 g before the iteration-8 solve failed. The fixed-force
importer uses strain energy and volume, so the header-only `SED.txt` had no
bearing on the update. See [D-024](DECISIONS.md#d-024--keep-algorithm-3-sed-in-pa-for-fixed-force-ansys).

Changed just `sed_value = 120000` in the live TEMP_SET config. The 1.1 safety
factor gives a 132,000 Pa target. The pre-edit config is at
`.build/sed-repair/live-opt-config.before.txt`. `test.c` archives the actual
arm SED and matched next thickness in `Run_N/SubtileSED.csv`, and `opt_config.txt`
documents the units and update direction. The SED ratio runs toward a target
energy density without a final mass or compliance constraint.

Ran `.build/mass250-check/build-release.cmd` (Release x64 linked), then the
`.build/sed-repair` replay on the archived Workbench baseline. The production
update generated the report and a next mesh with an integrated mass of
107.29 g. Ran `solve.py` against the archived and generated INPs in separate
MAPDL work directories. Both runs reported zero solver errors and compliance
increased from 5.62975 to 8.80978 J in the batch model. The full Workbench
optimization with this target remains unverified. The rebuilt application is
`.build/mma-release/test64.exe`.

## 2026-12-10 User target: 250 grams

Latest observed run `C:/irit/Asaf/RUN/20261210_231608` used algorithm 3,
not MMA. Mass rose from 164.39 g to 634.96 g and ended at 614.97 g;
iteration 8 failed simulation execution. The user now requests 250 g.
Prepared `docs/ansys-cantilever-250g.opt_config.txt` for algorithm 1 using
the current 2 x 5 x 24 grid, calibrated seed thickness 0.125572768378,
minimum 0.04, 80 solves and tolerance 0.0005. Expected accepted mass band
is 248.75-250 g under the existing baseline-volume constraint. Geometry
calibration measured 250.000002 g. See `docs/ansys-250g-tuning.md`.

Fixed MMA restoration to use the same Mechanical text element files as the
importer. A production-code restoration harness passed on the real Run_1
archive in an isolated work directory, including mass/energy checks. No new
ANSYS solve was launched. The live TEMP_SET config is unchanged: the user
must explicitly load the new config and use a rebuilt NLopt-enabled binary.
Full MMA qualification remains unverified; the current DesignParameters
maximum-deformation export reports zero and is unsuitable for judging
flexibility. The nodal displacement vectors still provide compliance.

## 2026-12-10 Element import failure during debug

The user's current failure was `ReadAnsysElementResults` returning false.
The current Mechanical `Volume.txt` uses ANSI byte B3 for superscript 3;
the source expected UTF-8 C2 B3. `ansys_results.c` accepts both via explicit
byte escapes and retains strict units and element-ID validation. The earlier
design-summary repair maps mass/deformation from Workbench description labels
(the current CSV has mass in P1, deformation in P2).

Built `.build/element-check/run-build.cmd`; the production reader imported all
45,360 current elements successfully. `py -3 .build/element-check/check.py`
passed real ANSI data, equivalent UTF-8 data and rejection of wrong units.
See the latest [changelog entry](CHANGELOG.md). The user must rebuild their
debug executable; a full optimization run and downstream checks remain unverified.

## 2026-12-05 Directional deformation input for ANSYS MMA

The user requested support for the three Mechanical displacement exports.
The files in `C:/irit/Asaf/RUN/TEMP_SET` all have the tab-separated
`Node Number` and `Directional Deformation (mm)` headers and 223,584
node rows each. `ansys_results.c` joins them by INP node ID, converts to
metres before force work and element evaluation, and publishes the
normalized CSV for archiving and MMA restoration. See
[D-023](DECISIONS.md#d-023--normalize-mechanical-directional-deformation-on-import).

Built with `build-ansys-mma.cmd` and the local NLopt 2.11.0 install.
Ran `py -3 .build/displacement-check/check.py` with a harness built
against `test.c` and its private result module. It passed the real data
conversion, synthetic validation cases, and the import of an archived
CSV without the text inputs. The converted real sample is under
`.build/displacement-check/results-fde9p9xz/real/Displacements.csv`.
The live Workbench solve was outside this verification. The inspected
run directory still lacks the element energy and volume CSVs. Its
`DesignParameters.csv` comments identify P1 as mass in kg and P2
as maximum deformation in m, which differs from the fixed-force contract.

## 2026-12-05 MMA branch checkout and local build

The user asked to pull `feature/mma-ansys` at `b0a256` and get its new
source and dependencies. Fetched from `origin` and switched this checkout
to the tracking branch at `b0a2565`. `git diff --exit-code b0a256 -- test.c
ansys_hex8.c ansys_mma.c ansys_mma_mesh.c ansys_results.c build-ansys-mma.cmd`
returned 0. The previous branch's local Winglet source, configuration,
history edits, and untracked `SegmentedTiling.c` are in the named Git stash
`7fe561d94cf4eeb02586be1544c7ee27e8a81402`. Switch back to
`feature/passive-skin-element-ownership` before applying that stash.

Cloned the upstream NLopt `v2.11.0` tag and used CMake with the Visual Studio
2022 x64 generator to build and install the Release DLL, header, and import
library under `.build/dependencies/nlopt-2.11.0`. Ran `build-ansys-mma.cmd`
after `vcvars64.bat` with `IRIT_MMA_NLOPT_DIR` pointing to that install.
It linked `.build/mma-release/test64.exe` and copied `nlopt.dll` alongside it.
The two DLL copies have the same SHA-256. The build emitted C4201, C4100,
C4101, and LNK4098 warnings.

Ran `.build/mma-release/test64.exe --geometry-only` with the cantilever
sample configuration and the local `Beam1.itd` staged in
`.build/mma-sync-smoke-20261205-203844`. It exited 0 after generating all
200 tiles and a 6,565,324-byte `TEMP_SET/optimized_geo.inp`. Workbench 2025 R1
is installed. The inspected `ANSYS_SET/RunWB.wbjn` and recovered callback
export `DesignParameters.csv` and legacy text results. The live MMA run
still needs a Workbench project and journal that produce the
[four required CSVs](../IRIT_MMA_ANSYS_TODO.md#fixed-force-ansys-result-contract).
No Workbench solve was launched.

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
