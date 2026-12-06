# GetDP tutorial 11 bonus 2: Gauging at high order

The tree-cotree and Coulomb gauges of [tutorial 10](../../10-Gauging/) are used
with the high order function spaces of [tutorial 11](../), in a magnetostatic
problem in the vector potential "a" whose solution is known. The space of
order "p" of `BF_HcurlLegendre` contains the gradients of all the functions of
`BF_H1Legendre` of order "p + 1", not only those of the nodal functions: the
tree-cotree gauge is applied to the space without these gradients
(`BF_HcurlLegendreNoGrad`), and the Lagrange multiplier of the Coulomb gauge
is of order "p + 1". Both give the same magnetic flux density "b = curl a",
whose error decreases with the order.

## Features

 - `BF_HcurlLegendreNoGrad` and `BF_HcurlLegendreGrad`: the functions of
   `BF_HcurlLegendre` that are not gradients, and those that are
 - Tree-cotree gauge at high order (`EdgesOfTreeIn` on the Whitney functions)
 - Coulomb gauge at high order (Lagrange multiplier in `BF_H1Legendre` of order
   "p + 1")
 - Errors on "b" and on "a" with respect to an exact solution

See the comments in `gauge.pro` and `gauge.geo` for details.

This tutorial requires GetDP to be built with the `HierarchicalBasis` module of
Gmsh.

## Running the tutorial

On the command line (tree-cotree gauge, order 2):
```
> gmsh gauge.geo -3
> getdp gauge.pro -solve Mag -pos Map
```

The relative errors on "b" and on "a" are written in `error.txt`. The gauge is
selected with `-setnumber GaugeType <0|1>` and the order with `-setnumber p
<order>`. For example, the Coulomb gauge at order 3:
```
> getdp gauge.pro -solve Mag -pos Map -setnumber GaugeType 1 -setnumber p 3
```

With hexahedra:
```
> gmsh gauge.geo -3 -setnumber shape 1
> getdp gauge.pro -solve Mag -pos Map -setnumber shape 1
```

Interactively with Gmsh: open `gauge.pro` with "File->Open", then press "Run".
