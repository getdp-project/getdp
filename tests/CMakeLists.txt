# GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
#
# See the LICENSE.txt file for license information. Please report all
# issues on https://gitlab.onelab.info/getdp/getdp/issues.

# The tests of GetDP, run with ctest in the build directory (see README.md).
#
# A test runs gmsh and then getdp in a copy of a directory of the sources (see
# run_test.py), and passes if they succeed and if a summary of the results
# matches the reference of the test (ref/<name>.json); most .pro files of this
# directory also check their results themselves (Error[...]). In a build with
# MPI each test is also run on several ranks (test <name>_mpi), and the
# results of the parallel runs are compared with those of the run without MPI.
#
#   1. Tutorials
#   2. Function spaces and constraints
#   3. Assembly
#   4. Post-processing
#   5. Solvers
#   6. Parallel computing
#   7. Domain decomposition

# (FindPython3 needs CMake 3.12)
if(CMAKE_VERSION VERSION_LESS 3.12)
  find_package(PythonInterp 3)
  set(Python3_FOUND ${PYTHONINTERP_FOUND})
  set(Python3_EXECUTABLE ${PYTHON_EXECUTABLE})
else()
  find_package(Python3 COMPONENTS Interpreter)
endif()
find_program(GMSH gmsh)
if(NOT Python3_FOUND OR NOT GMSH)
  message(STATUS "Tests disabled (they need Python 3 and gmsh)")
  return()
endif()

set(TEST_MPI_RANKS "2,3" CACHE STRING
    "Numbers of MPI ranks of the parallel tests (empty for none)")
if(HAVE_MPI AND MPIEXEC_EXECUTABLE AND TEST_MPI_RANKS)
  set(TEST_MPI TRUE)
endif()

set(RUN_TEST ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/run_test.py
    --gmsh ${GMSH} --getdp $<TARGET_FILE:getdp>)

# getdp_test(NAME <name> GMSH "<options>" ... GETDP "<options>" ... [...])
#
# (all the options are described in README.md) adds the test <name> (unless
# MPI_ONLY) and, in a build with MPI, the test <name>_mpi (unless NO_MPI). The
# parallel runs write text files, which are compared with those of the run
# without MPI. The text files of the run without MPI are compared with the
# reference ref/<name>.json, by the test <name>, and by <name>_mpi if there is no
# test <name> or if it writes binary files.
function(getdp_test)
  cmake_parse_arguments(T "BINARY;MPI_ONLY;NO_MPI"
                        "NAME;DIR;MPI_TOLERANCE;REFERENCE_TOLERANCE;RANKS"
                        "GMSH;GETDP;IGNORE;EXTRA_FILES;REQUIRES;EXPECT" ${ARGN})
  if(NOT T_DIR)
    set(T_DIR tests)
  endif()
  set(args --workdir ${CMAKE_SOURCE_DIR}/${T_DIR})
  foreach(c ${T_GMSH})
    list(APPEND args --gmsh-options "${c}")
  endforeach()
  foreach(f ${T_EXTRA_FILES})
    list(APPEND args --extra-files ${f})
  endforeach()
  foreach(r ${T_REQUIRES})
    list(APPEND args --requires "${r}")
  endforeach()
  foreach(e ${T_EXPECT})
    list(APPEND args --expect "${e}")
  endforeach()
  foreach(c ${T_GETDP})
    list(APPEND args --getdp-options "${c}")
  endforeach()
  foreach(f ${T_IGNORE})
    list(APPEND args --ignore ${f})
  endforeach()
  if(T_MPI_TOLERANCE)
    list(APPEND args --tolerance ${T_MPI_TOLERANCE})
  endif()
  if(T_REFERENCE_TOLERANCE)
    list(APPEND args --reference-tolerance ${T_REFERENCE_TOLERANCE})
  endif()
  set(reference --reference ${CMAKE_CURRENT_SOURCE_DIR}/ref/${T_NAME}.json)
  if(NOT T_MPI_ONLY)
    # (binary files are not compared with the reference: they are only
    # written if the test <name>_mpi exists, which does this comparison)
    set(binary "")
    if(T_BINARY AND TEST_MPI AND NOT T_NO_MPI)
      set(binary --binary)
    endif()
    add_test(NAME ${T_NAME}
             COMMAND ${RUN_TEST} --name ${T_NAME} ${args} ${binary}
                     ${reference})
    set_tests_properties(${T_NAME} PROPERTIES SKIP_RETURN_CODE 77)
  endif()
  if(TEST_MPI AND NOT T_NO_MPI)
    if(NOT T_MPI_ONLY AND NOT T_BINARY)
      set(reference "")
    endif()
    # (the numbers of ranks of the test, if it only makes sense on these)
    set(ranks "${TEST_MPI_RANKS}")
    if(T_RANKS)
      set(ranks "${T_RANKS}")
    endif()
    add_test(NAME ${T_NAME}_mpi
             COMMAND ${RUN_TEST} --name ${T_NAME}_mpi ${args} ${reference}
                     --mpiexec ${MPIEXEC_EXECUTABLE} --ranks "${ranks}")
    # (the largest number of ranks)
    string(REPLACE "," ";" ranks_list "${ranks}")
    set(n 1)
    foreach(r ${ranks_list})
      if(r GREATER n)
        set(n ${r})
      endif()
    endforeach()
    set_tests_properties(${T_NAME}_mpi PROPERTIES PROCESSORS ${n}
                         SKIP_RETURN_CODE 77)
  endif()
endfunction()

# what the tests need from PETSc: hypre, and the HPDDM library of SLEPc (in
# the directory of the SLEPc library)
if(PETSC_VARIABLES MATCHES "HYPRE_LIB = [^\n\r]*-lHYPRE")
  set(TEST_HYPRE TRUE)
endif()
if(HAVE_SLEPC AND PETSC_VARIABLES MATCHES "HPDDM_INCLUDE")
  get_filename_component(slepc_lib_dir "${SLEPC_LIB}" DIRECTORY)
  file(GLOB hpddm_lib "${slepc_lib_dir}/libhpddm_petsc.*")
  if(hpddm_lib)
    set(TEST_HPDDM TRUE)
  endif()
endif()

# Most tests of the features use one of two small meshes: the unit square of
# parallel.geo (parallel.msh), or the unit cube of legendre.geo with a given
# shape of elements (legendre.msh; shape 0: tetrahedra, 3: tetrahedra and
# prisms, 4: hexahedra and prisms)
set(cube "legendre.geo -3 -setnumber dim 3 -setnumber shape")

# 1. Tutorials: the first resolution and post-operation of each one (#1), with
# some of their parameters; the heavier ones on a coarser mesh than the
# tutorial's (MESH), as their parallel tests compare all their fields

# tutorial_test(<name> <directory in tutorials> <file> "<parameters>"
#               [MESH "<options of gmsh only>"] [options of getdp_test])
function(tutorial_test name dir file opts)
  cmake_parse_arguments(T "" "MESH" "" ${ARGN})
  getdp_test(NAME tutorial_${name} DIR tutorials/${dir} BINARY
             GMSH "${file}.geo -3 ${opts} ${T_MESH} -bin"
             GETDP "${file}.pro -solve \#1 -pos \#1 ${opts}"
             ${T_UNPARSED_ARGUMENTS})
endfunction()

tutorial_test(01a 01-Electrostatics microstrip "")

tutorial_test(02a 02-Thermal radiator "")
tutorial_test(02b 02-Thermal radiator "-setnumber dim 3 -setnumber N 2")
tutorial_test(02c 02-Thermal radiator "-setnumber AnalysisType 1"
              MESH "-setnumber s 2")

tutorial_test(03a 03-Magnetostatics electromagnet "")
tutorial_test(03b 03-Magnetostatics electromagnet "-setnumber SymmetryType 1")
tutorial_test(03c 03-Magnetostatics electromagnet "-setnumber NonlinearCore 1")
tutorial_test(03d 03-Magnetostatics electromagnet
              "-setnumber NonlinearCore 1 -setnumber Current 100")
tutorial_test(03e 03-Magnetostatics electromagnet
              "-setnumber NonlinearCore 1 -setnumber NewtonRaphson 0")

tutorial_test(04a 04-Magneto-quasistatics electromagnet "")
tutorial_test(04b 04-Magneto-quasistatics electromagnet
              "-setnumber AnalysisType 0" MESH "-setnumber s 3")
tutorial_test(04c 04-Magneto-quasistatics electromagnet
              "-setnumber Axisymmetric 1")

tutorial_test(05a 05-Full_wave full_wave "")
tutorial_test(05b 05-Full_wave full_wave "-setnumber dim 3"
              MESH "-setnumber res 1")
tutorial_test(06a 06-Global_quantities microstrip "")
tutorial_test(06b 06-Global_quantities microstrip "-setnumber TypeBC 1")
tutorial_test(06c 06-Global_quantities microstrip
              "-setnumber DisplayGlobalBasisFunctions 1")

tutorial_test(07a 07-Multiphysics busbar "" MESH "-clscale 2")
tutorial_test(07b 07-Multiphysics busbar "-setnumber NonLinear 0"
              MESH "-clscale 2")

tutorial_test(08a 08-Circuit_coupling circuit "")
# (in 3D the two electrodes of the second conductor are not grounded: their
# voltages in U.txt are only known up to a constant, their difference is)
tutorial_test(08b 08-Circuit_coupling circuit "-setnumber dim 3"
              MESH "-setnumber s 3" IGNORE U.txt)
tutorial_test(08c 08-Circuit_coupling circuit "-setnumber AnalysisType 0"
              MESH "-setnumber s 2")

tutorial_test(09a 09-Template_library transfo "" MESH "-setnumber s 2")
tutorial_test(09b 09-Template_library transfo "-setnumber LoadType 1"
              MESH "-setnumber s 2")
tutorial_test(09c 09-Template_library transfo "-setnumber LoadType 2"
              MESH "-setnumber s 2")

tutorial_test(10a 10-Gauging transfo "" MESH "-setnumber s 6")
tutorial_test(10b 10-Gauging transfo "-setnumber GaugeType 1"
              MESH "-setnumber s 6")

if(HAVE_GMSH_HIERARCHICAL)
  tutorial_test(11a 11-High_order high_order "")
  tutorial_test(11b 11-High_order high_order "-setnumber def 1 -setnumber p 3")
  tutorial_test(11c 11-High_order high_order
                "-setnumber dim 3 -setnumber shape 1 -setnumber def 2"
                MESH "-setnumber res 2")
  tutorial_test(11d 11-High_order/bonus ball "-setnumber order 2")
  tutorial_test(11e 11-High_order/bonus ball
                "-setnumber dim 3 -setnumber order 2 -setnumber form 1 \
                 -setnumber p 3")
  tutorial_test(11f 11-High_order/bonus2 gauge "")
  tutorial_test(11g 11-High_order/bonus2 gauge
                "-setnumber shape 1 -setnumber GaugeType 1 -setnumber p 3"
                MESH "-setnumber res 0.5")
  # -getdp_solver auto on the high order functions of 11d (BF_H1Legendre of
  # order 2): GAMG on the nodal functions and SOR on the others (17-20
  # iterations), with the results of the direct solver (the reference of 11d)
  getdp_test(NAME tutorial_11i DIR tutorials/11-High_order/bonus BINARY
             GMSH "ball.geo -3 -setnumber order 2 -bin"
             GETDP "ball.pro -solve \#1 -pos \#1 -setnumber order 2 \
                    -getdp_solver auto -ksp_rtol 1e-12 -ksp_max_it 200 \
                    -ksp_error_if_not_converged")
endif()

tutorial_test(12a 12-Cohomology induction "" MESH "-setnumber s 2")
tutorial_test(12b 12-Cohomology induction "-setnumber FormulationType 1"
              MESH "-setnumber s 2")
tutorial_test(12c 12-Cohomology induction "-setnumber CutType 1"
              MESH "-setnumber s 2")
tutorial_test(12d 12-Cohomology induction "-setnumber CoilType 1"
              MESH "-setnumber s 2")
tutorial_test(12e 12-Cohomology induction
              "-setnumber CoilType 1 -setnumber FormulationType 1 \
               -setnumber SourceType 1"
              MESH "-setnumber s 2")
tutorial_test(12f 12-Cohomology induction "-setnumber CutFunction 1"
              MESH "-setnumber s 2")
tutorial_test(12g 12-Cohomology induction
              "-setnumber CutFunction 1 -setnumber FormulationType 1"
              MESH "-setnumber s 2")
# PRESB (-getdp_solver auto for a complex system in real arithmetic, with
# hypre): the h-phi formulation of 12a, whose edge and nodal unknowns get AMS
# and GAMG in the solves of B, and its cuts a direct solver; the results
# must be those of the direct solver (the reference of 12a: 89-92 iterations on
# 1, 2 and 3 ranks)
if(TEST_HYPRE)
  getdp_test(NAME tutorial_12h DIR tutorials/12-Cohomology BINARY
             GMSH "induction.geo -3 -setnumber s 2 -bin"
             GETDP "induction.pro -solve \#1 -pos \#1 -getdp_solver auto \
                    -ksp_rtol 1e-12 -ksp_max_it 200 -ksp_error_if_not_converged")
endif()

# (the nonlinear solvers of tutorial 14, which all give the same solution: the
# three convergence tests; adaptive relaxation and the line search at a current
# for which the plain iteration diverges; continuation at this current, and
# with an extrapolated initial guess; and, with PETSc, the inexact Newton
# method with an iterative linear solver and the Jacobian-free Newton method
# of SNES, without the JacNL term, alone and in the time loop; then the bonus,
# the power law of a superconductor in the h-phi formulation with the line
# search, in TimeLoopAdaptive, which rejects time steps and starts each
# iteration from the previous solution, and with fixed time steps)
tutorial_test(14a 14-Nonlinear_solvers electromagnet "")
tutorial_test(14b 14-Nonlinear_solvers electromagnet
              "-setnumber NonlinearSolver 1")
tutorial_test(14c 14-Nonlinear_solvers electromagnet
              "-setnumber NonlinearSolver 2")
tutorial_test(14d 14-Nonlinear_solvers electromagnet
              "-setnumber NonlinearSolver 3 -setnumber Current 500")
tutorial_test(14e 14-Nonlinear_solvers electromagnet
              "-setnumber NonlinearSolver 4 -setnumber Current 500")
tutorial_test(14f 14-Nonlinear_solvers electromagnet
              "-setnumber Current 500 -setnumber NbSteps 5")
tutorial_test(14g 14-Nonlinear_solvers electromagnet
              "-setnumber NonlinearSolver 4 -setnumber NbSteps 20 \
               -setnumber ExtrapolationOrder 2")
tutorial_test(14k 14-Nonlinear_solvers/bonus bulk "")
tutorial_test(14l 14-Nonlinear_solvers/bonus bulk
              "-setnumber TimeStepping 0 -setnumber NbSteps 10 -setnumber n 50")

if(HAVE_PETSC)
  tutorial_test(14h 14-Nonlinear_solvers electromagnet
                "-setnumber NonlinearSolver 5")
  tutorial_test(14i 14-Nonlinear_solvers electromagnet
                "-setnumber NonlinearSolver 6")
  tutorial_test(14j 14-Nonlinear_solvers electromagnet
                "-setnumber NonlinearSolver 6 -setnumber NbSteps 5")
endif()

# Tutorial 15 runs its three post-operations (forces, nodal forces and
# deformation), with linear steel, with the saturable steel at a current that
# saturates it, and with the armature rotated
function(forces_test name opts)
  getdp_test(NAME tutorial_${name} DIR tutorials/15-Forces BINARY
             GMSH "actuator.geo -2 ${opts} -bin"
             GETDP "actuator.pro -solve Analysis \
                    -pos Forces NodalForces Deformation ${opts}")
endfunction()
forces_test(15a "")
forces_test(15b "-setnumber NonlinearSteel 1 -setnumber NI 20000")
forces_test(15c "-setnumber Angle 2")

# Tutorial 13 solves its heat conduction problem with the direct solver, on a
# coarser mesh than the tutorial's: in the steady state, with a constant time
# step (the matrix is generated once, then GenerateRHS and SolveAgain), and with
# growing time steps; then with -getdp_solver auto (GAMG, in any build: 23-27
# iterations on 1 to 3 ranks in the steady state on this coarse mesh), also
# with the reuse of the preconditioner from one time step to the next
function(solvers_test name opts)
  getdp_test(NAME tutorial_${name} DIR tutorials/13-Linear_solvers BINARY
             GMSH "plate.geo -3 -setnumber s 2 -bin"
             GETDP "plate.pro -solve Analysis -pos Results ${opts}" ${ARGN})
endfunction()
set(constant_dt "-setnumber Analysis 1 -setnumber tMax 50")
set(growing_dt "-setnumber Analysis 2 -setnumber tMax 1000")
solvers_test(13a "")
solvers_test(13b "${constant_dt}")
solvers_test(13c "${growing_dt}")
solvers_test(13d "-setnumber LinearSolver 2 -setnumber MaxIt 35 \
                  -ksp_error_if_not_converged")
solvers_test(13e "-setnumber LinearSolver 2 ${growing_dt}")
# and its domain decomposition solvers, on the 6 partitions of the mesh with
# their overlap: PCASM (17-19 iterations on 2 and 3 ranks in the steady state),
# and PCHPDDM with a constant per subdomain (13-14) and with GenEO (5); then
# with a constant time step, whose solves after the first one keep the
# preconditioner (SolveAgain: the levels of PCHPDDM are not set up again), and
# GenEO with growing time steps
function(solvers_dd_test name solver max_it opts)
  getdp_test(NAME tutorial_${name} DIR tutorials/13-Linear_solvers MPI_ONLY
             GMSH "plate.geo -3 -setnumber s 2 -part 6 -overlap 1 -save_all \
                   -o plate_overlap.msh"
             GETDP "plate.pro -msh plate_overlap.msh -getdp_mesh_overlap \
                    -solve Analysis -pos Results -setnumber LinearSolver \
                    ${solver} -setnumber MaxIt ${max_it} ${opts}")
