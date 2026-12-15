# GetDP tutorial 12: Cuts and cohomology

We consider an induction heating device: a coil fed by an alternating current
or voltage, around a conducting tube in which it induces currents. The eddy
current problem is solved in the frequency domain with two formulations, h-phi
and a-v. Both use a scalar potential that cannot be single-valued: the
magnetic scalar potential "phi" in the air around the conductors, where it must
jump by the current of each conductor, and the electric scalar potential "v"
in the conductors that close on themselves, where it must jump by their
voltage. These jumps take place on cuts, which bring one global basis function
per conductor, and the currents and voltages as global quantities.

The cuts are first drawn by hand, as surfaces, for a coil in the shape of a
ring. They are then computed by Gmsh, as sets of edges of the mesh, for the
same ring and for a helix whose terminals are on the boundary of the domain,
for which drawing them would be tedious. Both kinds of cuts give the same
results, and the two formulations give impedances of the coil that converge
from both sides when the mesh is refined.

The global function of a cut drawn by hand is written in two equivalent ways:
as a group of edges, like for a computed cut, and as the gradient of a group of
nodes on one side of the surface (with its trace on the skin of the conductors
for the h-phi formulation), which is the form of the papers that introduced
these functions:

 - P. Dular, C. Geuzaine and W. Legros, *A natural method for coupling
   magnetodynamic h-formulations and circuit equations*, IEEE Transactions on
   Magnetics 35(3), pp. 1626-1629, 1999.
 - P. Dular, F. Henrotte and W. Legros, *A general and natural method to define
   circuit relations associated with magnetic vector potential formulations*,
   IEEE Transactions on Magnetics 35(3), pp. 1630-1633, 1999.

## Features

 - Magneto-quasistatic h-phi formulation, with the magnetic scalar potential in
   the air
 - Cuts drawn by hand, with `ElementsOf[..., OnPositiveSideOf ...]` and
   `GroupsOfEdgesOf[..., InSupport ...]`
 - The same cuts with `BF_GradGroupOfNodes` on a transition layer, and basis
   functions in several parts that share a name
 - Cuts computed by Gmsh, with `Cohomology`
 - Currents and voltages of massive conductors with or without terminals, in
   the h-phi and a-v formulations
 - Pipes along a circle and along a spline, with meshes extruded in layers
   (`Extrude ... Using Wire` and `Extrude { Volume{...}; Layers{...}; }`)

See the comments in `induction.pro` and `induction.geo` for details.

## Running the tutorial

On the command line:
```
> gmsh induction.geo -3
> getdp induction.pro -solve Mag -pos Map
```
(add e.g. `-setnumber CoilType 1` to both commands for the helix, and
`-setnumber FormulationType 1` to the second one for the a-v formulation, or
`-setnumber CutFunction 1` for the second form of the cuts drawn by hand).

Interactively with Gmsh: open `induction.pro` with "File->Open", then press
"Run".
