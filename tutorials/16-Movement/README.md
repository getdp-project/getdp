# GetDP tutorial 16: Movement

The rotor of a small permanent magnet machine (4 surface magnets, 6 slots with
a coil around each tooth) is turned from 0 to 90 degrees. At each position the
magnetostatic field of the magnets gives the cogging torque, computed with the
eggshell method of [tutorial 15](../15-Forces/), and the flux linkages of the
three phases. The movement of the rotor is handled in three ways, which can be
selected at runtime: a moving band, i.e. a band of air between the rotor and
the stator that GetDP meshes again at each position; a sliding surface, where
the unknowns of the two sides of a circle of the air gap are linked; and a full
remeshing of the geometry by Gmsh for each position.

## Features

 - Moving band in 2D: `MovingBand2D` group, `InitMovingBand2D` and
   `MeshMovingBand2D` operations
 - Sliding surface: `Link` constraint between coincident curves, updated with
   `UpdateConstraint`
 - Rotation of a part of the mesh: `ChangeOfCoordinates` with `Rotate`
 - Full remeshing for each position: a loop over a parameter of the geometry
   in the Gmsh window (`Loop` attribute of a ONELAB parameter), with results
   appended to the same files (`File >>`)
 - Permanent magnets with a magnetization that turns with the rotor
 - Torque with the eggshell method, flux linkages of the phases

See the comments in `machine.pro` and `machine.geo` for details.

## Running the tutorial

On the command line (moving band):
```
> gmsh machine.geo -2
> getdp machine.pro -solve Analysis
```

The sliding surface is selected with `-setnumber Method 1` in both commands.
With full remeshing (`-setnumber Method 2`) each position is a run of Gmsh and
of GetDP, with `-setnumber Angle <degrees>` in both commands.

Interactively with Gmsh: open `machine.pro` with "File->Open", choose the
method, then press "Run".
