// Parameters shared by Gmsh and GetDP (see GetDP tutorial 2 for this
// mechanism): geometry, incident plane wave, materials and discretization.
//
// The photonics tutorials share the same ONELAB menu layout. The parameters are
// grouped in "1Geometry", "2..." for what excites the problem (here "2Plane
// wave"; "2Bloch wave", "2Point source", ... in later tutorials), "3Materials",
// "4PML" (or "4Domain truncation"), "5Discretization" and "6Eigensolver" (or
// "6Multipole expansion"). The results sent back by GetDP come next: "7..." for
// the main results (here "7Efficiencies"), "8..." for complementary ones and
// "9Errors". The leading digits only set the order of the menus (Gmsh does not
// display them), and each tutorial only has the menus it needs (here no PML
// and no eigensolver). Each of these parameters can also be overridden from the
// command line, e.g. "-setnumber lambda0 600".
//
// For clarity, the same colors are used in all tutorials. The parameters are
// highlighted ("Highlight" attribute below) with a light tint of the color of
// the region they act on (see the colors of the geometry in
// "plane_wave_scattering_slab_ABC_1D.geo"): PeachPuff for the scatterer,
// PaleTurquoise for the background (or superstrate), LightSteelBlue1 for the
// substrate, LightBlue1 for a spacer and Thistle for the PMLs; Khaki is used
// for the excitation (wavelength, angles, polarization, source), and the
// discretization and solver parameters are not highlighted. The results
// ("Color" attribute of "Print[]" in "plane_wave_scattering_slab_ABC_1D.pro")
// are LightGreen for the FEM values, Ivory for the reference (e.g. analytical)
// values and MistyRose for the checks (energy balance, errors, residuals).

// Units: there are no units in Gmsh nor in GetDP. In (nano)photonics, a natural
// choice is to express all lengths in nanometers. This keeps the parameter
// values readable, and away from the absolute geometrical tolerances of Gmsh
// (e.g. "Geometry.Tolerance", 1e-8 by default), which nanometric features would
// reach if lengths were given in meters. The choice of unit does not affect the
// solution nor the conditioning of the linear system: a change of unit only
// multiplies the whole system by a constant. As long as all lengths share the
// same unit, the time-harmonic problems of the photonics tutorials only involve
// the free-space wavenumber "k0 = 2 Pi / lambda0" (in [length unit]^-1), with
// field amplitudes relative to that of the incident wave; the vacuum
// permittivity and permeability only appear when fields or powers are needed in
// SI units (e.g. the magnetic field, through the vacuum impedance).

// Menu strings, concatenated with the parameter names below.
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp5 = "5Discretization/";

DefineConstant[
  thick_slab  = {700, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "0Slab thickness [nm]"], Highlight "PeachPuff"}
  thick_left  = {500, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "1Background thickness on the left [nm]"],
    Highlight "PaleTurquoise"}
  thick_right = {500, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "2Background thickness on the right [nm]"],
    Highlight "PaleTurquoise"}

  lambda0 = {500, Min 300, Max 1000, Step 10,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  // Total or scattered field formulation, i.e. how the incident plane wave
  // enters the problem (see "plane_wave_scattering_slab_ABC_1D.pro"):
  FLAG_TOTAL = {0, Choices{0="Scattered field", 1="Total field"},
    Name StrCat[pp2, "1Formulation"]}

  // The background permittivity must be real (lossless background) for the
  // reflection and transmission coefficients to be well defined (see the
  // PostProcessing in "plane_wave_scattering_slab_ABC_1D.pro"):
  epsr_bg      = {1, Min 1, Max 10, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}

  // The slab can be lossy, hence a complex permittivity. With the
  // "exp(-i omega t)" time convention (see
  // "plane_wave_scattering_slab_ABC_1D.pro"), losses correspond to a positive
  // imaginary part:
  epsr_slab_re = {4, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Slab relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_slab_im = {0.5, Min 0, Max 10, Step 0.1,
    Name StrCat[pp3, "2Slab relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  // For the discretization, 10 elements per wavelength with a FE order of 2 is
  // a good compromise between accuracy and speed, although in this light 1D
  // case a much finer mesh would still lead to a light and fast run. The
  // order goes up to 8: a high order reaches a given accuracy on a much
  // coarser mesh, with fewer unknowns (see the study "orders" of the driver).
  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  FE_order   = {2, Min 1, Max 8, Step 1,
    Name StrCat[pp5, "1Finite element order"]}
];
