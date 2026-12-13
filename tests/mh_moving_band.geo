// A small rotating machine for mh_moving_band.pro: a rotor with a salient
// air bar, an air gap with a moving band (between the circles of radii r2
// and r3, meshed by GetDP), and a stator with two coils

r1 = 1; r2 = 1.05; r3 = 1.1; r4 = 1.15; r5 = 2; // radii
lc = 0.08; lcg = 0.03; // mesh sizes, in the iron and in the air gap
nMB = 24; // number of nodes of each circle of the moving band, per quarter

R = {r1, r2, r3, r4, r5};
L = {lcg, lcg, lcg, lcg, lc};
Point(1) = {0, 0, 0, lc};
// the circles, made of 4 arcs
For i In {0:4}
  p~{i}() = {};
  For k In {0:3}
    p~{i}() += newp;
    Point(p~{i}(k)) = {R(i) * Cos[k * Pi / 2], R(i) * Sin[k * Pi / 2], 0, L(i)};
  EndFor
  c~{i}() = {};
  For k In {0:3}
    c~{i}() += newl;
    Circle(c~{i}(k)) = {p~{i}(k), 1, p~{i}((k + 1) % 4)};
  EndFor
EndFor
Transfinite Curve{c_1(), c_2()} = nMB + 1;

// rectangles of half sizes a and b, centered at (x, 0): the rotor bar and
// the two coils
X = {0, 1.55, -1.55}; A = {0.7, 0.15, 0.15}; B = {0.15, 0.15, 0.15};
For i In {0:2}
  q() = {};
  For k In {0:3}
    q() += newp;
    Point(q(k)) = {X(i) + ((k == 1 || k == 2) ? A(i) : -A(i)),
                   (k >= 2) ? B(i) : -B(i), 0, lc / 2};
  EndFor
  m() = {};
  For k In {0:3}
    m() += newl;
    Line(m(k)) = {q(k), q((k + 1) % 4)};
  EndFor
  rect(i) = newll; Curve Loop(rect(i)) = {m()};
EndFor
bar = rect(0); coil1 = rect(1); coil2 = rect(2);

Curve Loop(100) = {c_0()}; Curve Loop(101) = {c_1()};
Curve Loop(102) = {c_2()}; Curve Loop(103) = {c_3()};
Curve Loop(104) = {c_4()};
Plane Surface(1) = {100, bar}; // rotor iron
Plane Surface(2) = {bar}; // rotor bar
Plane Surface(3) = {101, 100}; // rotor air gap
Plane Surface(4) = {103, 102}; // stator air gap
Plane Surface(5) = {104, 103, coil1, coil2}; // stator iron
Plane Surface(6) = {coil1};
Plane Surface(7) = {coil2};

Physical Surface("rotor iron", 1) = {1};
Physical Surface("rotor bar", 2) = {2};
Physical Surface("rotor air gap", 3) = {3};
Physical Surface("stator air gap", 4) = {4};
Physical Surface("stator iron", 5) = {5};
Physical Surface("coil +", 6) = {6};
Physical Surface("coil -", 7) = {7};
Physical Curve("outer boundary", 10) = {c_4()};
Physical Curve("rotor side of the moving band", 11) = {c_1()};
Physical Curve("stator side of the moving band", 12) = {c_2()};
