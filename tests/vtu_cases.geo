// The unit square in two halves, see vtu_cases.pro
SetFactory("OpenCASCADE");
Rectangle(1) = {0, 0, 0, 1, 0.5};
Rectangle(2) = {0, 0.5, 0, 1, 0.5};
Coherence;
MeshSize{:} = 0.25;
Physical Surface(1) = {1};
Physical Surface(2) = {2};
