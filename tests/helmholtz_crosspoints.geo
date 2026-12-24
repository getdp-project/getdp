// A disk in a square made of Nx_DOM x Ny_DOM rectangles, for
// helmholtz_crosspoints.pro: the geometry and the mesh of the model
// HelmholtzDDMwithCrosspoints (domRectangle.geo), the mesh being partitioned
// along the rectangles

DefineConstant[ Nx_DOM = 3, Ny_DOM = 3, WAVENUMBER = 4 * Pi, N_LAMBDA = 10 ];

Lx = 7.5; Ly = 7.5; X_SCA = 1.25; Y_SCA = 1.25; R_SCA = 1;
X0_DOM = -X_SCA; Y0_DOM = -Y_SCA;
LC = 2 * Pi / WAVENUMBER / N_LAMBDA;
Mesh.MeshSizeMin = LC;
Mesh.MeshSizeMax = LC;

p0 = newp; Point(p0) = {0, 0, 0};
p1 = newp; Point(p1) = {R_SCA, 0, 0};
p2 = newp; Point(p2) = {0, R_SCA, 0};
p3 = newp; Point(p3) = {-R_SCA, 0, 0};
p4 = newp; Point(p4) = {0, -R_SCA, 0};
c1 = newl; Circle(c1) = {p1, p0, p2};
c2 = newl; Circle(c2) = {p2, p0, p3};
c3 = newl; Circle(c3) = {p3, p0, p4};
c4 = newl; Circle(c4) = {p4, p0, p1};
llSca = newll; Curve Loop(llSca) = {-c1, -c2, -c3, -c4};

For i In {0:Nx_DOM}
  For j In {0:Ny_DOM}
    p~{i}~{j} = newp;
    Point(p~{i}~{j}) = {X0_DOM + Lx * i / Nx_DOM, Y0_DOM + Ly * j / Ny_DOM, 0};
  EndFor
EndFor
For i In {0:Nx_DOM}
  For j In {0:Ny_DOM}
    If(i < Nx_DOM)
      lx~{i}~{j} = newl;
      Line(lx~{i}~{j}) = {p~{i}~{j}, p~{i + 1}~{j}};
    EndIf
    If(j < Ny_DOM)
      ly~{i}~{j} = newl;
      Line(ly~{i}~{j}) = {p~{i}~{j}, p~{i}~{j + 1}};
    EndIf
  EndFor
EndFor
all() = {};
For i In {0:Nx_DOM - 1}
  For j In {0:Ny_DOM - 1}
    ll~{i}~{j} = newll;
    Curve Loop(ll~{i}~{j}) =
      {lx~{i}~{j}, ly~{i + 1}~{j}, -lx~{i}~{j + 1}, -ly~{i}~{j}};
    s~{i}~{j} = news;
    If((i == 0) && (j == 0))
      Plane Surface(s~{i}~{j}) = {ll~{i}~{j}, llSca};
    Else
      Plane Surface(s~{i}~{j}) = {ll~{i}~{j}};
    EndIf
    all() += s~{i}~{j};
  EndFor
EndFor

// the sides of the square (0: bottom, 1: right, 2: top, 3: left, as the edges
// of the model) and its corners (corner c is between the sides (c + 3) % 4
// and c)
b0() = {}; b1() = {}; b2() = {}; b3() = {};
For i In {0:Nx_DOM - 1}
  b0() += lx~{i}~{0};
  b2() += lx~{i}~{Ny_DOM};
EndFor
For j In {0:Ny_DOM - 1}
  b1() += ly~{Nx_DOM}~{j};
  b3() += ly~{0}~{j};
EndFor
Physical Surface("Omega", 1) = all();
Physical Curve("Scatterer", 2) = {c1, c2, c3, c4};
Physical Curve("Side0", 10) = b0();
Physical Curve("Side1", 11) = b1();
Physical Curve("Side2", 12) = b2();
Physical Curve("Side3", 13) = b3();
Physical Point("Corner0", 20) = p~{0}~{0};
Physical Point("Corner1", 21) = p~{Nx_DOM}~{0};
Physical Point("Corner2", 22) = p~{Nx_DOM}~{Ny_DOM};
Physical Point("Corner3", 23) = p~{0}~{Ny_DOM};

// the slices of SimplePartition, of the same width, are the rectangles, whose
// sides are lines of the mesh
Mesh 2;
Plugin(SimplePartition).NumSlicesX = Nx_DOM;
Plugin(SimplePartition).NumSlicesY = Ny_DOM;
Plugin(SimplePartition).NumSlicesZ = 1;
Plugin(SimplePartition).Run;
