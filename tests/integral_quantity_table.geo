// a conductor (1) in a square of air (2), see integral_quantity_table.pro
SetFactory("OpenCASCADE");
Rectangle(1) = {-0.2, -0.1, 0, 0.4, 0.2};
Rectangle(2) = {-1, -1, 0, 2, 2};
BooleanFragments{ Surface{2}; Delete; }{ Surface{1}; Delete; }
MeshSize{:} = 0.15;
MeshSize{ PointsOf{ Surface{1}; } } = 0.05;
Physical Surface(1) = {1};
Physical Surface(2) = {2};
