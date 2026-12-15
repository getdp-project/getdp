// The mesh of foil_winding.pro: a foil winding between x = 0.2 and x = 0.7,
// and air between x = 0 and x = 0.2

SetFactory("OpenCASCADE");
Rectangle(1) = {0.2, 0, 0, 0.5, 1};
Rectangle(2) = {0, 0, 0, 0.2, 1};
Coherence;
MeshSize{:} = 0.2;
Physical Surface(1) = {1};
Physical Surface(2) = {2};
