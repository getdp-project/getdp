// A circle of radius 0.3 in the box |x|, |y| < 1, surrounded by a rectangular
// shell to |x|, |y| < 2 (see rectangular_shell.pro)

lc = DefineNumber[0.08];
Point(1)={0,0,0,lc/2};
Point(2)={0.3,0,0,lc/2};Point(3)={0,0.3,0,lc/2};Point(4)={-0.3,0,0,lc/2};Point(5)={0,-0.3,0,lc/2};
Circle(1)={2,1,3};Circle(2)={3,1,4};Circle(3)={4,1,5};Circle(4)={5,1,2};
Point(11)={-1,-1,0,lc};Point(12)={1,-1,0,lc};Point(13)={1,1,0,lc};Point(14)={-1,1,0,lc};
Point(21)={-2,-2,0,lc};Point(22)={2,-2,0,lc};Point(23)={2,2,0,lc};Point(24)={-2,2,0,lc};
Line(11)={11,12};Line(12)={12,13};Line(13)={13,14};Line(14)={14,11};
Line(21)={21,22};Line(22)={22,23};Line(23)={23,24};Line(24)={24,21};
Line(31)={11,21};Line(32)={12,22};Line(33)={13,23};Line(34)={14,24};
Curve Loop(1)={1,2,3,4};Curve Loop(2)={11,12,13,14};
Plane Surface(1)={2,1};
Curve Loop(3)={31,21,-32,-11};Plane Surface(2)={3};
Curve Loop(4)={32,22,-33,-12};Plane Surface(3)={4};
Curve Loop(5)={33,23,-34,-13};Plane Surface(4)={5};
Curve Loop(6)={34,24,-31,-14};Plane Surface(5)={6};
Physical Surface(1)={1};Physical Surface(2)={3,5};Physical Surface(3)={2,4};
Physical Curve(10)={1,2,3,4};Physical Curve(11)={21,22,23,24};
