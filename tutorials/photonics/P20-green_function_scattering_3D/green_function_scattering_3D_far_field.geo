// Gmsh script computing the far field of the three dipoles, with the plugin
// "NearToFarField" (see "green_function_scattering_3D.pro" and photonics
// tutorial P17). It merges the total fields printed by GetDP on a sphere
// surrounding the spheres and the dipole, computes the far field and removes
// the near fields. It is merged by the GUI at the end of the resolution, or can
// be opened after a run: "gmsh green_function_scattering_3D_far_field.geo".

Include "green_function_scattering_3D_common.pro";

dirs() = Str["x", "y", "z"];
For d In {0 : 2}
  Merge StrCat["E_sphere_far_", dirs(d), ".pos"];
  Merge StrCat["H_sphere_far_", dirs(d), ".pos"];
  Plugin(NearToFarField).Wavenumber = 2 * Pi * n_bg / lambda0;
  Plugin(NearToFarField).NumPointsTheta = 45;
  Plugin(NearToFarField).NumPointsPhi = 90;
  Plugin(NearToFarField).EView = PostProcessing.NbViews - 2;
  Plugin(NearToFarField).HView = PostProcessing.NbViews - 1;
  Plugin(NearToFarField).NegativeTime = 1;
  Plugin(NearToFarField).Normalize = 0;
  Plugin(NearToFarField).dB = 0;
  Plugin(NearToFarField).MatlabOutputFile = "";
  Plugin(NearToFarField).Run;
  // (a negative index counts from the last view: the far field, after the two
  // views merged for the plugin)
  View[-1].Name =
    StrCat["Far field relative to the free dipole, dipole along ", dirs(d)];
  Delete View[-3];
  Delete View[-2];
EndFor
