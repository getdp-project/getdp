# GetDP tests

The tests are run with `ctest` in the build directory (they need Python 3 and
`gmsh` in the path), e.g.

```
ctest -j 8 --output-on-failure      # all the tests
ctest -R tutorial_03                # the tests whose name matches
ctest -E _mpi                       # all but the parallel tests
```

A test runs `gmsh` and then `getdp` in a copy of a directory of the sources
(see `run_test.py`). It passes if

1. they succeed: the problem runs without error. A `.pro` file can check its
   own results, e.g. by comparing values with `Test[...]{ Error[...]; }` (see
   `auto.pro` or `print_order.pro`): the best check, when a solution is known;
2. the results match the reference of the test, `ref/<name>.json` (see below);
3. in a build with MPI, the results on 2 and 3 ranks (test `<name>_mpi`, see
   `TEST_MPI_RANKS`) match those of the run without MPI, in all the text files
   that it wrote.

## References

The reference of a test is a summary of the text files (`.txt`, `.dat`,
`.pos`) that its run without MPI writes: for the lines of each length of each
file, their number and the sum, the sum of the absolute values, the smallest
and the largest value of each column, and the same for the time values of a
mesh-based Gmsh view (they are not compared if the reference does not have them,
as those written before December 22, 2026). It also holds the numbers of nodes
and elements of the meshes it was made on, with a checksum of their elements,
and the version of Gmsh that made them.

- On the meshes of the reference, all the values must match, to a relative
  tolerance of 1e-6 (`TOLERANCE`); a file that is missing or new fails the
  test.
- On other meshes (another version of Gmsh, another machine) the results
  cannot match: only the values whose number does not follow the mesh are
  compared, and their differences are printed for information, as on the
  coarse meshes of the tests values at points or norms of errors can change
  by more than 100%. A test whose results hardly depend on the mesh can ask
  for a check with `LOOSE_TOLERANCE`.

The differences are relative to the largest value of each column, in the
references as between the runs with and without MPI. A column of rounding
errors around zero in both (values of at most 1e-6 times the largest value of
the file, e.g. the imaginary parts of real eigenvalues) is not compared.

`ctest -V -R <name>` shows the comparison (lines `[reference]`), and
`grep -c "not the meshes" Testing/Temporary/LastTest.log` counts, after
`ctest`, the tests that ran on other meshes than their reference's.

After a change that is meant to change results, or for a new test, check the
results and write the references of the tests concerned with

```
GETDP_TEST_UPDATE=1 ctest -R <name>
```

then commit the files of `ref/`. A reference does not depend on the build
(real or complex arithmetic, MPI or not): write those of the tests that all
builds run with one build, and only those of the others (`REQUIRES`, or what
needs hypre) with another.

## Adding a test

Put the `.geo` and `.pro` files in this directory (or in a directory of their
own, e.g. `moving_band/`, or use those of a tutorial), and add a call to
`getdp_test` in `CMakeLists.txt`, in the section it belongs to, with a comment
saying what is tested:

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
| `TOLERANCE <value>` | the largest relative difference with the reference (default: 1e-6) |
| `LOOSE_TOLERANCE <value>` | the same on other meshes than those of the reference (default: none, the differences are only printed) |
| `MPI_TOLERANCE <value>` | the largest relative difference between a parallel run and the run without MPI (default: 1e-5) |
| `EXTRA_FILES <path> ...` | files outside `DIR` that the test needs (e.g. `../Lib.pro`) |
| `REQUIRES "<text>" ...` | what `getdp -info` must print for the test to run (e.g. `"real arithmetic"`); the test is otherwise reported as skipped |
| `EXPECT "<text>" ...` | what the run without MPI must print, e.g. a message of `-v 99` that tells that a fast algorithm was used |

For a tutorial, `tutorial_test(<name> <directory> <file> "<parameters>")` runs
its first resolution and post-operation with the given parameters (e.g.
`-setnumber dim 3`); `MESH "<options>"` gives options of `gmsh` only, e.g. a
coarser mesh than the tutorial's (`-setnumber s 2`, `-clscale 2`).

Then write its reference (see above). The references and the parallel tests
only compare text files: write the results in text format (`Format Table`,
`Format Gmsh` without `-bin`, ...), and keep the problem small (a test should take a few
seconds): the comparison of large result files (e.g. fields at many time
steps) can take longer than the runs. The commands of a test run with one
thread per process (`OMP_NUM_THREADS` and `OPENBLAS_NUM_THREADS` are 1 unless
they are set), as `ctest -j` runs several tests at the same time.
