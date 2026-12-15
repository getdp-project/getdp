// unit square of structured triangles, n edges on each side (see
// assign_edges.pro)
SetFactory("OpenCASCADE");
DefineConstant[ n = 8 ];
Rectangle(1) = {0, 0, 0, 1, 1};
Transfinite Curve{:} = n + 1;
Transfinite Surface{1};
Physical Surface(1) = {1};
Physical Curve(2) = {1}; // y = 0