endfunction()
set(converged "-ksp_error_if_not_converged")
solvers_dd_test(13f 3 30 "${converged}")
if(TEST_HPDDM)
  solvers_dd_test(13g 4 20 "${converged}")
  solvers_dd_test(13h 5 10 "${converged}")
  solvers_dd_test(13i 4 20 "${constant_dt} ${converged}")
  solvers_dd_test(13j 5 1000 "${growing_dt}")
endif()

# The bonus of tutorial 13 solves its magnetostatic (with a tree gauge) and eddy
# current problems with the direct solver, then with -getdp_solver auto: AMS
# without gauge (the matrix without mass term is found, and the right-hand side
# made compatible: 21-23 iterations on 1 to 3 ranks), and PRESB (30-32), also
# without conductivity in the air (30-32: AMS is given the nodes of the air)
function(solvers_bonus_test name opts)
  getdp_test(NAME tutorial_${name} DIR tutorials/13-Linear_solvers/bonus BINARY
             GMSH "plate.geo -3 -setnumber s 2 -bin"
             GETDP "plate.pro -solve Analysis -pos Results ${opts}")
endfunction()
solvers_bonus_test(13k "-setnumber LinearSolver 0")
solvers_bonus_test(13l "-setnumber LinearSolver 0 -setnumber Problem 1")
if(TEST_HYPRE)
  set(auto "-setnumber LinearSolver 2 -ksp_error_if_not_converged")
  solvers_bonus_test(13m "${auto} -setnumber MaxIt 30")
  solvers_bonus_test(13n "${auto} -setnumber Problem 1 -setnumber MaxIt 40")
  solvers_bonus_test(13o "${auto} -setnumber Problem 1 -setnumber sigmaAir 0 \
                          -setnumber MaxIt 40")
endif()

# Tutorial 16 turns the rotor of its machine by 30 degrees with the moving band
# (by steps of 1 degree: the band is meshed at positions where the Delaunay
# criterion picks a contour that is already complete, e.g. 7 and 28 degrees),
# by 6 degrees with the sliding surface, and computes the position of 5 degrees
# with full remeshing
function(movement_test name opts)
  getdp_test(NAME tutorial_${name} DIR tutorials/16-Movement BINARY
             GMSH "machine.geo -2 ${opts} -bin"
             GETDP "machine.pro -solve Analysis ${opts}" ${ARGN})
endfunction()
movement_test(16a "-setnumber Method 0 -setnumber AngleMax 30")
movement_test(16b "-setnumber Method 1 -setnumber AngleMax 6")
movement_test(16c "-setnumber Method 2 -setnumber Angle 5")
# the same machine with functions of second order: the same results at an angle
# as without the previous ones (see moving_band_order2.pro)
getdp_test(NAME moving_band_order2
           GMSH "../tutorials/16-Movement/machine.geo -2 -setnumber Method 0 \
                 -o moving_band_order2.msh"
           GETDP "moving_band_order2.pro -msh moving_band_order2.msh \
                  -solve Order2 -setnumber Method 0 -setnumber Direct 0"
           EXTRA_FILES ../tutorials/16-Movement/machine.geo
                       ../tutorials/16-Movement/machine.pro
                       ../tutorials/16-Movement/machine_common.pro)

# (the harmonic balance of tutorial 17, which needs a multi-harmonic build: with
# 3 harmonics, and with 2 harmonics from the solution with 1 harmonic, as in the
# README, which is completed with zeros when it is read; then the time
# stepping, over 2 periods of 50 steps on a coarser mesh...)
tutorial_test(17a 17-Multiharmonic inductor "" REQUIRES "Multi-Harmonic")
getdp_test(NAME tutorial_17b DIR tutorials/17-Multiharmonic BINARY
           GMSH "inductor.geo -2 -bin"
           GETDP "inductor.pro -solve \#1 -setnumber NbHarmonics 1"
                 "inductor.pro -solve \#1 -pos \#1 -setnumber NbHarmonics 2 \
                  -restart -res inductor.res"
           REQUIRES "Multi-Harmonic")
tutorial_test(17c 17-Multiharmonic inductor
              "-setnumber Analysis 0 -setnumber NbPeriods 2 \
               -setnumber NbStepsPerPeriod 50" MESH "-setnumber s 2"
              REQUIRES "Multi-Harmonic")
# (and the time stepping from the steady state of the harmonic balance, which
# is converted to time when it is read: one period of 50 steps)
getdp_test(NAME tutorial_17d DIR tutorials/17-Multiharmonic BINARY
           GMSH "inductor.geo -2 -setnumber s 2 -bin"
           GETDP "inductor.pro -solve \#1 -setnumber NbHarmonics 3"
                 "inductor.pro -solve \#1 -pos \#1 -setnumber Analysis 0 \
                  -setnumber NbPeriods 1 -setnumber NbStepsPerPeriod 50 \
                  -setnumber Ramp 0 -restart -res inductor.res"
           REQUIRES "Multi-Harmonic")

# Tutorial 18 solves its Helmholtz problem with the direct solver, at a lower
# frequency than the tutorial's, in 2D and in 3D
tutorial_test(18a 18-Optimized_Schwarz ground "-setnumber Freq 5")
tutorial_test(18b 18-Optimized_Schwarz ground
              "-setnumber Dim 3 -setnumber Freq 1.2")
# and with its optimized Schwarz methods, on 6 partitions of the mesh with
# <layers> layers of overlap, with a tolerance that lets the results be
# compared with those of the direct solver. The numbers of iterations are those
# on 3 ranks in complex arithmetic; in real arithmetic the system has twice
# the size and GMRES needs more of them, up to twice as many for the conditions
# that converge slowly (the largest number is that of real arithmetic)
function(schwarz_test name dir layers solver transmission max_it opts)
  getdp_test(NAME tutorial_${name} DIR tutorials/${dir} MPI_ONLY
             GMSH "ground.geo -3 ${opts} -part 6 -overlap ${layers} -save_all \
                   -o ground_overlap.msh"
             GETDP "ground.pro -msh ground_overlap.msh ${opts} ${solver} \
                    -solve Analysis -pos Results \
                    -setnumber Transmission ${transmission} \
                    -setnumber Tolerance 1e-12 -setnumber MaxIt ${max_it} \
                    -ksp_error_if_not_converged")
endfunction()
set(oras "-setnumber LinearSolver 1 -getdp_mesh_overlap")
set(osm "-setnumber LinearSolver 2 -getdp_substructured")
set(osm_pml "${osm} -getdp_mesh_overlap")
set(dir 18-Optimized_Schwarz)
set(freq "-setnumber Freq 5")
# ASM (64 iterations), then ORAS with the conditions of first and second order,
# Pade and the PML in 3 layers (45, 42, 43 and 38)
schwarz_test(18c ${dir} 1 "${oras}" 0 150 "${freq}")
schwarz_test(18d ${dir} 1 "${oras}" 1 70 "${freq}")
schwarz_test(18e ${dir} 1 "${oras}" 2 65 "${freq}")
schwarz_test(18f ${dir} 1 "${oras}" 3 65 "${freq}")
schwarz_test(18g ${dir} 3 "${oras}" 4 60 "${freq}")
# the substructured solver with the condition of second order, Pade and the
# PML (54, 56 and 41 iterations; not with the condition of first order: 188
# iterations in complex arithmetic and more than 500 in real arithmetic)
schwarz_test(18h ${dir} 1 "${osm}" 2 80 "${freq}")
schwarz_test(18i ${dir} 1 "${osm}" 3 90 "${freq}")
schwarz_test(18j ${dir} 3 "${osm_pml}" 4 60 "${freq}")
# in 3D, where the ends of the boundaries of the subdomains are lines: ORAS
# with Pade and the PML (20 and 16 iterations), and the substructured solver
# with the condition of second order and Pade (58 and 64)
set(freq "-setnumber Dim 3 -setnumber Freq 1.2")
schwarz_test(18k ${dir} 1 "${oras}" 3 35 "${freq}")
schwarz_test(18l ${dir} 3 "${oras}" 4 30 "${freq}")
schwarz_test(18m ${dir} 1 "${osm}" 2 100 "${freq}")
schwarz_test(18n ${dir} 1 "${osm}" 3 150 "${freq}")
# and its bonus, the Maxwell equations with edge elements of second order:
# with the direct solver, then ORAS with the four conditions (16, 16, 17 and
# 11 iterations) and the substructured solver with Pade and the PML (74 and
# 32; not with the conditions of first and second order, which need up to 450
# iterations in real arithmetic), the PML in 2 layers (3 layers of overlap
# cover the whole domain on this coarse mesh, which a PML does not allow)
set(dir 18-Optimized_Schwarz/bonus)
set(freq "-setnumber Freq 40")
tutorial_test(18o ${dir} ground "${freq}")
schwarz_test(18p ${dir} 1 "${oras}" 1 25 "${freq}")
schwarz_test(18q ${dir} 1 "${oras}" 2 25 "${freq}")
schwarz_test(18r ${dir} 1 "${oras}" 3 25 "${freq}")
schwarz_test(18s ${dir} 2 "${oras}" 4 20 "${freq}")
schwarz_test(18t ${dir} 1 "${osm}" 3 135 "${freq}")
schwarz_test(18u ${dir} 2 "${osm_pml}" 4 50 "${freq}")

# The photonics tutorials (tutorials/photonics), which need complex arithmetic,
# the Legendre basis functions and, for the eigenvalue problems, SLEPc: the
# resolution and post-operation of their README, on coarser meshes or with
# fewer modes than the tutorial's for those that take more than a few seconds.
# Not compared: the energy balances (balance*.txt), which are rounding errors
# around zero, and the eigenvectors, which are only defined up to a factor (the
# eigenvalues and the quantities that do not depend on the factor are)

# photonics_test(<name> <directory in tutorials/photonics> <file>
#                "<resolution and post-operation>" "<parameters>"
#                [options of getdp_test])
function(photonics_test name dir file run opts)
  getdp_test(NAME photonics_${name} DIR tutorials/photonics/${dir} BINARY
             GMSH "${file}.geo -3 ${opts} -bin"
             GETDP "${file}.pro ${run} ${opts}"
             REQUIRES "complex arithmetic" ${ARGN})
endfunction()

if(HAVE_GMSH_HIERARCHICAL)
  set(wav "-solve Wav -pos")
  photonics_test(p01 P01-plane_wave_scattering_slab_ABC_1D
                 plane_wave_scattering_slab_ABC_1D "${wav} Map_and_Energy" "")
  photonics_test(p03 P03-plane_wave_scattering_ABC_2D
                 plane_wave_scattering_ABC_2D "${wav} Map_and_Cross_sections" ""
                 IGNORE balance.txt)
  photonics_test(p05 P05-plane_wave_scattering_PML_2D
                 plane_wave_scattering_PML_2D "${wav} Map_and_Cross_sections" ""
                 IGNORE balance.txt)
  photonics_test(p07 P07-green_function_scattering_2D
                 green_function_scattering_2D "${wav} Map_and_LDOS" ""
                 IGNORE balance.txt)
  photonics_test(p09 P09-plane_wave_scattering_substrate_2D
                 plane_wave_scattering_substrate_2D
                 "${wav} Map_and_Cross_sections" "" IGNORE balance.txt)
  photonics_test(p10 P10-diffraction_grating_2D diffraction_grating_2D
                 "${wav} Map_and_Efficiencies" "")
  # (no absorption: A.txt is a rounding error)
  photonics_test(p12 P12-plane_wave_biperiodic_3D plane_wave_biperiodic_3D
                 "${wav} Map_and_Energy" "" IGNORE A.txt)
  photonics_test(p14 P14-diffraction_crossed_grating_3D
                 diffraction_crossed_grating_3D "${wav} Map_and_Efficiencies"
                 "-setnumber nb_elem_wl 4 -setnumber nb_elem_cube 2")
  photonics_test(p15 P15-diffraction_conical_grating_2p5D
                 diffraction_conical_grating_2p5D
                 "${wav} Map_and_Efficiencies" "")
  # (the 3D scatterers, with thinner PMLs)
  set(coarse "-setnumber nb_elem_wl 3 -setnumber h_pml_wl 0.5")
  set(balance_ps balance_p.txt balance_s.txt)
  photonics_test(p17 P17-plane_wave_scattering_3D plane_wave_scattering_3D
                 "-solve Wav_polarizations" "${coarse} -setnumber nb_elem_sph 2"
                 IGNORE ${balance_ps})
  # (P19 also writes the times of its solutions)
  photonics_test(p19 P19-tmatrix_scattering_3D tmatrix_scattering_3D
                 "-solve Wav_T_matrix" "${coarse} -setnumber nb_elem_scat 2"
                 IGNORE time_first.txt time_again.txt)
  photonics_test(p20 P20-green_function_scattering_3D
                 green_function_scattering_3D "-solve Wav_dipoles"
                 "${coarse} -setnumber nb_elem_sph 2"
                 IGNORE balance_x.txt balance_y.txt balance_z.txt)
  photonics_test(p21 P21-plane_wave_scattering_substrate_3D
                 plane_wave_scattering_substrate_3D "-solve Wav_polarizations"
                 "${coarse} -setnumber nb_elem_cube 2" IGNORE ${balance_ps})
  # (the views of the azimuthal modes have the same name and time step, in
  # the same file: their values cannot be told apart in the comparisons)
  photonics_test(p22 P22-plane_wave_scattering_axisymmetric_2p5D
                 plane_wave_scattering_axisymmetric_2p5D
                 "-solve Wav_azimuthal_modes" ""
                 IGNORE E_tot_modes.pos ${balance_ps})
  photonics_test(p23 P23-diffraction_grating_2D_modal_ports
                 diffraction_grating_2D_modal_ports
                 "${wav} Map_and_Efficiencies" "")
  photonics_test(p24 P24-plane_wave_current_sheet_2D_3D
                 plane_wave_current_sheet_2D_3D "${wav} Map_and_Errors" "")
  photonics_test(p24b P24-plane_wave_current_sheet_2D_3D
                 plane_wave_current_sheet_2D_3D "${wav} Map_and_Errors"
                 "-setnumber dim 3 -setnumber nb_elem_wl 3 -setnumber n_max 8")

  if(HAVE_SLEPC)
    # (the eigenvalue problems: linear (SLEPc EPS) in P02, P04 with PMLs, P06,
    # P08, P11, P13, P16 and P18; quadratic (PEP) in P04 with the Robin
    # condition; rational (NEP) in P25, which is also solved as a polynomial
    # problem of degree 4)
    set(eig "-solve Wav_Eig -pos Modes_and_Eigenvalues -slepc")
    set(eig_beta "-solve Wav_Eig_beta -pos Modes_and_Eigenvalues -slepc")
    photonics_test(p02 P02-modes_photonic_crystal_1D modes_photonic_crystal_1D
                   "${eig}" "" IGNORE modes.pos)
    photonics_test(p04 P04-qnm_slab_ABC_PML_1D qnm_slab_ABC_PML_1D "${eig}" ""
                   IGNORE modes.pos)
    # (with the Robin condition, one of the eigenvalues is almost real: its
    # quality factor, the ratio of its real and imaginary parts, is not
    # compared)
    photonics_test(p04b P04-qnm_slab_ABC_PML_1D qnm_slab_ABC_PML_1D "${eig}"
                   "-setnumber truncation 0 -setnumber Neig 6"
                   IGNORE modes.pos quality.txt)
    # (with a smaller tolerance of the eigensolver, as the imaginary parts of
    # the eigenvalues, zero, are compared)
    photonics_test(p06 P06-modes_photonic_crystal_2D modes_photonic_crystal_2D
                   "${eig}" "-setnumber eig_tol 1e-12" IGNORE modes.pos)
    photonics_test(p08 P08-qnm_PML_2D qnm_PML_2D "${eig}"
                   "-setnumber Neig 10 -setnumber symmetry 2" IGNORE modes.pos)
    photonics_test(p11 P11-modes_PEC_cavity_3D modes_PEC_cavity_3D
                   "-solve Wav_Eig -pos Mode_and_Errors -slepc" "" IGNORE E.pos)
    photonics_test(p13 P13-modes_photonic_crystal_3D
                   modes_photonic_crystal_cubic_3D "${eig}" ""
                   IGNORE modes_cubic.pos)
    photonics_test(p16 P16-guided_modes_waveguide_2p5D
                   guided_modes_waveguide_2p5D "${eig_beta}"
                   "-setnumber Neig 3 -setnumber FE_order 2" IGNORE E_modes.pos)
    photonics_test(p18 P18-guided_modes_twisted_waveguide_2p5D
                   guided_modes_twisted_waveguide_2p5D "${eig_beta}"
                   "-setnumber nb_elem_wl 2 -setnumber Neig 3 \
                    -setnumber FE_order 2" IGNORE E_modes.pos)
    photonics_test(p25 P25-qnm_dispersive_grating_2D qnm_dispersive_grating_2D
                   "${eig}" "" IGNORE modes.pos)
    photonics_test(p25b P25-qnm_dispersive_grating_2D qnm_dispersive_grating_2D
                   "${eig}" "-setnumber formulation 4" IGNORE modes.pos)
  endif()
endif()

# 2. Function spaces and constraints

# the global basis functions of the cuts that Gmsh computes (Cohomology), in
# the T-Omega and A-v formulations (the latter with a tree gauge), with the
# current or the voltage of the coil imposed, on the global quantities or on
# the coefficients of the basis functions (see cohomology.pro)
function(cohomology_test name r voltage coef)
  getdp_test(NAME cohomology_${name} GMSH "cohomology.geo -3"
             GETDP "cohomology.pro -setnumber voltage ${voltage} \
                    -setnumber coef ${coef} -solve ${r} -pos ${r}")
