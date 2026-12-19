// Rocky SD removable cross-section gauge. Units mm.
// Print on the narrow end as exported. Rotate into a U with the lips down for use.
clearance_per_side=0; // 0 = nominal. Try 0.2 only if required.
depth=12;
wall=2;
bridge=2;
inside=117+2*clearance_per_side;
width=inside+2*wall;
module end_profile(){
 polygon([[0,0],[3.5,0],[3.5,0.5],[2.5,1.5],[2,1.5],[2,18],[0,18]]);
}
linear_extrude(height=depth) union(){
 end_profile();
 translate([width,0]) mirror([1,0]) end_profile();
 translate([0,17.9]) square([width,bridge+0.1]);
}
