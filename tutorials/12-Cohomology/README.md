# GetDP tutorial 12: Cuts and cohomology

We consider an induction heating device: a coil fed by an alternating current
or voltage, around a conducting tube in which it induces currents. The eddy
current problem is solved in the frequency domain with two formulations, h-phi
and a-v, which can be selected at runtime. Both use a scalar potential that
cannot be single-valued: it must jump by the current (h-phi) or by the voltage
(a-v) of each conductor through a cut, which brings one global basis function
per conductor. The cuts are first drawn by hand, as surfaces, for a coil in the
shape of a ring. They are then computed by Gmsh, as sets of edges of the mesh,
for the same ring and for a helix, for which drawing them would be tedious.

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

The helix is selected with `-setnumber CoilType 1` in both commands, the a-v
formulation with `-setnumber FormulationType 1` and the second form of the cuts
drawn by hand with `-setnumber CutFunction 1` in the second one.

Interactively with Gmsh: open `induction.pro` with "File->Open", then press
"Run".