endfunction()
cohomology_test(TOmega TOmega 0 0)
cohomology_test(TOmega_voltage_coef TOmega 1 1)
cohomology_test(Av_voltage Av 1 0)
cohomology_test(Av_coef Av 0 1)

# global basis functions computed by pre-resolutions (BF_Global), with the
# cuts of stranded conductors whose currents are fixed, and the update of the
# fixed current of a cut in a time loop (see strands.pro)
getdp_test(NAME strands GMSH "strands.geo -2"
           GETDP "strands.pro -solve Strands -pos Strands")
# ... with the global functions before the nodal ones, and second order
# source fields: the Dof values kept for the interpolation of h are not
# replaced by those of the source fields
getdp_test(NAME strands_global_first GMSH "strands.geo -2"
           GETDP "strands.pro -solve Strands -pos Strands \
                  -setnumber GlobalFirst 1")
getdp_test(NAME strands_cut GMSH "strands.geo -2"
           GETDP "strands.pro -solve Cut")
# the same cut, with its current given by a pre-resolution
# (AssignFromResolution, see strands_from_resolution.pro)
getdp_test(NAME strands_from_resolution GMSH "strands.geo -2"
           GETDP "strands_from_resolution.pro -msh strands.msh -solve Cut \
                  -pos Cut")

# the flux of a facet function through its facet is 1, also on the
# quadrangular facets of hexahedra and prisms, next to pyramids (#232, see
# facet_flux.pro)
getdp_test(NAME facet_flux GMSH "facet_flux.geo -3"
           GETDP "facet_flux.pro -solve Check")

# BF_Node_2F and BF_GradNode_2F on prisms: second-order nodal functions on
# hexahedra and prisms contain P2 x P2 (#237, see prism_node_2f.pro)
getdp_test(NAME prism_node_2f GMSH "prism_node_2f.geo -3"
           GETDP "prism_node_2f.pro -solve Check")

# BF_NodeX_2E, BF_NodeY_2E and BF_NodeZ_2E on the same elements as BF_Node_2E,
# quadrangles included (see node_xyz_2e.pro)
getdp_test(NAME node_xyz_2e GMSH "node_xyz_2e.geo -2"
           GETDP "node_xyz_2e.pro -solve Check")

# a quantity evaluated at given coordinates, with the quantity also used in
# the current element (see quantity_at_point.pro)
getdp_test(NAME quantity_at_point GMSH "on_positive_side.geo -2"
           GETDP "quantity_at_point.pro -msh on_positive_side.msh -solve Check")

# MaxOverTime and FourierSteinmetz followed by the quantity at the current
# time step, and a constraint that depends on $TimeStep, in a post-processing
# run on its own (see time_history.pro)
getdp_test(NAME time_history GMSH "time_schemes.geo -1"
           GETDP "time_history.pro -msh time_schemes.msh -solve Steps"
                 "time_history.pro -msh time_schemes.msh -pos Values")

# a GlobalTerm on more regions than its global quantities is nothing on the
# others (see global_term_regions.pro)
getdp_test(NAME global_term_regions GMSH "global_term_regions.geo -2"
           GETDP "global_term_regions.pro -solve Check")

# a Link to a node that is itself linked by a LinkCplx (see link_floquet.pro)
getdp_test(NAME link_floquet GMSH "link_floquet.geo -2"
           GETDP "link_floquet.pro -solve Project -pos Check")

# a Link of facet functions (BF_Facet) follows the orientation of the facets
# (see facet_link.pro)
getdp_test(NAME facet_link GMSH "facet_link.geo -3"
           GETDP "facet_link.pro -solve Project -pos Check")

# the Coefficient of a Link with a FunctionRef, for nodes, edges and facets, and
# the nodes left out by a Filter (see link_options.pro)
getdp_test(NAME link_options GMSH "facet_link.geo -3"
           GETDP "link_options.pro -msh facet_link.msh -solve Check")

# a LinkCplx to a Link to a LinkCplx (see link_chain.pro)
getdp_test(NAME link_chain GMSH "link_chain.geo -3"
           GETDP "link_chain.pro -solve Check")

# an initial value for a global quantity associated with a fixed one (see
# init_associated.pro)
getdp_test(NAME init_associated GMSH "link_floquet.geo -2"
           GETDP "init_associated.pro -msh link_floquet.msh -solve Check")

# a Link of coefficient -1 that links the node on the axis of an anti-periodic
# sector with itself makes it zero (#239, see self_link.pro)
getdp_test(NAME self_link GMSH "self_link.geo -2"
           GETDP "self_link.pro -solve Check")

# a function space without links is oriented in the same way in the
# resolution and in a post-processing run on its own, on a mesh where another
# function space has a Link (see link_orientation.pro)
getdp_test(NAME link_orientation GMSH "legendre.geo -2 -setnumber per 1"
           GETDP "link_orientation.pro -msh legendre.msh -solve Project"
                 "link_orientation.pro -msh legendre.msh -pos Check")

# ElementsOf[..., OnPositiveSideOf ...] at the corners of a surface with
# elements of very different sizes (see on_positive_side.pro)
getdp_test(NAME on_positive_side GMSH "on_positive_side.geo -2"
           GETDP "on_positive_side.pro -solve Check")

# DeformMesh with a reference mesh in another file: the elements are searched
# at their new positions (see deform_mesh.pro)
getdp_test(NAME deform_mesh GMSH "deform_mesh.geo -2"
           "deform_mesh.geo -2 -o deform_mesh_ref.msh"
           GETDP "deform_mesh.pro -msh deform_mesh.msh -solve Check")

# DeformMesh with a single scalar quantity only moves the nodes along x (see
# deform_mesh_scalar.pro)
getdp_test(NAME deform_mesh_scalar GMSH "on_positive_side.geo -2"
           GETDP "deform_mesh_scalar.pro -msh on_positive_side.msh \
                  -solve Check")

if(HAVE_GMSH_HIERARCHICAL)
  # the Legendre basis functions of Gmsh, in H1, H(curl), H(div) and L2, on
  # meshes with several shapes of elements, with and without periodicity (see
  # legendre_*.pro)
  function(legendre_test name space opts)
    getdp_test(NAME legendre_${name} GMSH "legendre.geo -3 ${opts}"
               GETDP "legendre_${space}.pro -msh legendre.msh ${opts} \
                      -solve R -pos P")
  endfunction()
  legendre_test(h1 h1
                "-setnumber dim 3 -setnumber shape 3 -setnumber per 1 \
                 -setnumber p 3")
  legendre_test(h1_2d h1
                "-setnumber dim 2 -setnumber shape 3 -setnumber per 2 \
                 -setnumber p 4")
  # (the functions (0, 0, u) of H(curl) of order p:
  # BF_PerpendicularHcurlLegendre)
  legendre_test(h1_perp h1
                "-setnumber dim 2 -setnumber shape 3 -setnumber per 2 \
                 -setnumber p 3 -setnumber perp 1")
  legendre_test(hcurl hcurl
                "-setnumber dim 3 -setnumber shape 4 -setnumber per 1 \
                 -setnumber p 2")
  legendre_test(hcurl_2d hcurl
                "-setnumber dim 2 -setnumber shape 3 -setnumber per 1 \
                 -setnumber p 2")
  legendre_test(hdiv hdiv "-setnumber dim 3 -setnumber shape 2 -setnumber p 1")
  legendre_test(l2 l2 "-setnumber dim 2 -setnumber shape 3 -setnumber p 2")

  # a global quantity (BF_GroupOfNodes on two electrodes) with BF_H1Legendre on
  # the other entities (Entity Auto[All, Not Electrodes], see
  # legendre_global.pro)
  getdp_test(NAME legendre_global
             GMSH "legendre.geo -3 -setnumber dim 3 -setnumber shape 3 \
                   -setnumber per 1"
             GETDP "legendre_global.pro -msh legendre.msh -setnumber dim 3 \
                    -setnumber p 3 -solve R -pos P")

  # BF_HcurlLegendre of order 0 is BF_Edge, with a tree gauge and a non-zero
  # value on the boundary (see legendre_whitney.pro)
  getdp_test(NAME legendre_whitney GMSH "${cube} 4"
             GETDP "legendre_whitney.pro -msh legendre.msh -solve Check")

  # the gradients and the other functions of BF_HcurlLegendre
  # (BF_HcurlLegendreGrad, BF_HcurlLegendreNoGrad), against a Coulomb gauge;
  # on tetrahedra also as individual functions (see legendre_gauge.pro)
  getdp_test(NAME legendre_gauge_0 GMSH "${cube} 0"
             GETDP "legendre_gauge.pro -msh legendre.msh -setnumber p 3 \
                    -setnumber tets 1 -solve Check")
  getdp_test(NAME legendre_gauge_4 GMSH "${cube} 4"
             GETDP "legendre_gauge.pro -msh legendre.msh -setnumber p 2 \
                    -solve Check")
endif()

# All as the main list of a group that is generated: ElementsOf[All, ...],
# EdgesOf[All, ConnectedTo ...] and ChangeOfCoordinates[NodesOf[All], ...]
# (see group_all.pro)
getdp_test(NAME group_all GMSH "group_all.geo -2"
           GETDP "group_all.pro -solve R")
# ElementsOf[..., ConnectedTo ...], the pairs of elements of Trace, is an
# error as the domain of a term (it was silently empty)
getdp_test(NAME group_connected_to_domain NO_MPI GMSH "group_all.geo -2"
           GETDP "group_all.pro -solve R -pos Domain")
set_tests_properties(group_connected_to_domain PROPERTIES
                     PASS_REGULAR_EXPRESSION
                     "can only be used as the argument of Trace")

# BF_Edge_2E on prisms and pyramids: with BF_Edge it must contain the linear
# fields on meshes of hexahedra and prisms, and of hexahedra, pyramids and
# tetrahedra (see edge_2e.pro)
getdp_test(NAME edge_2e GMSH "prism_node_2f.geo -3" "pyramids.geo -3 -setnumber n 2"
           GETDP "edge_2e.pro -msh prism_node_2f.msh -solve Check"
                 "edge_2e.pro -msh pyramids.msh -solve Check")

# 3. Assembly

# automatic Jacobian and integration: the default of the terms, 'Jacobian
# Auto' and 'Integration Auto', compared with explicit methods (see auto.pro)
getdp_test(NAME auto GMSH "parallel.geo -2"
           GETDP "auto.pro -msh parallel.msh -solve Check -pos Check")
# the rectangular shell transformation to infinity (see rectangular_shell.pro)
getdp_test(NAME rectangular_shell GMSH "rectangular_shell.geo -2"
           GETDP "rectangular_shell.pro -msh rectangular_shell.msh -solve R")

# ... of functions that are derivatives on hexahedra and prisms (see
# auto_hexahedra.pro)
getdp_test(NAME auto_hexahedra GMSH "auto_hexahedra.geo -3"
           GETDP "auto_hexahedra.pro -msh auto_hexahedra.msh -solve Check \
                  -pos Check")

# an assembly limited to a group before the assembly of the whole system (see
# search.pro)
getdp_test(NAME grouped_assembly GMSH "search.geo -3"
           GETDP "search.pro -pre Grouped" "search.pro -cal")

# GenerateOnly: a term in a matrix of its own (MatrixIndex), which has the
# same Dofs as another term of the element (see generate_only.pro)
getdp_test(NAME generate_only GMSH "parallel.geo -2"
           GETDP "generate_only.pro -msh parallel.msh -solve Check -pos Check")

# the moving band of a multi-harmonic problem (GenerateMHMoving and
# GenerateMHMovingSeparate), which only works in real arithmetic (see
# mh_moving_band.pro)
getdp_test(NAME mh_moving_band GMSH "mh_moving_band.geo -2"
           GETDP "mh_moving_band.pro -msh mh_moving_band.msh -solve Check"
           REQUIRES "real arithmetic")
# the other generations of a system with a moving band (GenerateRHS,
# SolveJac_AdaptRelax, GenerateJac with GenerateMHMoving, cumulative, SolveNL),
# and the Dirichlet values of the band (see mh_moving_band.pro)
getdp_test(NAME mh_moving_band_paths GMSH "mh_moving_band.geo -2"
           GETDP "mh_moving_band.pro -msh mh_moving_band.msh -setnumber DirichletBand 1 -solve Paths"
           REQUIRES "real arithmetic")

# MHCouplingFromTime in a GlobalTerm: the Jacobian of a nonlinear circuit
# element in a harmonic balance, with the DC frequency, which must give
# Newton's method its quadratic convergence (see mh_global.pro)
getdp_test(NAME mh_global GMSH "line_search.geo -1"
           GETDP "mh_global.pro -msh line_search.msh -setnumber DC 1 -solve Newton"
           REQUIRES "Multi-Harmonic" "real arithmetic")

# values, functions and AssDiag at several frequencies: each is that of a real
# constant, or the inverse of a tensor, at every frequency (see mh_values.pro;
# in parallel, AssDiag[] puts a single one on the nodes that the ranks share)
getdp_test(NAME mh_values GMSH "line_search.geo -1"
           GETDP "mh_values.pro -msh line_search.msh -solve R"
           REQUIRES "Multi-Harmonic")

# harmonic balance with a vector field (the gradient of a scalar potential), a
# tensor Jacobian and hierarchical functions on triangles (see legendre_mh.pro)
if(HAVE_GMSH_HIERARCHICAL)
  getdp_test(NAME legendre_mh GMSH "legendre.geo -2 -setnumber dim 2"
             GETDP "legendre_mh.pro -msh legendre.msh -setnumber p 2 -solve R -pos P"
             REQUIRES "Multi-Harmonic" "real arithmetic")
endif()

# outputs of a multi-harmonic solution (TimeTable, Gnuplot, FrequencyTable and
# list-based views in time) and harmonics left out (DofsFrequencySpectrum, see
# mh_outputs.pro)
getdp_test(NAME mh_outputs GMSH "line_search.geo -1"
           GETDP "mh_outputs.pro -msh line_search.msh -solve R"
                 "mh_outputs.pro -msh line_search.msh -solve ReadOne"
           REQUIRES "Multi-Harmonic")

# harmonic balance with Galerkin terms: SolveJac_AdaptRelax with a
# MHCouplingFromTime term in the matrix of the system, the DC frequency only,
# and frequencies that are not multiples of the smallest one (see
# mh_galerkin.pro)
foreach(c 1 2 3)
  getdp_test(NAME mh_galerkin_${c} GMSH "line_search.geo -1"
             GETDP "mh_galerkin.pro -msh line_search.msh -setnumber CASE ${c} -solve R"
             REQUIRES "Multi-Harmonic" "real arithmetic")
endforeach()

# the degree of the quadrature of Integration Auto: with an axisymmetric
# Jacobian, for the functions made of BF_Node on curved elements, and for the
# Legendre functions of the edges of quadrangles (see auto_degree.pro)
getdp_test(NAME auto_degree GMSH "parallel.geo -2 -clscale 4"
                                 "auto_degree.geo -2 -order 2"
           GETDP "auto_degree.pro -msh parallel.msh -solve Axi"
                 "auto_degree.pro -msh auto_degree.msh -solve Curved")
if(HAVE_GMSH_HIERARCHICAL)
  getdp_test(NAME auto_degree_edges GMSH "legendre.geo -2 -setnumber shape 5"
             GETDP "auto_degree.pro -msh legendre.msh -solve Edges")
endif()

# the Jacobian and its inverse for the quantities in the coefficient of a term
# whose test and shape functions do not need them, on distorted hexahedra (see
# coefficient_inverse_jacobian.pro)
getdp_test(NAME coefficient_inverse_jacobian
           GMSH "coefficient_inverse_jacobian.geo -3"
           GETDP "coefficient_inverse_jacobian.pro \
                  -msh coefficient_inverse_jacobian.msh -solve Check -pos Check"
                 "coefficient_inverse_jacobian.pro \
                  -msh coefficient_inverse_jacobian.msh -solve Mixed")

# SurAxi at a node on the axis (a Form1P field), and VolAxiSqu on an 8-node
# quadrangle near the axis (see axi_axis.pro)
getdp_test(NAME axi_axis_sur GMSH "axi_axis.geo -2"
           GETDP "axi_axis.pro -solve R")
getdp_test(NAME axi_axis_squ GMSH "axi_axis.geo -setnumber Shape 1 -2"
           GETDP "axi_axis.pro -setnumber Shape 1 -solve R")

# 4. Post-processing

# OnSection on a mesh of order 2, of all the elements and of the surfaces only
# (Dimension 2), see on_section.pro
getdp_test(NAME on_section GMSH "parallel.geo -2 -order 2"
           GETDP "on_section.pro -msh parallel.msh -solve Poisson -pos Cut")

# the VTU formats (NodeVTU, NodeVTUComponent, ElementVTU), with Depth, a
# complex system and HarmonicToTime, and on prisms (see vtu.pro)
getdp_test(NAME vtu_1 GMSH "vtu.geo -2"
           GETDP "vtu.pro -msh vtu.msh -setnumber Complex 1 -solve R -pos Map")
getdp_test(NAME vtu_2 GMSH "vtu.geo -3 -setnumber Shape 1"
           GETDP "vtu.pro -msh vtu.msh -solve R -pos Map")
# ... on a grid, with a quantity defined in a part of the region, points that
# are not nodes, tensors, and a single time step (#245, see vtu_cases.pro)
getdp_test(NAME vtu_cases GMSH "vtu_cases.geo -2"
           GETDP "vtu_cases.pro -msh vtu_cases.msh -solve R -pos Cases")

# Smoothing and Sort with several time steps (the view has the last one), and
# PrintGroup, which writes the whole group on several ranks: the same number
# of edges, whose numbers (the values) are not the same as without MPI (see
# print_stored.pro)
getdp_test(NAME print_stored GMSH "on_positive_side.geo -2"
           GETDP "print_stored.pro -msh on_positive_side.msh -solve Steps \
                  -pos Stored")
