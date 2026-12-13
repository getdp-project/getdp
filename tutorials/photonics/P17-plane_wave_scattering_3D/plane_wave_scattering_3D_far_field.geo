// Gmsh script computing the far field of the scattered field, for both
// polarizations, with the plugin "NearToFarField" (see
// "plane_wave_scattering_3D.pro"). It merges the fields "E_s" and "H_s /
// Sqrt[epsr_bg]" printed by GetDP in the shell of the background between the
// sphere of the projection and the PMLs, cuts them with the sphere of radius
// r_far (plugin "CutSphere"), computes the far field from the two cuts and
// removes the other views. It is merged by the GUI at the end of the
// resolution, or can be opened after a run: "gmsh
// plane_wave_scattering_3D_far_field.geo".

Include "plane_wave_scattering_3D_common.pro";

pols() = Str["p", "s"];
For pol In {0 : 1}
  Merge StrCat["E_shell_", pols(pol), ".pos"];
  Merge StrCat["H_shell_", pols(pol), ".pos"];
  // Cut of the two volume views (the last two) by the sphere of radius r_far
  // centered at the origin: two new surface views, the triangles of the cut,
  // on which the fields are interpolated linearly from the values printed by
  // GetDP (on the elements subdivided by "Depth", see the PostOperation):
  Plugin(CutSphere).Xc = 0;
  Plugin(CutSphere).Yc = 0;
  Plugin(CutSphere).Zc = 0;
  Plugin(CutSphere).R = r_far;
  Plugin(CutSphere).ExtractVolume = 0;
  Plugin(CutSphere).View = PostProcessing.NbViews - 2;
  Plugin(CutSphere).Run;
  Plugin(CutSphere).View = PostProcessing.NbViews - 2;
  Plugin(CutSphere).Run;
  // Wavenumber of the background, angular grid of the far field, the two
  // cuts, exp(-i omega t) time dependence ("NegativeTime"), and the
  // differential scattering cross-section "|E_far|^2" itself (neither
  // normalized nor in decibels):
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
  // The far field is the last view; the volume fields and their cuts (the
  // four views before it) are removed:
  View[PostProcessing.NbViews - 1].Name =
    StrCat["Differential scattering cross-section [nm^2/sr], ", pols(pol),
           " polarization"];
  For i In {1 : 4}
    Delete View[PostProcessing.NbViews - 2];
  EndFor
EndFor
