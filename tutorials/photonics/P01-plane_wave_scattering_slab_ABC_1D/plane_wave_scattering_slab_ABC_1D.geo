// Gmsh script describing the 1D geometry of the slab problem: the x-axis is cut
// into a left background layer, the slab, and a right background layer.
//
//        left background   |    slab     |   right background
//   x:  -thick_left        0         thick_slab        thick_slab + thick_right
//        incident wave ->
//
// The x-axis is the direction of propagation. The geometry is defined with the
// built-in Gmsh kernel, as in GetDP tutorial 1.

Include "plane_wave_scattering_slab_ABC_1D_common.pro";

// Target mesh sizes: "nb_elem_wl" elements per wavelength *in each medium*. The
// wavelength in a medium of refractive index "n" is "lambda0 / Re(n)", with "n
// = Sqrt[epsr]" (principal square root). For the lossy slab we use the real
// part of the complex index, computed from the real and imaginary parts of its
// permittivity. Note that this is valid for a lossy dielectric slab, but not
// for a metallic one: there "Re(epsr) < 0", the index is mostly imaginary (e.g.
// silver around 600 nm, "epsr ~ -15 + 0.5 i" and "n ~ 0.06 + 3.9 i"), and
// "lambda0 / Re(n)" becomes very large. The smallest spatial feature of the
// field to be captured in a metal is the skin depth "lambda0 / (2 Pi Im(n))",
// not the wavelength.
n_bg      = Sqrt[epsr_bg];
n_slab_re = Sqrt[(Sqrt[epsr_slab_re^2 + epsr_slab_im^2] + epsr_slab_re) / 2];
lc_bg     = lambda0 / (n_bg * nb_elem_wl);
lc_slab   = lambda0 / (n_slab_re * nb_elem_wl);

// The mesh is made of first-order (2-node) line elements whatever the finite
// element order chosen in "5Discretization": this 1D geometry is straight, so
// first-order elements represent it exactly. The higher orders are obtained by
// enriching the basis functions (see the FunctionSpace in
// "plane_wave_scattering_slab_ABC_1D.pro"), not by using higher-order (curved)
// elements, which only become necessary for curved geometries (photonics
// tutorial P03). The mesh size at each point applies to the adjacent elements;
// points on the slab faces get the smallest size.
Point(1) = {-thick_left, 0, 0, lc_bg};
Point(2) = {0, 0, 0, lc_slab};
Point(3) = {thick_slab, 0, 0, lc_slab};
Point(4) = {thick_slab + thick_right, 0, 0, lc_bg};
Line(1) = {1, 2};
Line(2) = {2, 3};
Line(3) = {3, 4};

// Straight (first order) elements (curved elements make no sense in 1D)
Mesh.ElementOrder = 1;

// In 1D the "volume" regions are curves and the "surface" regions (the domain
// boundaries) are points:
Physical Curve("Left background", 1) = {1};
Physical Curve("Slab", 2) = {2};
Physical Curve("Right background", 3) = {3};
Physical Point("Left boundary", 10) = {1};
Physical Point("Right boundary", 11) = {4};

// For aesthetics and clarity through all tutorials, the same colors for the
// same regions are used:
// - MediumPurple1 for the PMLs (see later tutorials P04 and P05), if any
// - DarkTurquoise for a homogeneous background
//   (or DarkTurquoise/RoyalBlue1 for the superstrate/substrate)
// - and LightSalmon for the scatterer (slab, cylinder, sphere, etc...)
Recursive Color DarkTurquoise { Physical Curve{1, 3}; }
Recursive Color LightSalmon { Physical Curve{2};}