getdp_test(NAME print_group GMSH "on_positive_side.geo -2"
           GETDP "print_stored.pro -msh on_positive_side.msh -solve Steps \
                  -pos Edges" MPI_TOLERANCE 1)

# the minimum and the maximum of small values, the curvilinear coordinate of
# Sort Connection on lines of opposite orientations, and the harmonics sent to
# ONELAB with Format ValueOnly (see print_lines.pro)
getdp_test(NAME print_lines GMSH "print_lines.geo -1"
           GETDP "print_lines.pro -msh print_lines.msh -solve R \
                  -onelab print_lines.onelab"
           EXTRA_FILES print_lines.onelab)

# on several ranks, an Integral of Type Global printed at a point outside the
# mesh, and a quantity integrated over a support in a Print with SingleProcess
# (they did not end; see print_integral.pro)
getdp_test(NAME print_integral_outside GMSH "on_positive_side.geo -2"
           GETDP "print_integral.pro -msh on_positive_side.msh -solve Steps \
                  -pos Outside")
getdp_test(NAME print_integral_single GMSH "on_positive_side.geo -2"
           GETDP "print_integral.pro -msh on_positive_side.msh -solve Steps \
                  -pos Single")

# a Print with an Order and NoMesh (done with Depth, in a list-based view) has
# the elements of all the ranks (see print_stored.pro)
getdp_test(NAME print_order_no_mesh GMSH "on_positive_side.geo -2"
           GETDP "print_stored.pro -msh on_positive_side.msh -solve Steps \
                  -pos WithoutMesh")

# HarmonicToTime in mesh-based views at two frequencies set by SetFrequency:
# the instants of each view span a period of its own frequency, also in a
# smoothed view of the two steps (see harmonic_to_time.pro)
getdp_test(NAME harmonic_to_time GMSH "harmonic_to_time.geo -2"
           GETDP "harmonic_to_time.pro -msh harmonic_to_time.msh -solve R")

# SurfaceArea[] and GetVolume[] (#224, #225): the measure of curved
# second-order elements, of the current region or of a list of regions (see
# measure.pro); the meshes are partitioned, so that with MPI each rank only
# reads its part and the measures are summed over the ranks
getdp_test(NAME measure GMSH "measure.geo -3 -setnumber Shape 1 -part 3"
           GETDP "measure.pro -msh measure.msh -setnumber Shape 1 -solve Check")

# powers and Legendre polynomials across a foil winding, used as basis
# functions (see foil_winding.pro)
getdp_test(NAME foil_winding GMSH "foil_winding.geo -2"
           GETDP "foil_winding.pro -msh foil_winding.msh -solve Check")

# second-order edge and nodal elements on the pyramids of a second-order mesh,
# which must give a linear field and a quadratic function exactly (#227, see
# pyramids.pro)
getdp_test(NAME pyramids GMSH "pyramids.geo -3 -order 2"
           GETDP "pyramids.pro -msh pyramids.msh -solve MagSta_a"
                 "pyramids.pro -msh pyramids.msh -solve Projection")

# solutions added and removed between two solves (#226): CreateSolution and
# RemoveLastSolution in a time loop (see create_solution.pro)
getdp_test(NAME create_solution GMSH "create_solution.geo -1"
           GETDP "create_solution.pro -msh create_solution.msh -solve Check -setnumber Variant 3")

# the values per region of a post-processing (Print OnRegion and OnGlobal),
# with Integral and Term values, in any order (see post_regions.pro)
getdp_test(NAME post_regions GMSH "post_regions.geo -2"
           GETDP "post_regions.pro -msh post_regions.msh -solve Check")

# TimeValue and TimeInterval when only some time steps are saved, and a time
# that is a sum of many time steps (#229, see post_time_value.pro)
getdp_test(NAME post_time_value GMSH "post_time_value.geo -1"
           GETDP "post_time_value.pro -solve Run"
                 "post_time_value.pro -solve Check -restart")

# InitSolution called again with Init constraints (#238): a transient computed
# twice, Init values updated by UpdateConstraint, InitSolution then
# InitSolution1 (see init_solution_again.pro)
getdp_test(NAME init_solution_again GMSH "init_solution_again.geo -1"
           GETDP "init_solution_again.pro -solve Again"
                 "init_solution_again.pro -solve Updated"
                 "init_solution_again.pro -setnumber Two 1 -solve Both")

# StoreInVariable and StoreInRegister with Format RegionValue, with and
# without a file (#234), checked by all the ranks (see store_region_value.pro)
getdp_test(NAME store_region_value GMSH "store_region_value.geo -1"
           GETDP "store_region_value.pro -msh store_region_value.msh -solve Check")

# Fourier transforms of a time history: the FourierTransform operation (into a
# complex system), and the FourierTransform and CosineTransform options of
# Print, checked against the exact transform of the imposed field (see
# fourier_transform.pro); the phases of the vanishing harmonics of the Prints
# are rounding noise, which is not compared in parallel
getdp_test(NAME fourier_transform GMSH "parallel.geo -2"
           GETDP "fourier_transform.pro -msh parallel.msh -solve FT -pos FT"
                 "fourier_transform.pro -setnumber CheckPrint 1"
           IGNORE ft_mean.txt ct_mean.txt)

if(HAVE_GMSH)
  # NewCoordinates: the mesh with its nodes at the positions given by the view
  # of a Print, at the last of several time steps (see print_stored.pro)
  getdp_test(NAME print_new_coordinates GMSH "on_positive_side.geo -2"
             GETDP "print_stored.pro -msh on_positive_side.msh -solve Steps \
                    -pos Coordinates")

  # files in the formats GetDP and Gmsh (values at the nodes, and a field on
  # elements of order 2) that a second run reads, in text and with -bin (see
  # read_back.pro)
  getdp_test(NAME read_back GMSH "on_positive_side.geo -2 -order 2"
             GETDP "read_back.pro -msh on_positive_side.msh -solve Write"
                   "read_back.pro -msh on_positive_side.msh -solve Check")
  getdp_test(NAME read_back_bin NO_MPI GMSH "on_positive_side.geo -2 -order 2"
             GETDP "read_back.pro -msh on_positive_side.msh -solve Write -bin"
                   "read_back.pro -msh on_positive_side.msh -solve Check"
             IGNORE field.pos nodes.pos)

  # NewCoordinates on a part of the mesh (the other nodes are not moved), in a
  # mesh-based and in a list-based view, Print of a string with several
  # expressions, ValueName with several time steps, and -setlist with one value
  # (see print_options.pro)
  getdp_test(NAME print_options GMSH "on_positive_side.geo -2"
             GETDP "print_options.pro -msh on_positive_side.msh -setlist L 1 7 -solve Write"
                   "print_options.pro -msh new_coordinates.msh -setlist L 1 7 -solve Check")
  getdp_test(NAME print_options_list_based GMSH "on_positive_side.geo -2"
             GETDP "print_options.pro -msh on_positive_side.msh -setlist L 1 7 -solve Write -list-based"
                   "print_options.pro -msh new_coordinates.msh -setlist L 1 7 -solve Check")

  # Print with Order: a field exported on Lagrange elements of a given order
  # (in a mesh made on the fly) and read back by Gmsh; Depth on the same
  # elements, and the field given on the elements of the mesh with an
  # interpolation scheme (see print_order.pro)
  getdp_test(NAME print_order GMSH "${cube} 4"
             GETDP "print_order.pro -msh legendre.msh -solve Check")

  # StoreInMeshBasedField: a field stored in a mesh-based Gmsh view and read
  # back, by each rank on the elements of its mesh partition in parallel (see
  # mesh_based_field.pro)
  getdp_test(NAME mesh_based_field GMSH "${cube} 3"
             GETDP "mesh_based_field.pro -msh legendre.msh -solve Check")

  # Field[] on several fields (#233): the average of their values, as
  # ScalarField (see field_several_views.pro)
  getdp_test(NAME field_several_views GMSH "field_several_views.geo -1"
             GETDP "field_several_views.pro -msh field_several_views.msh -solve Check")
endif()

# MaxOverTime and FourierSteinmetz with the solutions at the bounds of their
# interval, the file names of AppendExpressionToFileName $Time and
# AppendTimeStepToFileName, a support of elements (q[ElementsOf[...]]) that
# leaves the quantity as it is, TimeValue and TimeStep without solution, and
# OnRegion NodesOf with Format NodeTable and GmshParsed (see
# post_steps_supports.pro)
getdp_test(NAME post_steps_supports GMSH "on_positive_side.geo -2"
           GETDP "post_steps_supports.pro -msh on_positive_side.msh -solve Run \
                  -pos Intervals"
                 "post_steps_supports.pro -msh on_positive_side.msh \
                  -solve Check -restart")

# the evaluation at a point on a line along z and on a surface in the plane
# y = 0 (see point_search_embedded.pro)
getdp_test(NAME point_search_line GMSH "point_search_embedded.geo -1"
           GETDP "point_search_embedded.pro -solve R")
getdp_test(NAME point_search_plane
           GMSH "point_search_embedded.geo -setnumber Shape 1 -2"
           GETDP "point_search_embedded.pro -setnumber Shape 1 -solve R")

# 5. Solvers

# EigenSolve: the first modes of the Laplacian on the unit square, checked in
# the run and from the .res file, where each eigenvector stores its eigenvalue
# apart from its time (see eigen_solve.pro); with the default eigensolver
# (SLEPc if available) and with Arpack (-arpack, or by default without SLEPc),
# which does not run with MPI (it needs all the values on each rank)
function(eigen_test name opts)
  getdp_test(NAME ${name} GMSH "parallel.geo -2"
             GETDP "eigen_solve.pro -msh parallel.msh -solve Eigen ${opts}"
                   "eigen_solve.pro -msh parallel.msh -solve FromRes" ${ARGN})
endfunction()
if(HAVE_SLEPC)
  eigen_test(eigen_solve "")
  # (stopped by its largest number of iterations, before the 40 modes that are
  # asked: those that converged are kept)
  eigen_test(eigen_solve_max_it "-eps_nev 40 -eps_max_it 1"
             EXPECT "only the converged eigenpairs are kept")
  # EigenSolve of a complex system after MPI_SetCommSelf, with another number
  # of eigenvalues on each rank (see eigen_comm_self.pro)
  getdp_test(NAME eigen_comm_self GMSH "post_regions.geo -2"
             GETDP "eigen_comm_self.pro -msh post_regions.msh -solve Eigen")
elseif(HAVE_ARPACK)
  eigen_test(eigen_solve "" NO_MPI)
endif()
if(HAVE_SLEPC AND HAVE_ARPACK)
  eigen_test(eigen_solve_arpack "-arpack" NO_MPI)
endif()

# EigenSolve of a polynomial eigenvalue problem of degree 4 without the terms
# of order 1 and 3 (SLEPc PEP, with empty matrices), whose eigenvalues are
# checked against those known from the eigenvalues of the linear problem (see
# eigen_solve_polynomial.pro). Its quadratic and rational problems (resolutions
# Quadratic and RationalFunction) are not run: the photonics tutorials P04 and
# P25 solve such problems (see above)
if(HAVE_SLEPC)
  getdp_test(NAME eigen_solve_quartic GMSH "parallel.geo -2"
             GETDP "eigen_solve_polynomial.pro -msh parallel.msh -solve Quartic"
             REQUIRES "complex arithmetic")
endif()

# EigenSolve: Arpack on a real system (Type Real), a second EigenSolve on the
# same system, which must keep the eigenvectors of the first (see
# eigen_solve.pro), the constant terms of a rational problem (see
# eigen_solve_polynomial.pro) and the scaling of the eigenvectors of a complex
# system, the same with PETSc in real and in complex arithmetic (see
# eigen_scaling.pro)
if(HAVE_ARPACK)
  getdp_test(NAME eigen_solve_arpack_real NO_MPI GMSH "parallel.geo -2"
             GETDP "eigen_solve.pro -msh parallel.msh -solve EigenReal -arpack")
endif()
if(HAVE_SLEPC)
  getdp_test(NAME eigen_solve_twice GMSH "parallel.geo -2"
             GETDP "eigen_solve.pro -msh parallel.msh -solve Twice")
  getdp_test(NAME eigen_solve_rational_constant GMSH "parallel.geo -2"
             GETDP "eigen_solve_polynomial.pro -msh parallel.msh \
                    -solve RationalConstant"
             REQUIRES "complex arithmetic")
  getdp_test(NAME eigen_scaling GMSH "parallel.geo -2 -clscale 4"
             GETDP "eigen_scaling.pro -msh parallel.msh -solve Eigen")
endif()

# the line search of IterativeLoopAdvanced (LineSearch): Newton's method on
# atan(u) = 0 from u = 2 diverges without it and converges with it (see
# line_search.pro)
getdp_test(NAME line_search GMSH "line_search.geo -1"
           GETDP "line_search.pro -solve Newton")
# ... and the loop stops when no factor decreases the residual
# (line_search_fail.pro)
getdp_test(NAME line_search_fail GMSH "line_search.geo -1"
           GETDP "line_search_fail.pro -msh line_search.msh -solve Newton")

# the electric field of a thin wire above the ground (its image, Symmetry 1),
# with the analytic integration of the thin-wire kernel, for two radii (see
# thin_wire.pro)
getdp_test(NAME thin_wire GMSH "thin_wire.geo -1"
           GETDP "thin_wire.pro -msh thin_wire.msh -solve R"
                 "thin_wire.pro -msh thin_wire.msh -solve R -setnumber radius 0.155")

# lines in SurSphShell and SurRectShell: lengths and integrals of the mapped
# lines (see surface_shell.pro)
getdp_test(NAME surface_shell GMSH "surface_shell.geo -1"
           GETDP "surface_shell.pro -msh surface_shell.msh -solve R")

# VolPlpdX and VolAxiPlpdX: measures of a mapped strip (see
# plane_parallel_shell.pro)
getdp_test(NAME plane_parallel_shell GMSH "plane_parallel_shell.geo -2"
           GETDP "plane_parallel_shell.pro -msh plane_parallel_shell.msh -solve R")

# NSxGradHelmholtz in 3D and 2D, against reference values (see
# nsx_grad_helmholtz.pro)
getdp_test(NAME nsx_grad_helmholtz GMSH "nsx_grad_helmholtz.geo -2"
           GETDP "nsx_grad_helmholtz.pro -msh nsx_grad_helmholtz.msh -solve R"
                 "nsx_grad_helmholtz.pro -msh nsx_grad_helmholtz.msh -solve R -setnumber Dim 2")

# IterativeTimeReduction: time steps reduced at a change of sign or of
# reference, with a Flag (see time_reduction.pro)
getdp_test(NAME time_reduction GMSH "time_reduction.geo -1"
           GETDP "time_reduction.pro -msh time_reduction.msh -solve R -setnumber Set 1"
                 "time_reduction.pro -msh time_reduction.msh -solve R -setnumber Set 2")

# MaxOverTime over all the solutions, the first one included (see
# max_over_time.pro)
getdp_test(NAME max_over_time GMSH "time_schemes.geo -1"
           GETDP "max_over_time.pro -msh time_schemes.msh -solve R")

# the times of the solutions of TimeLoopRungeKutta, SaveSolutions after
# SaveSolution with -split, and the last time of ResampleTime (see
# saved_times.pro)
getdp_test(NAME saved_times GMSH "time_schemes.geo -1"
           GETDP "saved_times.pro -msh time_schemes.msh -solve RungeKutta"
                 "saved_times.pro -msh time_schemes.msh -solve Split -split -bin"
                 "saved_times.pro -msh time_schemes.msh -pos Saved"
                 "saved_times.pro -msh time_schemes.msh -solve Steps -pos Resampled"
           REQUIRES "Gsl")

# $RelaxFac and $SolveJacAdaptFailed in nonlinear loops (see
# relaxation_factor.pro)
getdp_test(NAME relaxation_factor GMSH "time_schemes.geo -1"
           GETDP "relaxation_factor.pro -msh time_schemes.msh -solve R")

# CopyDegreesOfFreedom, with a fixed value that waits for a pre-resolution and
# has an associated unknown (see copy_dofs.pro)
getdp_test(NAME copy_dofs GMSH "time_reduction.geo -1"
           GETDP "copy_dofs.pro -msh time_reduction.msh -solve R")

# SaveSolutionWithEntityNum with a group that excludes entities: the file is
# read by a second run (see save_entity_num.pro)
getdp_test(NAME save_entity_num GMSH "save_entity_num.geo -1"
           GETDP "save_entity_num.pro -msh save_entity_num.msh -solve Save \
                  -name entity"
                 "save_entity_num.pro -msh save_entity_num.msh -solve Check")

# GenerateListOfRHS: its group, and the generations that follow (see
# generate_list_of_rhs.pro)
getdp_test(NAME generate_list_of_rhs GMSH "generate_list_of_rhs.geo -1"
           GETDP "generate_list_of_rhs.pro -msh generate_list_of_rhs.msh \
                  -solve R")

# SolveListOfRHS: all the right-hand sides at once, compared with the solution
# for each of them (see solve_list_of_rhs.pro)
getdp_test(NAME solve_list_of_rhs
           GMSH "helmholtz_ddm.geo -2 -o solve_list_of_rhs.msh"
           GETDP "solve_list_of_rhs.pro -msh solve_list_of_rhs.msh -solve R")

# IterativeTimeReduction that reaches NbrMaxIteration (see
# time_reduction_max.pro)
getdp_test(NAME time_reduction_max GMSH "time_reduction.geo -1"
           GETDP "time_reduction_max.pro -msh time_reduction.msh -solve R")

# ElementsOf with DisjointOf and OnOneSideOf, also of an empty group (see
# disjoint_of.pro)
getdp_test(NAME disjoint_of GMSH "disjoint_of.geo -2"
           GETDP "disjoint_of.pro -msh disjoint_of.msh -solve R")

