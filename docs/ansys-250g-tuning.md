# Beam1: 250 g MMA setup

The `ansys-cantilever-250g.opt_config.txt` example records the December 10
calibration for the zero-center-shape geometry. Recalibrate
`initial_thickness` on the current type-0 geometry before targeting 250 g.
The example references the `C:\IRIT\ASAF\RUN` Workbench project and work
directory. Build with NLopt enabled before using algorithm 1.

The inspected run `20261210_231608` used algorithm 3 (`DesignUpdateAsaf`),
not MMA. Its SED target was 900 * 1.1 = 990 Pa, and its multiplicative
thickness updates allowed +/-30% each iteration. That rule has no mass
constraint. Mass increased from 164.39 g to 634.96 g and then 614.97 g;
compliance decreased from 5.8793 J to 0.37574 J. This particular history
shows growth followed by a small reduction, rather than repeated mass
oscillations. Iteration 8 ended with a simulation-execution failure.

The new configuration uses algorithm 1, whose existing objective minimizes
compliance at approximately constant baseline volume. With unchanged density,
this constrains mass. The starting thickness was calibrated from the actual
2 x 5 x 24 mesh using the production geometry and Hex8 integration routines:

| Setting | Value | Purpose |
| --- | --- | --- |
| `initial_thickness` | 0.125572768378 | Integrated starting mesh mass 250.000002 g |
| `optimization_algorithm` | 1 | Compliance minimization with a volume constraint |
| `minimum_thickness` | 0.04 | Benchmark lower bound, avoiding the previous 0.001 limit |
| `max_iterations` | 50 | Solve budget including 24 finite-difference validation solves |
| `thickness_change_tolerance` | 0.0005 | Tighter accepted-design convergence threshold |
| `target_volume_fraction` | 0 | Keep the calibrated starting mesh |

The existing MMA move limit starts at 5% of each thickness and halves when
a trial is rejected. Accepted designs must use 99.5-100% of baseline volume,
approximately 248.75-250 g here. Probe and rejected-trial masses can vary;
`MMAHistory.csv` identifies those separately from accepted designs.
`sed_value` and `safety_factor_sed` do not control this MMA objective.

The minimization objective seeks the stiffest design under the fixed load
and mass budget. The December 10 run's summary reported zero maximum
deflection because Workbench's DesignParameters export did so. The fixed-force
summary now obtains maximum deformation and compliance from the solved nodal
vectors.

The calibration ran only geometry exports in `.build/mass250-check/run`.
No new ANSYS solve was launched. The production restoration function was
checked against the real `Run_1` archive in an isolated workspace directory;
energy and mass checks passed. Full MMA element/gradient qualification and
the resulting compliance at 250 g remain to be measured on ANSYS.
