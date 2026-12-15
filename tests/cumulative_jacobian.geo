// two regions, for the generation of the system region by region
Point(1) = {0, 0, 0, 0.05};
Point(2) = {0.5, 0, 0, 0.05};
Point(3) = {1, 0, 0, 0.05};
Line(1) = {1, 2};
Line(2) = {2, 3};
Physical Line(1) = {1};
Physical Line(2) = {2};
Physical Point(3) = {1, 3};
