# GetDP tutorial 15: Magnetic forces

A U-shaped steel yoke with a coil attracts a steel bar, the armature, across an
air gap. The armature is shifted sideways: it is pulled up, pulled back to the
middle and turned. The magnetic field is that of the 2D formulation of
[tutorial 3](../03-Magnetostatics/), with linear or saturable steel. All the
forces are computed from the magnetic stress tensor of the materials: the
resultant force and torque acting on the armature as a rigid body, with an
integral over the layer of air elements that touch it (the "eggshell"), the
force acting on each node of the armature, and the deformation of the armature
under these forces.

## Features

 - Magnetic stress tensor of linear and saturable materials, Maxwell stress
   tensor of the air
 - Resultant force and torque on a rigid body with the eggshell method: a
   function fixed to 1 on all the nodes of a surface (`BF_GroupOfNodes`), on
   the layer of elements touching it (`ElementsOf[..., OnOneSideOf ...]`)
 - Nodal forces as the right-hand side of a system
   (`SetRightHandSideAsSolution[]`)
 - Magnetic stress tensor as the source of a linear elasticity problem, in
   plane strain, on a support that extends into the eggshell
 - Coenergy for the virtual work principle

See the comments in `actuator.pro` and `actuator.geo` for details.

## Running the tutorial

On the command line:
```
> gmsh actuator.geo -2
> getdp actuator.pro -solve Analysis -pos Forces NodalForces Deformation
```

The saturable steel is selected with `-setnumber NonlinearSteel 1`, and the
geometry is changed with `-setnumber Gap <mm>`, `-setnumber Shift <mm>` or
`-setnumber Angle <degrees>` in both commands.

Interactively with Gmsh: open `actuator.pro` with "File->Open", then press
"Run".
