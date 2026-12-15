# GetDP tutorial 15: Magnetic forces

A U-shaped steel yoke with a coil attracts a steel bar, the armature, across an
air gap. The armature is shifted sideways: it is pulled up, pulled back to the
middle and turned. The tutorial computes these forces from the magnetic field
of the 2D "a" formulation of [tutorial 3](../03-Magnetostatics/), with linear
or saturable steel, following F. Henrotte and C. Geuzaine, "Electromagnetic
forces and their finite element computation", International Journal of
Numerical Modelling: Electronic Networks, Devices and Fields, 37, e3290,
2024.

All the forces come from the magnetic stress tensor of the materials,
`sigma = b h^T - w' I` (with `w'` the magnetic coenergy density), in the
mechanical power `-Integral of ( sigma : grad v )` of a velocity field `v`:

- the resultant force and torque acting on the armature as a rigid body, by
  integrating the Maxwell stress tensor of the air over the "eggshell" around
  it, the layer of air elements touching it, which needs no region of its own
  in the geometry;
- the force acting on each node of the armature, with the stress tensor of the
  steel inside it, whose sum is the resultant force;
- the deformation of the armature under these forces, by assembling the
  magnetic stress tensor as a source in a linear elasticity problem.

The resultant force and torque [N/m and N m/m] agree with the derivatives of
the magnetic coenergy with respect to the position of the armature (virtual
work, extrapolated from central differences of the coenergy computed on
displaced and rotated armatures), here on the mesh of `-setnumber s 0.5`:

| Steel, method                     | Fx    | Fy    | Torque |
|-----------------------------------|-------|-------|--------|
| Linear, eggshell                  | -1827 | 21948 | -190.2 |
| Linear, virtual work              | -1757 | 21963 | -190.1 |
| Saturable (20000 A), eggshell     | -3844 | 44085 | -368.0 |
| Saturable (20000 A), virtual work | -3821 | 44118 | -367.6 |

The eggshell needs a single solution, where the virtual work needs several
meshes, whose differences blur the differences of coenergy.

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

See the comments in `actuator.pro` for details.

## Running the tutorial

On the command line:
```
> gmsh actuator.geo -2
> getdp actuator.pro -solve Analysis -pos Forces NodalForces Deformation
```
The force is printed in `F.txt`, the torque in `T.txt` and the coenergy in
`Coenergy.txt`. Add
e.g. `-setnumber NonlinearSteel 1 -setnumber NI 20000` for the saturated steel.
The geometry is changed with `-setnumber Gap 4`, `-setnumber Shift 0` or
`-setnumber Angle 1`, given to both Gmsh and GetDP: running it with two close
values, e.g. of the gap, gives the force as the difference of the coenergies
divided by the displacement.

Interactively with Gmsh: open `actuator.pro` with "File->Open", then press
"Run". The nodal forces `f.pos` are vectors at the nodes of the armature, and
the displacement `u.pos` is shown as the deformed armature, magnified 2000
times.