# EdgesOf[..., ConnectedTo ...] (see edges_connected_to.pro)
getdp_test(NAME edges_connected_to GMSH "disjoint_of.geo -2"
           GETDP "edges_connected_to.pro -msh disjoint_of.msh -solve Check")

# BF_Volume and BF_VolumeZ on elements of order 2 (see bf_volume_order2.pro)
getdp_test(NAME bf_volume_order2 GMSH "bf_volume_order2.geo -3 -order 2"
           GETDP "bf_volume_order2.pro -msh bf_volume_order2.msh -solve R")

# the first order nodal functions of groups of nodes and of perpendicular edges
# on elements of order 2, with a periodic link (see first_order_nodes.pro)
getdp_test(NAME first_order_nodes
           GMSH "legendre.geo -2 -order 2 -setnumber dim 2 -setnumber shape 3 \
                 -setnumber per 2"
           GETDP "first_order_nodes.pro -msh legendre.msh -solve R")

# the second order facet functions of vectors, groups and perpendicular edges on
# prisms and pyramids, and with a periodic link; functions of groups of facets
# and edges, and the divergence of BF_Facet at the apex of a pyramid (see
# facet_functions.pro)
getdp_test(NAME facet_functions
           GMSH "facet_functions.geo -3"
                "legendre.geo -3 -setnumber dim 3 -setnumber shape 2 \
                 -setnumber per 1 -setnumber lc 0.5"
           GETDP "facet_functions.pro -msh facet_functions.msh -solve R"
                 "facet_functions.pro -msh legendre.msh -solve R \
                  -setnumber per 1")

# Normal[] on elements of order 2 (with 8 nodes for the quadrangles), 3 and 4
# (see normal_order.pro)
foreach(order 2 3 4)
  set(incomplete 0)
  if(order EQUAL 2)
    set(incomplete 1)
  endif()
  getdp_test(NAME normal_order_${order}
             GMSH "normal_order.geo -2 -order ${order} \
                   -setnumber Mesh.SecondOrderIncomplete ${incomplete}"
             GETDP "normal_order.pro -msh normal_order.msh -solve R")
endforeach()

# a binary mesh in the MSH 3 format with parametric coordinates (see
# msh3_parametric.pro)
getdp_test(NAME msh3_parametric
           GMSH "legendre.geo -3 -setnumber dim 3 -format msh3 -bin \
                 -setnumber Mesh.SaveParametric 1 -o msh3_parametric.msh"
           GETDP "msh3_parametric.pro -msh msh3_parametric.msh -solve R")

# an empty tree in the .pre file, followed by the edges of a second mesh (see
# pre_empty_group.pro)
getdp_test(NAME pre_empty_group
           GMSH "pre_empty_group.geo -2 -o pre_empty_group_a.msh"
                "pre_empty_group.geo -2 -setnumber lc 0.2 \
                 -o pre_empty_group_b.msh"
           GETDP "pre_empty_group.pro -msh pre_empty_group_a.msh -pre R -cal"
                 "pre_empty_group.pro -msh pre_empty_group_a.msh -pos P")

# a quantity whose function space only belongs to a system of a pre-resolution,
# in a term of the main formulation and without terms (see
# pre_resolution_space.pro)
getdp_test(NAME pre_resolution_space GMSH "pre_resolution_space.geo -2"
           GETDP "pre_resolution_space.pro -msh pre_resolution_space.msh -solve R_0"
                 "pre_resolution_space.pro -msh pre_resolution_space.msh -solve R_1")

# the imaginary part of an expression evaluated before the first operation on a
# complex system (see harmonics_before_system.pro)
getdp_test(NAME harmonics_before_system GMSH "time_schemes.geo -1"
           GETDP "harmonics_before_system.pro -msh time_schemes.msh -solve R")

# ReadSolution of several solutions followed by TimeLoopBDF of order 2 or
# TimeLoopNewmark, with a constraint with a TimeFunction (see
# read_solution_schemes.pro)
foreach(sch 0 1)
  set(cmd "read_solution_schemes.pro -msh read_solution_schemes.msh -solve R \
           -setnumber Sch ${sch}")
  getdp_test(NAME read_solution_schemes_${sch} NO_MPI
             GMSH "read_solution_schemes.geo -1"
             GETDP "${cmd}" "${cmd} -setnumber Stage 1 -name stage1"
                   "${cmd} -setnumber Stage 2 -res stage1.res")
endforeach()

# GenerateSeparate with a Dt[] or DtDt[] term on a region that some ranks do
# not have (see separate_dt.pro)
getdp_test(NAME separate_dt GMSH "separate_dt.geo -2"
           GETDP "separate_dt.pro -msh separate_dt.msh -solve R -setnumber dt 2"
                 "separate_dt.pro -msh separate_dt.msh -solve R -setnumber dt 3"
                 "separate_dt.pro -msh separate_dt.msh -solve R -setnumber dt 4")

# Prints appended to a Gmsh file at each time step, on a fixed and on a moving
# mesh, and a vector quantity that is not defined on all the elements printed
# (see print_append.pro)
getdp_test(NAME print_append NO_MPI GMSH "print_append.geo -2"
           GETDP "print_append.pro -msh print_append.msh -solve Fixed"
                 "print_append.pro -msh print_append.msh -solve Moving"
                 "print_append.pro -msh print_append.msh -solve Check")

# the Gauss quadratures with a 1/R singularity on triangles (see
# gauss_singular.pro)
getdp_test(NAME gauss_singular GMSH "gauss_singular.geo -2"
           GETDP "gauss_singular.pro -msh gauss_singular.msh -solve R")

# quadratures given by their degree, in the terms and in the Integration
# objects (see integration_degree.pro)
getdp_test(NAME integration_degree GMSH "integration_degree.geo -3"
           GETDP "integration_degree.pro -msh integration_degree.msh -solve R")

# integral quantities with the Laplace and BiotSavart kernels at two
# frequencies: the same at both (see integral_quantity_frequencies.pro)
getdp_test(NAME integral_quantity_frequencies
           GMSH "integral_quantity_table.geo -2"
           GETDP "integral_quantity_frequencies.pro \
                  -msh integral_quantity_table.msh -solve Fields -pos Fields"
                 "integral_quantity_frequencies.pro \
                  -msh integral_quantity_table.msh -solve Fields -pos Fields \
                  -no-integral-cache"
           REQUIRES "Multi-Harmonic")

# integral quantities of a given source computed from the table of the values
# of their expression at the points of the source, and with the geometry of
# the source kept, against the general way (#241, see
# integral_quantity_table.pro and biot_savart_coil.pro); the messages tell that
# the tables are used
set(expect)
foreach(q hT hK aT sT gT qT h hC hL)
  list(APPEND expect "Integral quantity '${q}': computed from the table")
endforeach()
getdp_test(NAME integral_quantity_table
           GMSH "integral_quantity_table.geo -2"
           GETDP "integral_quantity_table.pro -msh integral_quantity_table.msh -setnumber Cplx 1 -solve Run -v 99"
           EXPECT ${expect})
getdp_test(NAME biot_savart_coil GMSH "biot_savart_coil.geo -3"
           GETDP "biot_savart_coil.pro -msh biot_savart_coil.msh -solve Run -v 99"
           EXPECT "Integral quantity 'hT': computed from the table")

# ... of a source that changes and moves in time, against integrals computed
# without integral quantity, then all the time steps in one Print; the same
# quantity with and without Dof; nested integral quantities
# (integral_quantity_steps.pro)
getdp_test(NAME integral_quantity_steps GMSH "integral_quantity_table.geo -2"
           GETDP "integral_quantity_steps.pro -msh integral_quantity_table.msh -solve Run -v 99"
                 "integral_quantity_steps.pro -msh integral_quantity_table.msh -solve Steps -v 99"
           EXPECT "Integral quantity 'a': computed from the table")

# Prints at points on the interface between two regions, of quantities defined
# in one of them (#247, see interface_points.pro)
getdp_test(NAME interface_points GMSH "interface_points.geo -2"
           GETDP "interface_points.pro -msh interface_points.msh -solve Run")

# Values at points of elements that are in two physical groups: In ElementsOf,
# and at given coordinates (see points_in_groups.pro)
getdp_test(NAME points_in_groups GMSH "interface_points.geo -2"
           GETDP "points_in_groups.pro -msh interface_points.msh -solve Run")

# the points moved by the ChangeOfCoordinates option of Print, from the
# coordinates of the mesh at each time step (#242, see
# change_of_coordinates.pro)
getdp_test(NAME change_of_coordinates GMSH "post_integral_xyz.geo -2"
           GETDP "change_of_coordinates.pro -msh post_integral_xyz.msh -solve R")

# a linear solve that fails (a direct solver on a singular matrix) or does not
# converge (an iterative solver) is not an error: a warning, a negative
# $KSPConvergedReason, and the resolution goes on; with
# -getdp_fallback_direct, the solve is done again with a direct solver (see
# solver_failure.pro)
if(HAVE_PETSC)
  getdp_test(NAME solver_failure GMSH "solver_failure.geo -1"
             GETDP "solver_failure.pro -solve Check"
                   "solver_failure.pro -solve Fallback")
endif()

# the electrostatic problem of tutorial 1 with a Cholesky factorization by
# MUMPS of a matrix declared symmetric positive definite (-getdp_mat_spd: no
# pivoting): the results of tutorial_01a
if(HAVE_PETSC)
  getdp_test(NAME tutorial_01spd DIR tutorials/01-Electrostatics BINARY
             GMSH "microstrip.geo -3 -bin"
             GETDP "microstrip.pro -solve \#1 -pos \#1 -pc_type cholesky \
                    -pc_factor_mat_solver_type mumps -getdp_mat_spd"
             REQUIRES "MUMPS")
endif()

# a quantity without terms: only the Dofs fixed by its constraints, also with
# UpdateConstraint and with rank-local Dofs (see no_terms.pro)
getdp_test(NAME no_terms GMSH "no_terms.geo -2"
           GETDP "no_terms.pro -msh no_terms.msh -setnumber Variant 3 \
                  -setnumber WithUpdate 1 -solve R -pos P")

# relative paths in a model included from another directory: the files that it
# writes are relative to the main file, and those it reads to its own directory,
# with the main file run from its parent directory (see relative_paths.pro; the
# files are copied in the directories of the test)
getdp_test(NAME relative_paths GMSH "parallel.geo -2"
           GETDP "relative_paths/main.pro -msh parallel.msh -solve Poisson \
                  -pos Map"
           EXTRA_FILES relative_paths.pro=relative_paths/main.pro
                       relative_paths_model.pro=relative_paths/inc/model.pro
                       relative_paths_table.tab=relative_paths/inc/table.tab)

# a static (real) field read in a harmonic (complex) formulation, with the cast
# <a_dc>[...] (see dc_bias.pro)
getdp_test(NAME dc_bias GMSH "dc_bias.geo -2"
           GETDP "dc_bias.pro -msh dc_bias.msh -solve DC_AC -pos Check_DC \
                  Check_AC -setnumber Cast 1")

# GenerateGroup and GenerateGroupCumulative with a time derivative in one of
# the groups only: the same solution whichever group is generated first (see
# generate_groups.pro)
getdp_test(NAME generate_groups GMSH "time_schemes.geo -1"
           GETDP "generate_groups.pro -msh time_schemes.msh -solve Check")

# GenerateGroup after a GenerateOnly: the terms of the blocks that are kept at
# the previous time step (#207, see generate_only_group.pro)
getdp_test(NAME generate_only_group GMSH "time_schemes.geo -1"
           GETDP "generate_only_group.pro -msh time_schemes.msh -solve Check")

# GenerateSeparate and Update of two systems of different sizes (see
# update_two_systems.pro)
getdp_test(NAME update_two_systems GMSH "time_schemes.geo -1"
           GETDP "update_two_systems.pro -msh time_schemes.msh -solve Check")

# The time loops (TimeLoopTheta, TimeLoopMidpoint, TimeLoopNewmark,
# TimeLoopAdaptive, also with constant time steps, TimeLoopRungeKutta,
# TimeLoopBDF) on nonlinear and linear ordinary
# differential equations and on a circuit, with the different ways of
# generating and solving the systems (Newton and Picard iterations, built-in or
# written by hand, SolveNL, GenerateOnly, GenerateCumulative, GenerateGroup,
# GenerateSeparate and Update, GenerateRHS), and of controlling the time steps
# (rejected time steps computed again with the same or with smaller time steps,
# with or without RemoveLastSolution, variable time steps, two time loops, a
# restart): each run checks its error, of second order (but where it is not
# expected), and that the solutions of the same time steps are the same; and a
# circuit with algebraic rows written in several ways, and constraints with a
# time function after a restart (see time_schemes.pro). Each test runs several
# cases, whose solutions are appended to u.txt.
function(time_schemes_test name)
  set(cmds)
  foreach(c ${ARGN})
    list(APPEND cmds "time_schemes.pro -msh time_schemes.msh ${c}")
  endforeach()
  getdp_test(NAME time_schemes_${name} GMSH "time_schemes.geo -1"
             GETDP ${cmds})
endfunction()
time_schemes_test(theta
  "-solve Ode"
  "-solve Ode -setnumber Problem 1"
  "-solve Ode -setnumber Problem 2"
  "-solve Ode -setnumber Problem 3"
  "-solve Ode -setnumber Problem 1 -setnumber Algorithm 11"
  "-solve Ode -setnumber Problem 1 -setnumber Algorithm 12")
# (SetExtrapolationOrder of 3 or more: the solutions that it needs are kept)
time_schemes_test(extrapolation
  "-solve Ode -setnumber Steps 8 -setnumber EO 3"
  "-solve Ode -setnumber Steps 8 -setnumber EO 3 -setnumber Scheme 2"
  "-solve Ode -setnumber Steps 8 -setnumber EO 8 -setnumber Scheme 6")
time_schemes_test(theta_algorithms
  "-solve Ode -setnumber Algorithm 1"
  "-solve Ode -setnumber Algorithm 2"
  "-solve Ode -setnumber Algorithm 3"
  "-solve Ode -setnumber Algorithm 4"
  "-solve Ode -setnumber Algorithm 5"
  "-solve Ode -setnumber Algorithm 7"
  "-solve Ode -setnumber Algorithm 8"
  "-solve Ode -setnumber Algorithm 9"
  "-solve Ode -setnumber Algorithm 10")
time_schemes_test(theta_steps
  "-solve Ode -setnumber Steps 1"
  "-solve Ode -setnumber Steps 2"
  "-solve Ode -setnumber Steps 3"
  "-solve Ode -setnumber Steps 4"
  "-solve Ode -setnumber Steps 5"
  "-solve Ode -setnumber Steps 6"
  "-solve Ode -setnumber Steps 7"
  "-solve Ode -setnumber Steps 8 -setnumber Stage 1"
  "-solve Ode -setnumber Steps 8 -setnumber Stage 2 -restart -res time_schemes.res")
time_schemes_test(theta_rejections
  "-solve Ode -setnumber Problem 2 -setnumber Steps 2"
  "-solve Ode -setnumber Problem 2 -setnumber Steps 3"
  "-solve Ode -setnumber Problem 2 -setnumber Steps 4"
  "-solve Ode -setnumber Problem 2 -setnumber Steps 8 -setnumber Stage 1"
  "-solve Ode -setnumber Problem 2 -setnumber Steps 8 -setnumber Stage 2 -restart -res time_schemes.res"
  "-solve Ode -setnumber Algorithm 7 -setnumber Steps 2"
  "-solve Ode -setnumber Algorithm 8 -setnumber Steps 2"
  "-solve Ode -setnumber Algorithm 9 -setnumber Steps 3"
  "-solve Ode -setnumber Algorithm 1 -setnumber Steps 2"
  "-solve Ode -setnumber Algorithm 3 -setnumber Steps 1"
  "-solve Ode -setnumber Problem 1 -setnumber Algorithm 11 -setnumber Steps 2")
