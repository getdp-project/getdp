// A box meshed with tetrahedra (see force_functions.pro)
SetFactory("OpenCASCADE");
Box(1) = {0, 0, 0, 1, 1, 0.2};
Transfinite Curve{:} = 4;
Transfinite Surface{:};
Transfinite Volume{:};
Physical Volume("Box", 1) = {1};
