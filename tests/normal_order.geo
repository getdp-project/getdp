// The mesh of normal_order.pro: two rectangles in the plane z = x, one in
// quadrangles (region 1) and one in triangles (region 2), and the segment from
// (0, -1, 0) to (3, -5, 0) (region 3)

SetFactory("OpenCASCADE");
Mesh.MeshSizeMin = 0.5;
Mesh.MeshSizeMax = 0.5;

Rectangle(1) = {0, 0, 0, 1, 2};
Rectangle(2) = {1, 0, 0, 1, 2};
Rotate {{0, 1, 0}, {0, 0, 0}, -Pi/4} { Surface{1, 2}; }
Transfinite Surface{1};
Recombine Surface{1};

Point(100) = {0, -1, 0};
Point(101) = {3, -5, 0};
Line(100) = {100, 101};

Physical Surface(1) = {1};
Physical Surface(2) = {2};
Physical Curve(3) = {100};
