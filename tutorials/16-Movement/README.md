# GetDP tutorial 16: Movement

The rotor of a small permanent magnet machine (4 surface magnets, 6 slots with
a coil around each tooth) is turned from 0 to 90 degrees. At each position the
magnetostatic field of the magnets gives the cogging torque, computed with the
eggshell method of [tutorial 15](../15-Forces/), and the flux linkages of the
three phases, whose derivatives with respect to the angle give the
electromotive forces at a given speed (`e = omega dPhi/dtheta`).

The movement of the rotor is handled in three ways, chosen with `Method`:

 - **Moving band**: the rotor and the stator are meshed apart, with a band of
   air between them that Gmsh does not mesh. At each position GetDP rotates
   the nodes of the rotor (`ChangeOfCoordinates`) and meshes the band again
   (`MeshMovingBand2D`). The rotor can turn by any angle.
 - **Sliding surface**: the rotor and the stator meet at a circle of the air
   gap that is meshed twice, once on each side, with nodes at the same places.
   GetDP rotates the nodes of the rotor and links the unknowns of the rotor side
   of the circle to those of the stator side (`Link` constraint, updated with
   `UpdateConstraint`). The rotor turns by multiples of the distance between the
   nodes of the circle (here 1 degree).
 - **Full remeshing**: Gmsh builds the geometry with the rotor turned and meshes
   it again for each position, and GetDP computes one position per run.

## Results

Cogging torque and flux linkage of phase 0, for 91 positions on meshes of
about 8,000 nodes (with `-setnumber ShowField 0`, see below):

| Method | Peak torque [N m] | Flux linkage [Wb] | Time for 91 positions |
| --- | --- | --- | --- |
| Moving band | 0.1577 | ±0.1947 | 4.5 s (one run) |
| Sliding surface | 0.1584 | ±0.1947 | 4.8 s (one run) |
| Full remeshing | 0.1589 | ±0.1947 | 46 s (91 meshes and runs) |

The cogging torque has 12 periods per turn (the least common multiple of 4
poles and 6 slots), and the three methods agree within 1.5%. The difference
between the moving band and the sliding surface is smooth, with the period of
the cogging torque: the two meshes of the air gap differ, and so do their
discretization errors. Full remeshing adds a noise of about ±0.0005 N m on top
of it, from one mesh to the next: the torque is not exactly zero at the
positions where it should be by symmetry (e.g. -0.0003 N m at 15 and 45
degrees). This noise does not decrease with the angle step, and it makes the
small cogging torque harder to compute than the flux linkages, which agree to
1e-5 Wb.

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

See the comments in `machine.pro` for details.

## Running the tutorial

On the command line, with the moving band (or `-setnumber Method 1` for the
sliding surface, given to both Gmsh and GetDP):
```
> gmsh machine.geo -2
> getdp machine.pro -solve Analysis
```
The torque is written in `T.txt` and the flux linkages in `Flux_0.txt`,
`Flux_1.txt` and `Flux_2.txt`, as functions of the angle, and the field in
`b.pos` and `az.pos`: by default at each position, each one replacing the
previous one, or only at the last position with `-setnumber ShowField 0`
(which makes the run about 3 times faster). With full remeshing, each angle is
a run of Gmsh and of GetDP, e.g. in a shell:
```
> for a in $(seq 0 90); do gmsh machine.geo -2 -setnumber Method 2 -setnumber Angle $a; getdp machine.pro -setnumber Method 2 -setnumber Angle $a -solve Analysis; done
```

Interactively with Gmsh: open `machine.pro` with "File->Open", choose the
method, then press "Run": the field is shown at each position as the rotor
turns (unless "Show the field at each position" is unchecked), as each new map
replaces the previous one in the window. With full remeshing, the angle is a parameter of the
geometry with a "Loop" attribute: "Run" goes through its values, meshing the
geometry again before each run of GetDP.
