/* The machine of tutorial 16, rotated with the moving band whose moving side
   is much coarser than its fixed side (moving_band_coarse.geo): the band must
   not fold over itself at any position (its triangles were made by walking
   the moving side the wrong way at some positions, giving a band of about 50
   times its area and a wrong torque), which the steps of 1.5 degrees reach (6,
   13.5, 21 and 28.5 degrees)

   getdp moving_band_coarse.pro -msh moving_band_coarse.msh -solve Analysis
     -setnumber Method 0 -setnumber AngleMax 30 -setnumber AngleStep 1.5
     -setnumber ShowField 0 */

Include "../tutorials/16-Movement/machine.pro";
