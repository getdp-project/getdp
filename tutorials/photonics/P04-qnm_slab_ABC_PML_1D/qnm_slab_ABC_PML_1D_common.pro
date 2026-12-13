// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// materials, truncation of the domain (PML), discretization and eigensolver.
// All lengths are in nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp3 = "3Materials/";
pp4 = "4Domain truncation/";
pp5 = "5Discretization/";
pp6 = "6Eigensolver/";

DefineConstant[
  thick_slab = {700, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "0Slab thickness [nm]"], Highlight "PeachPuff"}
  // Background layer on each side of the slab, between the slab and the
  // boundary (exact Robin condition) or the PML:
  thick_bg = {100, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "1Background thickness on each side [nm]"],
    Highlight "PaleTurquoise"}

  epsr_bg = {1, Min 1, Max 10, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_slab_re = {4, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Slab relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_slab_im = {0.5, Min 0, Max 10, Step 0.1,
    Name StrCat[pp3, "2Slab relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  truncation = {1, Choices{0="Exact Robin condition (quadratic EVP)",
      1="PML (linear EVP)"},
    Name StrCat[pp4, "0Truncation of the domain"], Highlight "Thistle"}
  // PML thickness. As in all the photonics tutorials, it is given in
  // wavelengths of the medium that the PML continues (here the background).
  // In an eigenvalue problem, however, the frequency is the unknown, so that
  // "the wavelength" is not known in advance. As for the mesh size (designed
  // for the highest frequency of interest, see below), a frequency has to be
  // chosen: the PML thickness is given in wavelengths at the target frequency.
  //
  // In the PML, the outgoing wave "exp(i k0 n_b x)" of a QNM (see the .pro
  // file) is attenuated as "exp(-(Re(k0) sigma + Im(k0)) n_b x)". The
  // attenuation is weaker for the QNMs below the target frequency (smaller
  // "Re(k0)"), and "Im(k0) < 0" weakens it further (the field of a QNM grows
  // exponentially away from the resonator). The lowest QNM (m = 1, normalized
  // frequency 0.237 - 0.101 i) lies at about half the target frequency: the
  // PML is therefore two target wavelengths thick, twice the value used in the
  // scattering tutorials, i.e. about one wavelength at the frequency of this
  // QNM. The relative error on this QNM follows the attenuation over a round
  // trip in the PML: 2.5e-2 with one target wavelength, 1.1e-3 with two, and
  // 4e-5 with three:
  h_pml_wl = {2, Min 0.1, Max 5, Step 0.1, Visible (truncation == 1),
    Name StrCat[pp4, "2PML thickness [target wavelengths]"],
    Highlight "Thistle"}
  // Imaginary part "sigma" of the complex stretching "s = 1 + i sigma" in the
  // PMLs:
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1, Visible (truncation == 1),
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  // The mesh is designed for the highest normalized frequency of interest (see
  // photonics tutorial P02):
  freq_norm_max = {2, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp5, "0Highest normalized frequency of interest omega L over (2 Pi c)"]}
  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "1Number of elements per wavelength (highest frequency)"]}
  FE_order = {2, Min 1, Max 8, Step 1,
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the elements on which the eigenmodes are exported (see the
  // PostOperation in "qnm_slab_ABC_PML_1D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3",
      4="4", 5="5", 6="6", 7="7", 8="8"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  Neig = {50, Min 1, Max 100, Step 1,
    Name StrCat[pp6, "0Number of eigenvalues"]}
  freq_norm_target = {0.5, Min 0.01, Max 10, Step 0.1,
    Name StrCat[pp6, "1Target normalized frequency omega L over (2 Pi c)"]}
  // Relative tolerance of the eigensolver (see photonics tutorial P02):
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "2Relative tolerance"]}
];

// PML thickness: the wavelength at the target frequency is
// "L / freq_norm_target" in vacuum:
pml_thickness = h_pml_wl * thick_slab / (freq_norm_target * Sqrt[epsr_bg]);
