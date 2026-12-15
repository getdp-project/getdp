// Gmsh script describing one period (the unit cell) of the 1D photonic crystal:
// layer A on [-thick_a, 0] and layer B on [0, thick_b].
//
//    ... |  layer A  |   layer B   |  layer A  |   layer B   | ...
//        |<------ period d ------->|
//   x:  -thick_a     0          thick_b
//
// with the period "d = thick_a + thick_b".

Include "modes_photonic_crystal_1D_common.pro";

// Unlike time-harmonic direct problems (with a source at a known frequency),
// where the spatial features to be resolved (the wavelength) are known in
// advance, in eigenvalue problems the frequency is the unknown (here through
// the eigenvalue "k0"): a mesh adapted to a low eigenfrequency, whose eigenmode
// varies slowly in space, is too coarse for a high eigenfrequency, whose
// eigenmode oscillates faster. The mesh is therefore designed for the highest
// frequency of interest: "nb_elem_wl" elements per wavelength in each layer, at
// the highest normalized frequency "freq_norm_max = d / lambda0" (the
// layers are lossless, so their refractive index is real). On a given mesh, the
// higher bands are thus computed less accurately than the lower ones (compare
// the residuals of the dispersion relation in "7Eigenmodes"):
lambda0_min = d / freq_norm_max;
lc_a = lambda0_min / (Sqrt[epsr_a] * nb_elem_wl);
lc_b = lambda0_min / (Sqrt[epsr_b] * nb_elem_wl);

Point(1) = {-thick_a, 0, 0};
Point(2) = {0, 0, 0};
Point(3) = {thick_b, 0, 0};
Line(1) = {1, 2};
Line(2) = {2, 3};

// Uniform mesh in each layer, with the given number of nodes: "Transfinite
// Curve{c} = n" places "n" equally spaced nodes on the curve "c", here for
// elements no larger than "lc_a" and "lc_b". This is not mandatory, but it is
// helpful in the convergence study:
Transfinite Curve{1} = Ceil[thick_a / lc_a] + 1;
Transfinite Curve{2} = Ceil[thick_b / lc_b] + 1;

// The two layers of the unit cell
Physical Curve("Layer A", 1) = {1};
Physical Curve("Layer B", 2) = {2};

// The two endpoints of the unit cell where Bloch (quasi-periodic) conditions
// are applied:
Physical Point("Left boundary", 10) = {1};
Physical Point("Right boundary", 11) = {3};

// Straight (first order) elements (curved elements make no sense in 1D), set
// here so that a default order saved in the options of Gmsh does not apply: a
// mesh of order 2 would only cost more, the hierarchical functions of the .pro
// file keeping their order on it.
Mesh.ElementOrder = 1;

// see geometry color conventions in P01
Recursive Color DarkTurquoise { Physical Curve{1}; }
Recursive Color LightSalmon { Physical Curve{2};}
