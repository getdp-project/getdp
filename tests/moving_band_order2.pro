/* The machine of tutorial 16 with the moving band and functions of second order
   (on the edges): the solution at an angle must not depend on the angles where
   the band was meshed before, i.e. the edges of the elements of the band must
   be those of their current nodes. The angle is reached directly (Direct = 1)
   or after two other ones (Direct = 0), with the same results.

   getdp moving_band_order2.pro -msh machine.msh -solve Order2
     -setnumber Method 0 -setnumber Direct 0 */

Include "../tutorials/16-Movement/machine.pro";

DefineConstant[ Direct = 0 ];

FunctionSpace {
  { Append; Name Hcurl_a;
    BasisFunction {
      { Name s2; NameOfCoef a2; Function BF_PerpendicularEdge_2E;
        Support Domain; Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef a2; EntityType EdgesOf; NameOfConstraint a; }
    }
  }
}

Resolution {
  { Name Order2;
    System {
      { Name A; NameOfFormulation Magnetostatics; }
    }
    Operation {
      DeleteFile["T.txt"];
      For p In {0:2}
        DeleteFile[Sprintf["Flux_%g.txt", p]];
      EndFor
      InitMovingBand2D[MovingBand];
      If(Direct)
        ChangeOfCoordinates[ NodesOf[Rotor], RotatePZ[7.3 * deg] ];
      Else
        MeshMovingBand2D[MovingBand];
        Generate[A];
        ChangeOfCoordinates[ NodesOf[Rotor], RotatePZ[3.1 * deg] ];
        MeshMovingBand2D[MovingBand];
        Generate[A];
        ChangeOfCoordinates[ NodesOf[Rotor], RotatePZ[4.2 * deg] ];
      EndIf
      MeshMovingBand2D[MovingBand];
      SetTime[7.3];
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Results];
    }
  }
}
