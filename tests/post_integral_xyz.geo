// a foil winding between x = 0.2 and x = 0.7 (area 0.5)
SetFactory("OpenCASCADE");
Rectangle(1) = {0.2, 0, 0, 0.5, 1};
MeshSize{:} = 0.1;
Physical Surface(1) = {1};