time_schemes_test(midpoint
  "-solve Ode -setnumber Scheme 1"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 1"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 2"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 3"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 1 -setnumber Algorithm 11"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 1 -setnumber Algorithm 12"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 2 -setnumber Algorithm 2"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 3 -setnumber Algorithm 2")
time_schemes_test(midpoint_steps
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 1"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 2"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 3"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 4"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 5"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 6"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 7"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 8 -setnumber Stage 1"
  "-solve Ode -setnumber Scheme 1 -setnumber Steps 8 -setnumber Stage 2 -restart -res time_schemes.res"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 2 -setnumber Steps 2"
  "-solve Ode -setnumber Scheme 1 -setnumber Problem 2 -setnumber Steps 4"
  "-solve Ode -setnumber Scheme 1 -setnumber Algorithm 7 -setnumber Steps 2")
time_schemes_test(newmark
  "-solve Ode -setnumber Scheme 2"
  "-solve Ode -setnumber Scheme 2 -setnumber Problem 1"
  "-solve Ode -setnumber Scheme 2 -setnumber Problem 2"
  "-solve Ode -setnumber Scheme 2 -setnumber Problem 3"
  "-solve Ode -setnumber Scheme 2 -setnumber Problem 1 -setnumber Algorithm 11"
  "-solve Ode -setnumber Scheme 2 -setnumber Problem 1 -setnumber Algorithm 12"
  "-solve Ode -setnumber Scheme 2 -setnumber Problem 2 -setnumber Algorithm 2")
time_schemes_test(newmark_steps
  "-solve Ode -setnumber Scheme 2 -setnumber Steps 1"
  "-solve Ode -setnumber Scheme 2 -setnumber Steps 6"
  "-solve Ode -setnumber Scheme 2 -setnumber Steps 7"
  "-solve Ode -setnumber Scheme 2 -setnumber Steps 8 -setnumber Stage 1"
  "-solve Ode -setnumber Scheme 2 -setnumber Steps 8 -setnumber Stage 2 -restart -res time_schemes.res")
time_schemes_test(adaptive
  "-solve Ode -setnumber Scheme 3"
  "-solve Ode -setnumber Scheme 3 -setnumber Problem 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Problem 2"
  "-solve Ode -setnumber Scheme 3 -setnumber Problem 3"
  "-solve Ode -setnumber Scheme 3 -setnumber Algorithm 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Algorithm 2"
  "-solve Ode -setnumber Scheme 3 -setnumber Problem 2 -setnumber Algorithm 2"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 1 -setnumber Problem 2"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 2"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 2 -setnumber Problem 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 2 -setnumber Problem 2"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 2 -setnumber Problem 3"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 1 -setnumber Problem 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 1 -setnumber Problem 3"
  "-solve Ode -setnumber Scheme 3 -setnumber Problem 1 -setnumber Algorithm 11")
time_schemes_test(adaptive_algorithms
  "-solve Ode -setnumber Scheme 3 -setnumber Algorithm 7"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 1 -setnumber Algorithm 7"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 2 -setnumber Algorithm 7"
  "-solve Ode -setnumber Scheme 3 -setnumber Algorithm 8"
  "-solve Ode -setnumber Scheme 3 -setnumber Algorithm 9"
  "-solve Ode -setnumber Scheme 3 -setnumber Steps 8 -setnumber Stage 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Steps 8 -setnumber Stage 2 -restart -res time_schemes.res"
  "-solve Ode -setnumber Scheme 3 -setnumber AdaptiveFixed 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 1 -setnumber AdaptiveFixed 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 2 -setnumber AdaptiveFixed 1"
  "-solve Ode -setnumber Scheme 3 -setnumber Method 2 -setnumber Problem 2 -setnumber AdaptiveFixed 1")
time_schemes_test(euler
  "-solve Ode -setnumber Scheme 4"
  "-solve Ode -setnumber Scheme 4 -setnumber Problem 1"
  "-solve Ode -setnumber Scheme 4 -setnumber Problem 2"
  "-solve Ode -setnumber Scheme 4 -setnumber Problem 3"
  "-solve Ode -setnumber Scheme 4 -setnumber Algorithm 2"
  "-solve Ode -setnumber Scheme 4 -setnumber Problem 1 -setnumber Algorithm 11"
  "-solve Ode -setnumber Scheme 4 -setnumber Steps 2"
  "-solve Ode -setnumber Scheme 4 -setnumber Steps 4"
  "-solve Ode -setnumber Scheme 5 -setnumber Problem 1")
time_schemes_test(bdf
  "-solve Ode -setnumber Scheme 6"
  "-solve Ode -setnumber Scheme 6 -setnumber Problem 1"
  "-solve Ode -setnumber Scheme 6 -setnumber Problem 2"
  "-solve Ode -setnumber Scheme 6 -setnumber Problem 3"
  "-solve Ode -setnumber Scheme 6 -setnumber BDFOrder 1"
  "-solve Ode -setnumber Scheme 6 -setnumber BDFOrder 3"
  "-solve Ode -setnumber Scheme 6 -setnumber Problem 1 -setnumber Algorithm 12"
  "-solve Ode -setnumber Scheme 6 -setnumber Problem 2 -setnumber Algorithm 2"
  "-solve Ode -setnumber Scheme 6 -setnumber Problem 2 -setnumber Algorithm 7")
time_schemes_test(bdf_steps
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 1"
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 2"
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 3"
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 4"
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 6"
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 7"
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 8 -setnumber Stage 1"
  "-solve Ode -setnumber Scheme 6 -setnumber Steps 8 -setnumber Stage 2 -restart -res time_schemes.res"
  "-solve Ode -setnumber Scheme 6 -setnumber Problem 2 -setnumber Steps 2"
  "-solve Ode -setnumber Scheme 6 -setnumber Algorithm 7 -setnumber Steps 2"
  "-solve Ode -setnumber Scheme 6 -setnumber Algorithm 9 -setnumber Steps 3")
time_schemes_test(circuit_theta
  "-solve Circuit"
  "-solve Circuit -setnumber Source 1"
  "-solve Circuit -setnumber Rule 1"
  "-solve Circuit -setnumber Algorithm 1"
  "-solve Circuit -setnumber Algorithm 2"
  "-solve Circuit -setnumber Steps 1"
  "-solve Circuit -setnumber Steps 2"
  "-solve Circuit -setnumber Steps 3"
  "-solve Circuit -setnumber Steps 4"
  "-solve Circuit -setnumber Steps 8 -setnumber Stage 1"
  "-solve Circuit -setnumber Steps 8 -setnumber Stage 2 -restart -res time_schemes.res"
  "-solve Circuit -setnumber Algorithm 7"
  "-solve Circuit -setnumber Algorithm 7 -setnumber Steps 2")
time_schemes_test(circuit
  "-solve Circuit -setnumber Scheme 1"
  "-solve Circuit -setnumber Scheme 1 -setnumber Source 1"
  "-solve Circuit -setnumber Scheme 1 -setnumber Rule 1"
  "-solve Circuit -setnumber Scheme 1 -setnumber Rule 1 -setnumber Source 1"
  "-solve Circuit -setnumber Scheme 1 -setnumber Steps 2"
  "-solve Circuit -setnumber Scheme 3"
  "-solve Circuit -setnumber Scheme 4"
  "-solve Circuit -setnumber Scheme 1 -setnumber Algorithm 7"
  "-solve Circuit -setnumber Scheme 1 -setnumber Rule 1 -setnumber Algorithm 7"
  "-solve Circuit -setnumber Scheme 3 -setnumber Method 2 -setnumber Algorithm 7"
  "-solve Circuit -setnumber Scheme 6"
  "-solve Circuit -setnumber Scheme 6 -setnumber Source 1"
  "-solve Circuit -setnumber Scheme 6 -setnumber Algorithm 7"
  "-solve Circuit -setnumber Scheme 6 -setnumber Steps 2")
time_schemes_test(staggered
  "-solve Staggered"
  "-solve Staggered -setnumber Scheme 1")
time_schemes_test(rl
  "-solve RL"
  "-solve RL -setnumber RLVariant 1"
  "-solve RL -setnumber RLVariant 2"
  "-solve RL -setnumber RLVariant 3"
  "-solve RL -setnumber Scheme 6"
  "-solve RL -setnumber Scheme 6 -setnumber RLVariant 1"
  "-solve RL -setnumber Scheme 6 -setnumber RLVariant 3"
  "-solve Dirichlet"
  "-solve Dirichlet -setnumber Scheme 6"
  "-solve RL -setnumber Scheme 6 -setnumber Stage 1"
  "-solve RL -setnumber Scheme 6 -setnumber Stage 2 -restart -res time_schemes.res"
  "-solve Dirichlet -setnumber Scheme 6 -setnumber Stage 1"
  "-solve Dirichlet -setnumber Scheme 6 -setnumber Stage 2 -restart -res time_schemes.res")
if(HAVE_PETSC)
  time_schemes_test(snes
    "-solve Ode -setnumber Algorithm 6"
    "-solve Ode -setnumber Problem 2 -setnumber Algorithm 6"
    "-solve Ode -setnumber Scheme 1 -setnumber Algorithm 6"
    "-solve Ode -setnumber Scheme 2 -setnumber Algorithm 6"
  "-solve Ode -setnumber Scheme 6 -setnumber Algorithm 6")
endif()

if(HAVE_PETSC)
  # SolveNL (PETSc SNES) gives the solution of Solve on a linear problem, and
  # of Newton and of fixed point iterations (where the JacNL term is
  # discarded) on a nonlinear one (see solve_nl.pro)
  foreach(r Linear NonLinear Picard)
    getdp_test(NAME solve_nl_${r} GMSH "parallel.geo -2"
               GETDP "solve_nl.pro -msh parallel.msh -solve ${r} -pos ${r}")
  endforeach()
  # ... and without the JacNL term, with a Jacobian matrix assembled by finite
  # differences of the residual with a coloring (-snes_fd_color)
  getdp_test(NAME solve_nl_fd_color GMSH "parallel.geo -2"
             GETDP "solve_nl.pro -msh parallel.msh -solve NonLinear -pos NonLinear -setnumber NoJacNL 1 -snes_fd_color")

  # the fields of the PETSc preconditioner fieldsplit, which are the unknowns
  # of each basis function and global quantity, with the voltage or the charge
  # of the global equation imposed (see fieldsplit.pro)
  getdp_test(NAME fieldsplit GMSH "parallel.geo -2"
             GETDP "fieldsplit.pro -msh parallel.msh -setnumber charge 0 \
                    -solve FieldSplit -pos FieldSplit")
  getdp_test(NAME fieldsplit_charge GMSH "parallel.geo -2"
             GETDP "fieldsplit.pro -msh parallel.msh -setnumber charge 1 \
                    -solve FieldSplit -pos FieldSplit")

  # what a solver keeps from one solve to the next (see solver_state.pro): not
  # the tolerance of LinearSolverTolerance after the loop
  getdp_test(NAME solver_state_tolerance GMSH "ams_air.geo -3"
             GETDP "solver_state.pro -msh ams_air.msh -solve Tolerance \
                    -ksp_type gmres -pc_type jacobi")
endif()

# a tree gauge with periodic (c = 1) and anti-periodic (c = -1) Link
# constraints, built on the nodes identified with their copies (see
# tree_periodic.pro; in parallel the first rank builds it on the whole mesh)
foreach(c 1 -1)
  getdp_test(NAME tree_periodic_${c}
             GMSH "legendre.geo -3 -setnumber dim 3 -setnumber per 1 \
                   -setnumber lc 0.2"
             GETDP "tree_periodic.pro -msh legendre.msh -setnumber per 1 \
                    -setnumber c ${c} -solve R -pos P")
endforeach()

if(TEST_HYPRE)
  # the AMS preconditioner of hypre for edge elements, on the scaling
  # benchmark (see parallel_scaling below)
  set(ams "-ksp_type cg -pc_type hypre -pc_hypre_type ams -ksp_rtol 1e-10")
  getdp_test(NAME parallel_ams MPI_ONLY GMSH "scaling.geo -3 -setnumber N 6"
             GETDP "scaling.pro -setnumber Space 1 -solve Solve ${ams}")
  # AMS with periodic Link constraints along x and y (corners linked twice):
  # the discrete gradient merges the periodic copies of the nodes, otherwise CG
  # needs hundreds of iterations instead of about 20 (see ams_periodic.pro)
  getdp_test(NAME ams_periodic
             GMSH "legendre.geo -3 -setnumber dim 3 -setnumber per 2 \
                   -setnumber lc 0.1"
             GETDP "ams_periodic.pro -msh legendre.msh -setnumber per 2 \
                    -solve R -pos P ${ams} -ksp_max_it 60 \
                    -ksp_error_if_not_converged -getdp_ams_check")
  # the ungauged problem of tree_periodic.pro solved with AMS and brought back
  # to the gauge of the tree (-getdp_ams_tree_group), with the factors of the
  # periodic links: the same u2 as the gauged problem (test tree_periodic_*)
  getdp_test(NAME ams_tree_periodic
             GMSH "legendre.geo -3 -setnumber dim 3 -setnumber per 1 \
                   -setnumber lc 0.2"
             GETDP "tree_periodic.pro -msh legendre.msh -setnumber per 1 \
                    -setnumber c -1 -setnumber gauge 0 -setnumber eps 1e-9 \
                    -solve R -pos P ${ams} -ksp_rtol 1e-12 \
                    -getdp_ams_tree_group Tree")
  # magnetostatics without gauge, with a current that crosses the boundaries
  # where n x a = 0 (0: the whole boundary, 1: two separate planes), compared
  # with the exact solution (see ams_boundary.pro; 8-11 iterations)
  foreach(separate 0 1)
    getdp_test(NAME ams_boundary_${separate} GMSH "ams_boundary.geo -3"
               GETDP "ams_boundary.pro -msh ams_boundary.msh -solve MagSta \
                      -setnumber Separate ${separate} -getdp_solver auto \
                      -ksp_rtol 1e-10 -ksp_max_it 40 \
                      -ksp_error_if_not_converged")
  endforeach()
  # eddy currents without gauge and without conductivity in the air, with
  # -getdp_solver auto (see ams_air.pro): AMS is given the nodes of the air and
  # the coil, and the right-hand side is cleaned on their gradients and on that
  # of the floating block, on 1 to 3 ranks: a voltage imposed on the bar (1:
  # PRESB, 19-20 iterations), the current density of the coil (2: plain AMS,
  # 12-13), 7: a static solve before the time steps, whose preconditioner must
  # not be kept (-getdp_reuse_preconditioner), 8: PRESB with the cleaning asked
  # for with -getdp_ams_clean_rhs; and a solve with SetCommSelf on the first
  # rank only, under mpirun (ams_air_self.pro; with -cpu, whose times are those
  # of the operations of all the ranks)
  function(ams_air_test name opts)
    getdp_test(NAME ams_air_${name} GMSH "ams_air.geo -3" ${ARGN}
               GETDP "ams_air.pro -msh ams_air.msh ${opts} -getdp_solver auto \
                      -ksp_rtol 1e-10 -ksp_max_it 40 \
                      -ksp_error_if_not_converged")
  endfunction()
  # (1: the smallest components of b, 1e-4 times the largest, only agree to
  # 1.4e-6 with the reference, made with BoomerAMG on the nodal unknowns)
  ams_air_test(1 "-setnumber Source 0 -solve Harmonic -pos Map"
               REFERENCE_TOLERANCE 1e-5)
  ams_air_test(2 "-setnumber Source 1 -solve Transient -pos Map")
  ams_air_test(7 "-setnumber Source 1 -solve StaticTransient -pos Map \
                  -getdp_reuse_preconditioner 2")
  ams_air_test(8 "-setnumber Source 1 -solve Harmonic -pos Map \
                  -getdp_ams_clean_rhs")
  # 9: two frequencies, for which -getdp_solver auto keeps the direct solver
  # (AMS would only have the discrete gradient of one harmonic), with a
  # conductivity in the air (the matrix is otherwise singular, and the direct
  # solver gives a solution that depends on the number of ranks; the smallest
  # component of b, 1e-5 times the largest, agrees to 1e-4 between the ranks,
  # and with other versions of MUMPS)
  ams_air_test(9 "-setnumber Source 1 -setnumber Frequencies 2 \
                  -setnumber SigmaAir 1 -solve Harmonic -pos Map"
               REQUIRES "Multi-Harmonic" EXPECT "keeps the direct solver"
               MPI_TOLERANCE 1e-4 REFERENCE_TOLERANCE 1e-4)
  # 10, 11: two separate planes where n x a = 0, that no conductor joins (AMS
  # does not converge if the right-hand side is not cleaned on them)
  ams_air_test(10 "-setnumber Source 1 -setnumber Separate 1 -solve Transient \
                   -pos Map")
  ams_air_test(11 "-setnumber Source 1 -setnumber Separate 1 -solve Harmonic \
                   -pos Map")
  # what a solver keeps from one solve to the next (see solver_state.pro):
  # with -getdp_solver auto, not the options of the fields of the previous
  # system
  getdp_test(NAME solver_state_systems GMSH "ams_air.geo -3"
             GETDP "solver_state.pro -msh ams_air.msh -solve Systems")
  getdp_test(NAME ams_air_self MPI_ONLY GMSH "ams_air.geo -3"
             GETDP "ams_air_self.pro -msh ams_air.msh -setnumber Source 1 \
                    -solve Self -getdp_solver auto -cpu")
  # the same in BF_HcurlLegendreNoGrad of order 2 with -getdp_solver auto: AMS
  # on the Whitney functions, with the discrete gradient of the periodic
  # nodes, and SOR on the others (32 iterations, 65-68 on 2 and 3 ranks: on
  # this coarse mesh the links tie much of each rank to the others; with lc
  # 0.05, plain AMS takes 19-21 iterations on 1 to 8 ranks)
  if(HAVE_GMSH_HIERARCHICAL)
    getdp_test(NAME ams_periodic_legendre
               GMSH "legendre.geo -3 -setnumber dim 3 -setnumber per 2 \
                     -setnumber lc 0.1"
               GETDP "ams_periodic.pro -msh legendre.msh -setnumber per 2 \
                      -setnumber p 2 -solve R -pos P -getdp_solver auto \
                      -ksp_rtol 1e-10 -ksp_max_it 120 \
                      -ksp_error_if_not_converged -getdp_ams_check")
  endif()
endif()

# TimeLoopRungeKutta with a constraint that has a TimeFunction (see
# runge_kutta_constraint.pro)
getdp_test(NAME runge_kutta_constraint GMSH "read_solution_schemes.geo -1"
           GETDP "runge_kutta_constraint.pro -msh read_solution_schemes.msh -solve R")
# TimeLoopRungeKutta with SaveSolutions and -restart, the time steps of
# TimeLoopAdaptive (first step, breakpoints, maximum time step, tight
# tolerance at the first step, -restart) and Break in an IterativeLoop (see
# time_loop_controls.pro)
set(cmd "time_loop_controls.pro -msh time_schemes.msh")
getdp_test(NAME time_loop_controls GMSH "time_schemes.geo -1"
           GETDP "${cmd} -solve RungeKutta"
                 "${cmd} -pos Saved"
                 "${cmd} -solve RungeKutta -setnumber TEnd 0.5 -name stage1"
                 "${cmd} -solve RungeKutta -restart -res stage1.res"
                 "${cmd} -pos Saved -setnumber Stage 2"
                 "${cmd} -solve Adaptive -setnumber Check 1"
                 "${cmd} -solve Adaptive -setnumber Check 2"
                 "${cmd} -solve Adaptive -setnumber Check 3"
                 "${cmd} -solve Adaptive -setnumber Check 4"
                 "${cmd} -solve Adaptive -setnumber Check 5 -name stage1"
                 "${cmd} -solve Adaptive -setnumber Check 5 -setnumber TEnd 1.02 \
                  -restart -name stage1 -res stage1.res"
                 "${cmd} -solve BreakLoop")
# -no-pre-res: the processing and the post-processing in one run, with
# SaveSolutions, without the .pre and .res files
getdp_test(NAME no_pre_res GMSH "time_schemes.geo -1"
           GETDP "${cmd} -solve RungeKutta -pos Saved -no-pre-res")
# TimeLoopAdaptive when time steps give NaNs: the next try starts from the last
# accepted time step, with a criterion on a system or on a PostOperation, and
# with vectors that had NaNs (see time_loop_rejected.pro)
set(cmd "time_loop_rejected.pro -msh time_loop_rejected.msh -solve R")
getdp_test(NAME time_loop_rejected GMSH "time_loop_rejected.geo -1"
           GETDP "${cmd}"
                 "${cmd} -setnumber PostCriterion 1"
                 "${cmd} -setnumber AddByHand 1"
                 "${cmd} -setnumber PostCriterion 1 -setnumber AddByHand 1"
           EXPECT "No valid solution found")

# 6. Functions and scripting

# values of functions in a complex system: the product of a symmetric tensor
# by a tensor, no imaginary part left in the value of a real function, the
# derivative of the trilinear interpolation (see function_values.pro)
getdp_test(NAME function_values GMSH "time_schemes.geo -1"
           GETDP "function_values.pro -msh time_schemes.msh -solve Check")

# functions of two regions defined on lists of regions, and a declared
# function defined as another one (see function_definitions.pro)
getdp_test(NAME function_definitions GMSH "time_schemes.geo -1"
           GETDP "function_definitions.pro -msh time_schemes.msh -solve Check")

# nested strings, LinSpace with one point, Round at run time, a SubSpace
# appended to a function space and Exit[] (see parse_nested.pro)
getdp_test(NAME parse_nested GMSH "time_schemes.geo -1"
           GETDP "parse_nested.pro -msh time_schemes.msh -solve Check")

# the hysteresis models (energy-based, Jiles-Atherton) at given fields and
# past states (see hysteresis_functions.pro)
getdp_test(NAME hysteresis_functions GMSH "hysteresis_functions.geo -1"
           GETDP "hysteresis_functions.pro -msh hysteresis_functions.msh -solve R -setnumber Set 1"
                 "hysteresis_functions.pro -msh hysteresis_functions.msh -solve R -setnumber Set 2"
                 "hysteresis_functions.pro -msh hysteresis_functions.msh -solve R -setnumber Set 3"
                 "hysteresis_functions.pro -msh hysteresis_functions.msh -solve R -setnumber Set 4"
                 "hysteresis_functions.pro -msh hysteresis_functions.msh -solve R -setnumber Set 5"
                 "hysteresis_functions.pro -msh hysteresis_functions.msh -solve R -setnumber Set 6"
                 "hysteresis_functions.pro -msh hysteresis_functions.msh -solve R -setnumber Set 7"
           REQUIRES "Gsl")

# Bessel functions at 0, and of a complex argument in a real system (see
# bessel_functions.pro)
getdp_test(NAME bessel_functions GMSH "time_schemes.geo -1"
           GETDP "bessel_functions.pro -msh time_schemes.msh -solve R")

# Python scripts with a relative and an absolute path (see python_path.pro)
getdp_test(NAME python_path GMSH "time_schemes.geo -1"
           GETDP "./python_path.pro -msh time_schemes.msh -solve R"
           EXTRA_FILES python_path.py REQUIRES "Python")

# TanhC2, Im, Cart2Pol, SetCumulativeVariable, DyadGreenHom and
# AcousticFieldHardCylinder (see complex_functions.pro)
getdp_test(NAME complex_functions GMSH "time_schemes.geo -1"
           GETDP "complex_functions.pro -msh time_schemes.msh -solve R")

# the force functions of F_Misc.cpp, assembled (see force_functions.pro)
getdp_test(NAME force_functions GMSH "force_functions.geo -3"
           GETDP "force_functions.pro -msh force_functions.msh -solve R")

# the '%' of the formats and of the messages (#249, #250, see
# printf_percent.pro), with a '%' in the command line; and a command line longer
# than the messages, with -cpu
set(numbers)
foreach(i RANGE 1 60)
  string(APPEND numbers " -setnumber parameter_${i} ${i}")
endforeach()
getdp_test(NAME printf_percent GMSH "integral_local_quantity.geo -2"
           GETDP "printf_percent.pro -msh integral_local_quantity.msh -solve Run -setstring Name case%d%s%s%s"
                 "printf_percent.pro -msh integral_local_quantity.msh -solve Run -cpu ${numbers}"
           EXPECT "case%d%s%s%s" "Load = 150 %" "Done: 100%" "Share = 60 %"
                  "Done: 50% of the steps")

# ElementVol[] on quadrangles that are not parallelograms (see
# element_vol.pro)
getdp_test(NAME element_vol GMSH "group_all.geo -2"
           GETDP "element_vol.pro -msh group_all.msh -solve R")

# the analytic integration of Laplace[]{2D} at a node of the source line, and
# of Laplace[] and Helmholtz[] with BF_Node on a triangle (see
# analytic_green.pro)
getdp_test(NAME analytic_green GMSH "analytic_green.geo -2"
           GETDP "analytic_green.pro -msh analytic_green.msh -solve R")
# which is not available with BF_Node on a quadrangle: the runs must stop with
# this error (they pass if it is printed)
getdp_test(NAME analytic_green_quadrangle_laplace NO_MPI
           GMSH "analytic_green.geo -2"
           GETDP "analytic_green.pro -msh analytic_green.msh -solve R \
                  -setnumber Source 4 -setnumber Green 1")
getdp_test(NAME analytic_green_quadrangle_helmholtz NO_MPI
           GMSH "analytic_green.geo -2"
           GETDP "analytic_green.pro -msh analytic_green.msh -solve R \
                  -setnumber Source 4 -setnumber Green 2")
set_tests_properties(analytic_green_quadrangle_laplace PROPERTIES
  PASS_REGULAR_EXPRESSION "Laplace.. with BF_Node is not available on quad")
set_tests_properties(analytic_green_quadrangle_helmholtz PROPERTIES
  PASS_REGULAR_EXPRESSION "Helmholtz.. with BF_Node is not available on quad")
# Sqrt, Log and powers of the opposite of a real number, the incidence angle
# of AcousticFieldSoftCylinder and AcousticFieldHardCylinder, and VirtualWork
# of a complex vector, in a complex system (see function_values_complex.pro)
getdp_test(NAME function_values_complex GMSH "time_schemes.geo -1"
           GETDP "function_values_complex.pro -msh time_schemes.msh -solve R")
# an exception in the code or in the script of Python[] is an error: the runs
# must stop with it (they pass if it is printed; see python_error.pro)
getdp_test(NAME python_error NO_MPI GMSH "time_schemes.geo -1"
           GETDP "python_error.pro -msh time_schemes.msh -solve R"
           REQUIRES "Python")
getdp_test(NAME python_error_script NO_MPI GMSH "time_schemes.geo -1"
           GETDP "python_error.pro -msh time_schemes.msh -solve R \
                  -setnumber Script 1"
           EXTRA_FILES python_error.py REQUIRES "Python")
set_tests_properties(python_error python_error_script PROPERTIES
  PASS_REGULAR_EXPRESSION "Error +: [^\n]*Python error in")

# the functions of the power law of superconductors (see superconductor.pro)
getdp_test(NAME superconductor GMSH "time_schemes.geo -1"
           GETDP "superconductor.pro -msh time_schemes.msh -solve R")

# the features that no other test uses: WithConstant in a tree of edges,
# Collocation, NormalG, DyadicProduct, QuadraturePointValue, ValueFromFile,
# ReadTable with a value in the name of the file, GetRank, and the lists of
# CopySolution, ... with SendToServer (see small_features.pro)
getdp_test(NAME small_features GMSH "small_features.geo -3"
           GETDP "small_features.pro -msh small_features.msh -solve Check")

# Include of a string variable without ';', ranges and For loops with a
# fractional step, '-=' on groups, For and Call in parsed strings, '%%' in
# Sprintf, a constraint Type given after its Case, and a group defined again
# as the support of an integral (see parser_scripting.pro)
getdp_test(NAME parser_scripting GMSH "time_schemes.geo -1"
           GETDP "parser_scripting.pro -msh time_schemes.msh -solve Check")

# operands that crashed: StrSub outside the string, dJn and dYn with a negative
# order (see bad_operands.pro)
getdp_test(NAME bad_operands NO_MPI GMSH "time_schemes.geo -1"
           GETDP "bad_operands.pro -msh time_schemes.msh -solve R")
# and those that must stop with an error (the runs pass if it is printed): a
# number used as a list of strings, a modulo by zero in a constant expression
# and at run time, a time derivative without any solution, an overflow of
# JnComplex and of KnComplex
foreach(which 1 2 3 4 5 6)
  getdp_test(NAME bad_operands_error_${which} NO_MPI
             GMSH "time_schemes.geo -1"
             GETDP "bad_operands.pro -msh time_schemes.msh -solve R \
                    -setnumber Which ${which}")
endforeach()
set_tests_properties(bad_operands_error_1 PROPERTIES
  PASS_REGULAR_EXPRESSION "String Constant needed: n")
set_tests_properties(bad_operands_error_2 bad_operands_error_3 PROPERTIES
  PASS_REGULAR_EXPRESSION "Error +: [^\n]*Division by zero")
set_tests_properties(bad_operands_error_4 PROPERTIES
  PASS_REGULAR_EXPRESSION "Time derivative .Dt. without any solution")
set_tests_properties(bad_operands_error_5 PROPERTIES
  PASS_REGULAR_EXPRESSION "Overflow in 'JnComplex'")
set_tests_properties(bad_operands_error_6 PROPERTIES
  PASS_REGULAR_EXPRESSION "Overflow in 'KnComplex'")

# 7. Parallel computing

# the exchange of run-time variables and of fields between the ranks
# (BroadcastVariables, GatherVariables, ScatterVariables, BroadcastFields),
# checked in the run (see broadcast.pro)
getdp_test(NAME broadcast GMSH "parallel.geo -2"
           GETDP "broadcast.pro -msh parallel.msh -solve Broadcast")

# a field that is printed by all the ranks and read back at once, with
# GmshRead, GmshMerge and GmshOpen and a value in the name of the file (see
# gmsh_read.pro)
if(HAVE_GMSH)
  getdp_test(NAME gmsh_read GMSH "gmsh_read.geo -2"
             GETDP "gmsh_read.pro -msh gmsh_read.msh -solve Check")
endif()

# The other tests are only run on several ranks (MPI_ONLY)

# what is done differently on several ranks (see parallel.pro):
# parallel_test(<name> "<options of getdp>")
function(parallel_test name opts)
  getdp_test(NAME parallel_${name} MPI_ONLY GMSH "parallel.geo -2"
             GETDP "parallel.pro ${opts}")
endfunction()
parallel_test(points "-solve Laplace -pos Points")
parallel_test(elements "-solve Laplace -pos Elements")
# Prints on the elements in other formats than mesh-based views, gathered on
# the first rank
parallel_test(formats "-solve Steps -pos Formats")
# operations done by a single process each (SingleProcess)
parallel_test(single_process "-solve Laplace -pos Single")
# fields stored by each process for its part of the mesh (StoreInField), used
# in the assembly of a second problem and in Prints
parallel_test(fields "-solve Fields -pos Fields")
parallel_test(transfer "-solve Transfer")
parallel_test(periodic "-solve Periodic -pos Periodic")
parallel_test(regions "-solve Laplace -pos Regions")
# all the Dofs on all the ranks
parallel_test(points_all_dofs "-solve Laplace -pos Points -all-dofs")

# what the ranks must share when each one has the Dofs and the mesh of its
# partition only: convergence criteria, tables, fields, run-time variables (see
# parallel_outputs.pro)
getdp_test(NAME parallel_outputs MPI_ONLY GMSH "parallel.geo -2"
           GETDP "parallel_outputs.pro -msh parallel.msh -solve Converge"
                 "parallel_outputs.pro -msh parallel.msh -solve FromTable"
                 "parallel_outputs.pro -msh parallel.msh -solve Fields"
                 "parallel_outputs.pro -msh parallel.msh -solve Variables \
                  -pos Variables"
           IGNORE parallel_outputs_parts.pos parallel_outputs_whole.pos)

# a system on a small region: some ranks have no Dofs (see parallel_small.pro)
getdp_test(NAME parallel_small MPI_ONLY GMSH "parallel_small.geo -2"
           GETDP "parallel_small.pro -solve Small -pos Small")

# a post-operation as the convergence criterion of a time loop and of a
# nonlinear iteration (see parallel_loop.pro)
getdp_test(NAME parallel_loop MPI_ONLY GMSH "parallel.geo -2"
           GETDP "parallel_loop.pro -msh parallel.msh -solve Loop -pos Loop")

# a pre-processing done by another run of getdp
getdp_test(NAME parallel_separate MPI_ONLY GMSH "parallel.geo -2"
           GETDP "parallel.pro -pre Laplace" "parallel.pro -cal -pos Points"
                 "parallel.pro -pos Elements")
# a mesh partitioned by Gmsh
getdp_test(NAME parallel_partitioned MPI_ONLY GMSH "parallel_partitioned.geo -"
           GETDP "parallel.pro -msh parallel_partitioned.msh -solve Laplace \
                  -pos Elements")
# each rank reads the mesh file of its partition
getdp_test(NAME parallel_part_files MPI_ONLY GMSH "parallel_part_files.geo -"
           GETDP "scaling.pro -msh parallel_part_files.msh \
                  -setnumber Space 1 -solve Solve")
# the same with a tree (the gauge of tutorial 10), which the ranks build
# together, the same as in serial, and which each rank reads from the .pre file
# in a later run
getdp_test(NAME parallel_part_files_tree MPI_ONLY DIR tutorials/10-Gauging
           GMSH "transfo.geo -3 -setnumber s 6 -bin"
                "transfo.msh -part 3 -part_split -part_ghosts \
                 -setnumber Mesh.PartitionSplitLocalBrep 1 -bin -save"
           GETDP "transfo.pro -solve \#1" "transfo.pro -pos \#1")

# terms on surface elements with the trace of the unknown of the volume, on a
# mesh that GetDP partitions itself: a rank needs the Dofs of the volume
# elements next to its surface elements, whatever their partition
getdp_test(NAME parallel_trace MPI_ONLY GMSH "parallel_trace.geo -3"
           GETDP "parallel_trace.pro -solve Surfaces -pos Surfaces")
# the search of the element of a point close to surfaces (see search.pro)
getdp_test(NAME parallel_search MPI_ONLY GMSH "search.geo -3"
           GETDP "search.pro -solve Laplace -pos Points")

# what makes all the ranks define all the Dofs: a quantity evaluated at given
# coordinates, an integral quantity, a moving band (with a nonlinear BH law: the
# Newton iterations of a time step after the band is meshed again, i.e. with a
# new nonzero pattern), and a mesh that moves along a sliding surface
getdp_test(NAME parallel_coordinates MPI_ONLY GMSH "parallel.geo -2"
           GETDP "parallel_all_dofs.pro -msh parallel.msh -solve Laplace \
                  -pos Mirror")
getdp_test(NAME integral_quantity MPI_ONLY GMSH "integral_quantity.geo -2"
           GETDP "integral_quantity.pro -solve MagSta_phi -pos phi")
getdp_test(NAME moving_band GMSH "moving_band.geo -2"
           GETDP "moving_band.pro -setnumber Flag_AnalysisType 1 \
                  -setnumber Flag_NL 1 -setnumber thetaMax_deg 4 \
                  -solve Analysis")
getdp_test(NAME sliding_surface MPI_ONLY GMSH "sliding_surface.geo -2"
           GETDP "sliding_surface.pro -setstring R_ QuasiStatic \
                  -setnumber NumStep 6 -solve QuasiStatic -pos \#1")

# the scaling benchmark, with the default direct solver (see
# utils/misc/scaling.py)
getdp_test(NAME parallel_scaling MPI_ONLY GMSH "scaling.geo -3 -setnumber N 6"
           GETDP "scaling.pro -solve Solve")

# node, edge, facet and element numbers above 2^31 (64-bit integers in GetDP,
# as in Gmsh), on meshes numbered from 2^31 - 1: the chained links of
# link_chain.pro (nodes), the tree and the periodic edges of tree_periodic.pro,
# the facets of facet_link.pro, and a pre-processing done by another run of
# getdp (the numbers in the .pre file, in binary)
set(big "-setnumber Mesh.FirstNodeTag 2147483647 \
         -setnumber Mesh.FirstElementTag 2147483647")
getdp_test(NAME big_numbers_nodes GMSH "link_chain.geo -3 ${big}"
           GETDP "link_chain.pro -solve Check")
getdp_test(NAME big_numbers_edges
           GMSH "legendre.geo -3 -setnumber dim 3 -setnumber per 1 \
                 -setnumber lc 0.2 ${big}"
           GETDP "tree_periodic.pro -msh legendre.msh -setnumber per 1 \
                  -setnumber c -1 -solve R -pos P")
getdp_test(NAME big_numbers_facets GMSH "facet_link.geo -3 ${big}"
           GETDP "facet_link.pro -solve Project -pos Check")
getdp_test(NAME big_numbers_separate MPI_ONLY GMSH "parallel.geo -2 ${big}"
           GETDP "parallel.pro -pre Laplace -bin" "parallel.pro -cal -bin"
                 "parallel.pro -pos Points" "parallel.pro -pos Elements")

# 8. Domain decomposition (only run on several ranks): the subdomains of the
# preconditioners are the mesh partitions with their overlap (gmsh -overlap,
# getdp -getdp_mesh_overlap). The 6 partitions of the meshes are merged for 2
# and 3 ranks, and the tests fail above a number of GMRES iterations.

# the meshes (not named like the files of the partitions of another mesh,
# e.g. parallel_2.msh) and the problems solved on them
set(overlap "-part 6 -overlap 1 -save_all")
set(square_msh "parallel.geo -2 ${overlap} -o parallel_overlap.msh")
set(cube_msh "scaling.geo -3 -setnumber N 6 ${overlap} -o scaling_overlap.msh")
set(helmholtz_msh "helmholtz_ddm.geo -2 ${overlap} -o helmholtz_ddm.msh")
set(maxwell_msh "maxwell_ddm.geo -3 -setnumber lc 0.1 ${overlap} \
                 -o maxwell_ddm.msh")
set(laplace "parallel.pro -msh parallel_overlap.msh")
set(edges "scaling.pro -msh scaling_overlap.msh -setnumber Space 1")
set(helmholtz "helmholtz_ddm.pro -msh helmholtz_ddm.msh -solve Helmholtz \
               -pos Helmholtz")
set(maxwell "maxwell_ddm.pro -msh maxwell_ddm.msh -solve Maxwell \
             -pos Maxwell")

# the solvers: restricted additive Schwarz (PCASM) and PCHPDDM, which adds a
# coarse space (GenEO), and the largest number of iterations ("${max_it} <n>")
set(gmres "-ksp_type gmres -ksp_rtol 1e-12 -getdp_mesh_overlap")
set(asm "-pc_type asm -sub_pc_type lu ${gmres}")
set(hpddm "-pc_type hpddm -hpddm_dir ${slepc_lib_dir}")
string(APPEND hpddm " -pc_hpddm_levels_1_sub_pc_type lu")
string(APPEND hpddm " -pc_hpddm_levels_1_eps_nev 10")
string(APPEND hpddm " -pc_hpddm_coarse_pc_type lu ${gmres}")
set(non_hermitian "-pc_hpddm_levels_1_eps_gen_non_hermitian")
set(max_it "-ksp_error_if_not_converged -ksp_max_it")

# PCASM with Dirichlet conditions, with periodic Link constraints (the
# subdomains follow the links), with all the Dofs on all the ranks, and with
# edge elements in 3D, where the mesh overlap needs far fewer iterations than
# the algebraic one (13-14 instead of 63-79)
getdp_test(NAME parallel_overlap MPI_ONLY GMSH "${square_msh}"
           GETDP "${laplace} -solve Laplace -pos Points ${asm}")
getdp_test(NAME parallel_overlap_periodic MPI_ONLY GMSH "${square_msh}"
           GETDP "${laplace} -solve Periodic -pos Periodic ${asm}")
getdp_test(NAME parallel_overlap_all_dofs MPI_ONLY GMSH "${square_msh}"
           GETDP "${laplace} -solve Periodic -pos Periodic -all-dofs ${asm}")
getdp_test(NAME parallel_overlap_edges MPI_ONLY GMSH "${cube_msh}"
           GETDP "${edges} -solve Solve ${asm} ${max_it} 30")
# the subdomains saved in the .pre file and read by a later run
getdp_test(NAME parallel_overlap_separate MPI_ONLY GMSH "${cube_msh}"
           GETDP "${edges} -pre Solve ${asm}"
                 "${edges} -cal ${asm} ${max_it} 30")

# the optimized restricted additive Schwarz method (ORAS) for the Helmholtz
# equation in two materials: the transmission conditions are terms of the
# formulation on the boundaries of the subdomains (SubdomainBoundary), with the
# wave number of the material of the subdomain along them; 30-32 iterations on
# 2 and 3 ranks instead of more than 400 without them
getdp_test(NAME helmholtz_oras MPI_ONLY GMSH "${helmholtz_msh}"
           GETDP "${helmholtz} ${asm} ${max_it} 60")
# with a second-order transmission condition, in the tangential derivatives on
# the boundaries of the subdomains (31-32 iterations)
getdp_test(NAME helmholtz_oras_order2 MPI_ONLY GMSH "${helmholtz_msh}"
           GETDP "${helmholtz} -setnumber TransmissionOrder 2 ${asm} \
                  ${max_it} 60")
# with a Pade condition, whose auxiliary unknowns are only in the local matrices
# (29-31 iterations), and with a PML in 3 layers of overlap (29 iterations)
set(layers_msh "helmholtz_ddm.geo -2 -part 6 -overlap 3 -save_all \
                -o helmholtz_layers.msh")
set(layers "helmholtz_ddm.pro -msh helmholtz_layers.msh -solve Helmholtz \
            -pos Helmholtz -setnumber Pml 1")
getdp_test(NAME helmholtz_oras_pade MPI_ONLY GMSH "${helmholtz_msh}"
           GETDP "${helmholtz} -setnumber NbrPade 4 ${asm} ${max_it} 40")
getdp_test(NAME helmholtz_oras_pml MPI_ONLY GMSH "${layers_msh}"
           GETDP "${layers} -setnumber PmlStart 0.02 ${asm} ${max_it} 40")
# with the auxiliary unknowns of the Pade condition on each straight part of
# the boundaries of the subdomains (SubdomainBoundary[..., WithConstant X]), on
# a structured mesh partitioned in 2 x 2 boxes, and the equations at the
# corners between the parts, which the subdomains have on 3 ranks (11 and 15
# iterations)
getdp_test(NAME helmholtz_oras_corners MPI_ONLY
           GMSH "helmholtz_ddm.geo -setnumber Boxes 2 -overlap 1 -save \
                 -save_all -o helmholtz_boxes.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_boxes.msh \
                  -solve Helmholtz -pos Helmholtz -setnumber NbrPade 4 \
                  -setnumber Corners 1 ${asm} ${max_it} 30")
# with a periodic Link constraint, which the auxiliary unknowns of the Pade
# condition follow (72-80 iterations, without restart of GMRES)
getdp_test(NAME helmholtz_oras_periodic MPI_ONLY
           GMSH "helmholtz_ddm.geo -2 -setnumber PeriodicY 1 ${overlap} \
                 -o helmholtz_periodic.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_periodic.msh \
                  -solve Helmholtz -pos Helmholtz -setnumber PeriodicY 1 \
                  -setnumber NbrPade 4 ${asm} -ksp_gmres_restart 200 \
                  ${max_it} 120")
# with several sources, solved together by the block GMRES of HPDDM (KSPHPDDM)
# (27 iterations; -ksp_type hpddm needs PETSc with HPDDM, as PCHPDDM)
if(TEST_HPDDM)
  getdp_test(NAME helmholtz_oras_list_of_rhs MPI_ONLY GMSH "${helmholtz_msh}"
             GETDP "solve_list_of_rhs.pro -msh helmholtz_ddm.msh -solve R \
                    ${asm} ${max_it} 60 -ksp_type hpddm -ksp_hpddm_type gmres \
                    -setnumber Tol 1e-5")
endif()
# the substructured optimized Schwarz method: the same terms, on the interfaces
# of the partitions without overlap (46 iterations on 3 ranks; 123 with the
# condition of first order)
set(substructured "-getdp_substructured -ksp_type gmres -ksp_rtol 1e-12")
getdp_test(NAME helmholtz_substructured MPI_ONLY
           GMSH "helmholtz_ddm.geo -2 -part 6 -save_all \
                 -o helmholtz_substructured.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_substructured.msh \
                  -solve Helmholtz -pos Helmholtz ${substructured} \
                  -setnumber TransmissionOrder 2 ${max_it} 80")
# with a Pade condition (39-43 iterations), and with a PML in the layers of the
# overlap (-getdp_mesh_overlap), which are then those of the transmission
# operator (29-33 iterations)
getdp_test(NAME helmholtz_substructured_pade MPI_ONLY
           GMSH "helmholtz_ddm.geo -2 -part 6 -save_all \
                 -o helmholtz_substructured.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_substructured.msh \
                  -solve Helmholtz -pos Helmholtz ${substructured} \
                  -setnumber NbrPade 4 ${max_it} 60")
getdp_test(NAME helmholtz_substructured_pml MPI_ONLY GMSH "${layers_msh}"
           GETDP "${layers} ${substructured} -getdp_mesh_overlap ${max_it} 45")
# the model HelmholtzDDMwithCrosspoints (Modave, Royer, Antoine and Geuzaine),
# with a smaller wave number: the fields of the transmission condition on each
# edge of 2 x 2 rectangles, one per rank, with the cross-point treatment (their
# condition at the end of an edge on another edge takes its data from the
# neighbor across that edge; 20 iterations); with the fields of the absorbing
# condition on the sides of the square too, as unknowns of the system, whose
# condition where an edge ends takes its data from the neighbor (18
# iterations); and the latter on 3 slabs, without cross-point (15 iterations)
set(crosspoints "-setnumber WAVENUMBER 6.283185307179586")
set(crosspoints_msh "helmholtz_crosspoints.geo ${crosspoints} -save -save_all \
                     -o helmholtz_crosspoints.msh")
set(crosspoints_pro "helmholtz_crosspoints.pro ${crosspoints} \
                     -msh helmholtz_crosspoints.msh -solve Helmholtz \
                     -pos Helmholtz ${substructured}")
getdp_test(NAME helmholtz_crosspoints MPI_ONLY RANKS 4
           GMSH "${crosspoints_msh} -setnumber Nx_DOM 2 -setnumber Ny_DOM 2"
           GETDP "${crosspoints_pro} ${max_it} 40")
getdp_test(NAME helmholtz_crosspoints_abc MPI_ONLY RANKS 4
           GMSH "${crosspoints_msh} -setnumber Nx_DOM 2 -setnumber Ny_DOM 2"
           GETDP "${crosspoints_pro} -setnumber nPadeABC 2 ${max_it} 40")
getdp_test(NAME helmholtz_crosspoints_slabs MPI_ONLY
           GMSH "${crosspoints_msh} -setnumber Nx_DOM 3 -setnumber Ny_DOM 1"
           GETDP "${crosspoints_pro} -setnumber nPadeABC 2 ${max_it} 40")
# with several sources, solved together, then one by one after GenerateRHS,
# which keeps the matrices of the subdomains (50-54 iterations each). The LU
# factorization of PETSc is for the run on one rank: the problem on the
# interfaces does not use -pc_type, and the solver that would take the place of
# the substructured one on several ranks fails with it.
getdp_test(NAME helmholtz_substructured_list_of_rhs MPI_ONLY
           GMSH "helmholtz_ddm.geo -2 -part 6 -save_all \
                 -o helmholtz_substructured.msh"
           GETDP "solve_list_of_rhs.pro -msh helmholtz_substructured.msh \
                  -solve R -setnumber NbrPade 2 ${substructured} \
                  -pc_type lu -pc_factor_mat_solver_type petsc ${max_it} 80")
# in 3D, where the ends of the interfaces on the boundary of the domain are
# lines (42-48 iterations)
getdp_test(NAME helmholtz_substructured_3d MPI_ONLY
           GMSH "helmholtz_ddm_3d.geo -3 -part 6 -save_all \
                 -o helmholtz_3d.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_3d.msh \
                  -solve Helmholtz -pos Helmholtz ${substructured} \
                  -setnumber k0 10 -setnumber NbrPade 4 ${max_it} 70")
# with a surface term of the system on an interface, which must count once
getdp_test(NAME helmholtz_substructured_sheet MPI_ONLY
           GMSH "helmholtz_ddm.geo -setnumber Sheet 1 -save -save_all \
                 -o helmholtz_sheet.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_sheet.msh \
                  -solve Helmholtz -pos Helmholtz ${substructured} \
                  -setnumber Sheet 1 -setnumber NbrPade 4 ${max_it} 150")
# the two methods with a number of partitions that is not a multiple of the
# number of ranks: they are merged, unevenly
getdp_test(NAME helmholtz_oras_uneven MPI_ONLY
           GMSH "helmholtz_ddm.geo -2 -part 5 -overlap 1 -save_all \
                 -o helmholtz_oras_uneven.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_oras_uneven.msh \
                  -solve Helmholtz -pos Helmholtz ${asm} ${max_it} 60")
getdp_test(NAME helmholtz_substructured_uneven MPI_ONLY
           GMSH "helmholtz_ddm.geo -2 -part 5 -save_all \
                 -o helmholtz_substructured_uneven.msh"
           GETDP "helmholtz_ddm.pro -msh helmholtz_substructured_uneven.msh \
                  -solve Helmholtz -pos Helmholtz ${substructured} \
                  -setnumber TransmissionOrder 2 ${max_it} 80")
# the two methods when each rank reads the mesh file of its partition (gmsh
# -part_split -part_ghosts), with the overlap and the boundary of its
# subdomain: it gets the elements around its overlap from the ranks of the
# neighboring partitions (the same mesh in one file is for the run without MPI)
set(part_files_whole "helmholtz_ddm.geo -2 -part 3 -overlap 1 -part_ghosts \
                      -save_all -o helmholtz_part_files.msh")
set(part_files_msh "helmholtz_ddm.geo -2 -part 3 -overlap 1 -part_split \
                    -part_ghosts -save_all -o helmholtz_part_files.msh")
set(part_files "helmholtz_ddm.pro -msh helmholtz_part_files.msh \
                -solve Helmholtz -pos Helmholtz")
getdp_test(NAME helmholtz_oras_part_files MPI_ONLY RANKS 3
           GMSH "${part_files_whole}" "${part_files_msh}"
           GETDP "${part_files} ${asm} ${max_it} 60")
getdp_test(NAME helmholtz_substructured_part_files MPI_ONLY RANKS 3
           GMSH "${part_files_whole}" "${part_files_msh}"
           GETDP "${part_files} ${substructured} \
                  -setnumber TransmissionOrder 2 ${max_it} 80")
# the same for the time-harmonic Maxwell equations with edge elements in 3D, the
# transmission condition being on the tangential trace of the electric field,
# on a coarser mesh than the default of maxwell_ddm.geo (26-37 iterations on 2
# and 3 ranks instead of 99-333)
getdp_test(NAME maxwell_oras MPI_ONLY GMSH "${maxwell_msh}"
           GETDP "${maxwell} ${asm} ${max_it} 50")
# with the condition of J.-F. Lee, with auxiliary unknowns on edges and nodes
# (24-35 iterations), and with the substructured solver (89 and 135 iterations on
# 2 and 3 ranks, more in real arithmetic)
set(lee "-setnumber Lee 1 -setnumber lc 0.1")
getdp_test(NAME maxwell_oras_lee MPI_ONLY GMSH "${maxwell_msh}"
           GETDP "${maxwell} ${lee} ${asm} ${max_it} 50")
getdp_test(NAME maxwell_substructured_lee MPI_ONLY
           GMSH "maxwell_ddm.geo -3 -setnumber lc 0.1 -part 6 -save_all \
                 -o maxwell_substructured.msh"
           GETDP "maxwell_ddm.pro -msh maxwell_substructured.msh \
                  -solve Maxwell -pos Maxwell ${lee} ${substructured} \
                  -ksp_gmres_restart 300 ${max_it} 300")

if(TEST_HPDDM)
  # PCHPDDM with the GenEO coarse space from the local Neumann matrices
  # assembled with the system, on the periodic problem (16 and 20 iterations
  # on 2 and 3 ranks, instead of 26 and 46 with PCASM; in serial, PCHPDDM is a
  # direct solver)
  getdp_test(NAME parallel_overlap_geneo MPI_ONLY GMSH "${square_msh}"
             GETDP "${laplace} -solve Periodic \
                    -pos Periodic ${hpddm} ${max_it} 24")
  # and with the ORAS local matrices on its first level (the coarse space,
  # from the Neumann matrices, hardly helps here: 32-36 iterations, instead of
  # 326 with the restricted ones, i.e. without transmission conditions)
  getdp_test(NAME helmholtz_oras_hpddm MPI_ONLY GMSH "${helmholtz_msh}"
             GETDP "${helmholtz} ${hpddm} ${non_hermitian} ${max_it} 60")
  # and with the auxiliary unknowns of a Pade condition (32 iterations)
  getdp_test(NAME helmholtz_oras_pade_hpddm MPI_ONLY GMSH "${helmholtz_msh}"
             GETDP "${helmholtz} -setnumber NbrPade 4 ${hpddm} \
                    ${non_hermitian} ${max_it} 40")
  # the GenEO eigenproblems with operators of their own, from terms of the
  # formulation kept apart from the system (MatrixIndex, SetSolverMatrix):
  # H-GenEO, the positive operator -Delta + k^2 on the right-hand side, with
  # the eigenvalues of smallest real part (31-34 iterations on 2 and 3
  # ranks), and Delta-GenEO, the Laplacian on both sides, which is singular
  # on the subdomains away from the absorbing boundary, hence the shift of
  # the eigensolver (42-56 iterations)
  getdp_test(NAME helmholtz_oras_hgeneo MPI_ONLY GMSH "${helmholtz_msh}"
             GETDP "${helmholtz} -setnumber GenEO 1 ${hpddm} ${non_hermitian} \
                    -pc_hpddm_levels_1_eps_target -1 \
                    -pc_hpddm_levels_1_eps_target_real ${max_it} 45")
  getdp_test(NAME helmholtz_oras_deltageneo MPI_ONLY GMSH "${helmholtz_msh}"
             GETDP "${helmholtz} -setnumber GenEO 2 ${hpddm} ${non_hermitian} \
                    -pc_hpddm_levels_1_eps_target -0.01 ${max_it} 70")
  # GenerateOnly: the local matrices of the blocks of the system are kept with
  # the blocks (the solutions with Generate and GenerateOnly must agree, in
  # the same 8 and 11 iterations)
  getdp_test(NAME generate_only_overlap MPI_ONLY GMSH "${square_msh}"
             GETDP "generate_only.pro -msh parallel_overlap.msh -solve Check \
                    -pos Check ${hpddm} ${max_it} 16")
endif()
