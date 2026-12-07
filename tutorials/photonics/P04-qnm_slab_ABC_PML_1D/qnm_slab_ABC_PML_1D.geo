// Gmsh script describing the 1D geometry: a slab of thickness thick_slab
// centered at x = 0, a background layer on each side, and, with the PML
// truncation, a PML on each side:
//
//   PML | background |    slab     | background | PML
//      -b          -L/2           L/2           b
//
// with "L = thick_slab" and "b = L/2 + thick_bg".

Include "qnm_slab_ABC_PML_1D_common.pro";

// Mesh sizes: "nb_elem_wl" elements per wavelength at the highest normalized
// frequency of interest, in each medium. In the PMLs, the outgoing waves also
// decay over a length "lambda / (2 Pi sigma)": the mesh is refined accordingly
// when "sigma > 1".
lambda0_min = thick_slab / freq_norm_max;
n_slab_re = Sqrt[(Sqrt[epsr_slab_re^2 + epsr_slab_im^2] + epsr_slab_re) / 2];
lc_bg   = lambda0_min / (Sqrt[epsr_bg] * nb_elem_wl);
lc_slab = lambda0_min / (n_slab_re * nb_elem_wl);
lc_pml  = lc_bg / (pml_sigma > 1 ? pml_sigma : 1);

b = thick_slab / 2 + thick_bg;
Point(1) = {-b, 0, 0, lc_bg};
Point(2) = {-thick_slab / 2, 0, 0, lc_slab};
Point(3) = {thick_slab / 2, 0, 0, lc_slab};
Point(4) = {b, 0, 0, lc_bg};
Line(1) = {1, 2};
Line(2) = {2, 3};
Line(3) = {3, 4};
Physical Curve("Left background", 2) = {1};
Physical Curve("Slab", 3) = {2};
Physical Curve("Right background", 4) = {3};
// Left face of the slab, where the global values are evaluated:
Physical Point("Slab left face", 12) = {2};

// The physical regions depend on the truncation method: either the exact Robin
// condition, or the PMLs.
If(truncation == 0)
  // Boundaries with the exact Robin condition:
  Physical Point("Robin boundary", 10) = {1, 4};
Else
  Point(5) = {-b - pml_thickness, 0, 0, lc_pml};
  Point(6) = {b + pml_thickness, 0, 0, lc_pml};
  Line(4) = {5, 1};
  Line(5) = {4, 6};
  Physical Curve("Left PML", 1) = {4};
  Physical Curve("Right PML", 5) = {5};
  // Outer ends of the PMLs
  Physical Point("PML outer boundary", 11) = {5, 6};
EndIf

// Straight (first order) elements (curved elements make no sense in 1D).
Mesh.ElementOrder = 1;

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Curve{1, 5}; }
Recursive Color DarkTurquoise { Physical Curve{2, 4}; }
Recursive Color LightSalmon { Physical Curve{3};}
