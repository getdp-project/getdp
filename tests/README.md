# GetDP tests

The tests are run with `ctest` in the build directory (they need Python 3 and
`gmsh` in the path), e.g.

```
ctest -j 8 --output-on-failure      # all the tests
ctest -R tutorial_03                # the tests whose name matches
ctest -E _mpi                       # all but the parallel tests
```

A test runs `gmsh` and then `getdp` in a copy of a directory of the sources
(see `run_test.py`), and passes if they succeed: it checks that a problem runs
without error. A `.pro` file can check its own results, e.g. by comparing
values with `Test[...]{ Error[...]; }` (see `auto.pro` or `print_order.pro`).

In a build with MPI, each test also runs on 2 and 3 ranks (test `<name>_mpi`,
see `TEST_MPI_RANKS`), and the results of the parallel runs (all the text files
that the run without MPI wrote) are compared with those of the run without MPI.

## Adding a test

Put the `.geo` and `.pro` files in this directory (or in a directory of their
own, e.g. `moving_band/`, or use those of a tutorial), and add a call to
`getdp_test` in `CMakeLists.txt`, with a comment saying what is tested:

```cmake
# the frobnication of the field (see frob.pro)
getdp_test(NAME frob GMSH "frob.geo -3"
           GETDP "frob.pro -solve Frob -pos Frob")
```

The options of `getdp_test` are:

| Option | Meaning |
|---|---|
| `NAME <name>` | the name of the test (`<name>_mpi` for the parallel one) |
| `DIR <dir>` | the directory of the files, relative to the sources (default: `tests`) |
| `GMSH "<options>" ...` | the options of `gmsh`; several commands, run one after the other, are given as several strings |
| `GETDP "<options>" ...` | the options of `getdp`, the same (e.g. `GETDP "a.pro -pre A" "a.pro -cal -pos B"`) |
| `BINARY` | the run without MPI writes binary files (`-bin`) |
| `MPI_ONLY` | only the parallel test (for what only makes sense on several ranks) |
| `NO_MPI` | no parallel test (for what does not work on several ranks, e.g. Arpack) |
| `RANKS "<n>,<m>"` | the numbers of ranks of the parallel test |
| `IGNORE <file> ...` | result files that are not compared (a result that is not unique) |
| `EXTRA_FILES <path> ...` | files outside `DIR` that the test needs (e.g. `../Lib.pro`) |
| `REQUIRES "<text>" ...` | what `getdp -info` must print for the test to run (e.g. `"real arithmetic"`); the test is otherwise reported as skipped |

For a tutorial, `tutorial_test(<name> <directory> <file> "<parameters>")` runs
its first resolution and post-operation with the given parameters (e.g.
`-setnumber dim 3`); `MESH "<options>"` gives options of `gmsh` only, e.g. a
coarser mesh than the tutorial's (`-setnumber s 2`, `-clscale 2`).

A parallel test only compares the results of the parallel runs with the run
without MPI: write the results in text format (`Format Table`, `Format Gmsh`
without `-bin`, ...), and keep the problem small (a test should take a few
seconds): the comparison of large result files (e.g. fields at many time
steps) can take longer than the runs. The commands of a test run with one
thread per process (`OMP_NUM_THREADS` and `OPENBLAS_NUM_THREADS` are 1 unless
they are set), as `ctest -j` runs several tests at the same time.
