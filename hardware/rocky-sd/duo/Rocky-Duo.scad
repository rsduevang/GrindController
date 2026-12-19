// GrindController | Rocky SD low-profile fit prototype, mm
// +Y points to grinder. Set part, render F6, export STL.
// Only assembly includes dummy sensors, screen and knob.
part="assembly"; // [assembly,base,plate,cover,dock,spacer]
coffee=200; // full chassis width
pod=60; // front controls
floor_t=3;
plate_t=3;
gap=3;
bar_h=12.7;
bar_w=12.7;
bar_length=80;
hole_outer=35; // from bar centre along X
hole_inner=20;
fixed_clearance=4.4;
moving_clearance=4.4;
// Measure BOTH screw patterns and thread depths before buying screws.
wall=2.4;
rim=floor_t+2*gap+bar_h;
top=rim+plate_t;
panel_t=2.4;
window=[31,17];
window_x=-18;
shaft_x=24;
shaft_d=8;
// No assumed pin dimensions. Set measured values for ROUND rear-facing pins only.
// pin_z is from the underside of the printed dock (subtract pad thickness).
pin_pitch=0;
pin_z=0;
pin_d=0; // finished print diameter, include fit allowance
pin_length=0;
pin_offset=0;
pins=pin_d>0 && pin_z>0 && pin_pitch>0 && pin_length>0;
$fn=40;
module pad(w,d,h,r=5){
 linear_extrude(h) offset(r=r) square([w-2*r,d-2*r],center=true);
}
module holeY(x,y,z,d,l){
 translate([x,y,z]) rotate([-90,0,0]) cylinder(d=d,h=l);
}
module cell_holes(side,d,h){
 for(x=[hole_inner,hole_outer]) translate([side*x,0,-1]) cylinder(d=d,h=h+2);
}
module base(){
 difference(){
  union(){
   difference(){
    union(){
     translate([0,-30,0]) pad(200,180,rim-1.6,8);
     translate([0,-90,0]) pad(200,60,top-panel_t,8);
    }
    for(x=[-50,50]) translate([x,0,floor_t]) pad(95.2,115.2,rim,5.6);
    translate([0,-90,floor_t]) pad(195.2,55.2,rim,5.6);
   }
   translate([0,-90,0]) posts() cylinder(d=8,h=top-panel_t);
  }
  for(x=[-50,50]){
   translate([x,0,0]) cell_holes(-1,fixed_clearance,floor_t);
   holeY(x,-65,11,8,10);
  }
  for(x=[-86,-14]) holeY(x,54,10,3.5,10);
  translate([0,-90,5]) posts() cylinder(d=2.5,h=top);
  for(i=[-1,1]) translate([100*i,-90,11]) rotate([0,90,0]) cylinder(d=i==1?8:13,h=12,center=true);
 }
}
module tray(){
 difference(){
  pad(98,116,plate_t,8);
  cell_holes(1,moving_clearance,plate_t);
  // 90 degree countersinks, adjust for the chosen flush screws
  for(x=[hole_inner,hole_outer]) translate([x,0,plate_t-2]) cylinder(d1=moving_clearance,d2=moving_clearance+4.2,h=2.1);
 }
}
module shim(d){
 difference(){
  pad(hole_outer-hole_inner+9,bar_w,gap,2);
  for(i=[-1,1]) translate([i*(hole_outer-hole_inner)/2,0,-1]) cylinder(d=d,h=gap+2);
 }
}
module cube_dummy(){translate([-bar_length/2,-bar_w/2,0]) cube([bar_length,bar_w,bar_h]);}
module posts(){
 for(x=[-1,1],y=[-1,1]) translate([x*(coffee/2-7),y*(pod/2-7),0]) children();
}
module cover(){
 difference(){
  pad(coffee,pod,panel_t,8);
  posts() translate([0,0,-1]) cylinder(d=3.5,h=panel_t+2);
  translate([window_x,0,-1]) pad(window[0],window[1],panel_t+2,1);
  translate([shaft_x,0,-1]) cylinder(d=shaft_d,h=panel_t+2);
 }
}
module dock(){
 difference(){
  translate([-47,0,0]) cube([94,7,rim-2]);
  for(x=[-36,36]) holeY(x,-1,10,2.5,10);
 }
 if(pins) for(i=[-1,1]){
  x=pin_offset+i*pin_pitch/2;
  assert(abs(x)+pin_d/2<47 && pin_z>pin_d/2 && pin_z+pin_d/2<rim-2,"Pin outside dock");
  assert(sqrt(pow(abs(x)-36,2)+pow(pin_z-10,2))>pin_d/2+2,"Move fasteners clear of pins");
  holeY(x,6.8,pin_z,pin_d,pin_length+0.2);
 }
}
if(part=="assembly"){
 color("#273947") base();
 for(x=[-50,50]) translate([x,0,0]){
  color("silver") translate([0,0,floor_t+gap]) cube_dummy();
  for(i=[-1,1]) color("grey") translate([i*(hole_inner+hole_outer)/2,0,i<0?floor_t:rim-gap]) shim(i<0?fixed_clearance:moving_clearance);
  color("#c5ced1") translate([0,0,rim]) tray();
 }
 color("#476374") translate([-50,60,0]) dock();
 translate([0,-90,0]){
  color("#314b5c") translate([0,0,top-panel_t]) cover();
  color("#07151d") translate([window_x,0,top-1]) pad(window[0],window[1],1,1);
  color("#e3a456") translate([shaft_x,0,top]) cylinder(d=21,h=11);
 }
}
if(part=="base") base();
if(part=="plate") tray();
if(part=="cover") cover();
if(part=="dock") rotate([90,0,0]) dock();
if(part=="spacer") shim(max(fixed_clearance,moving_clearance));
