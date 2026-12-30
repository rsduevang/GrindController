// Mechanical test caps only, mm. Face-down printing; not final OLED geometry.
part="set"; // [set,back,confirm,gauge]
stem=4; // [2,4,6]
$fn=48;
module rounded(w,d,r) { offset(r=r) square([w-2*r,d-2*r],center=true); }
module symbol(kind) {
 if(kind=="back") polygon([[-2.2,0],[-0.2,1.8],[-0.2,0.65],[2.2,0.65],[2.2,-0.65],[-0.2,-0.65],[-0.2,-1.8]]);
 else polygon([[-2,-0.1],[-1.2,-0.9],[-0.4,-0.1],[1.5,1.8],[2.2,1.1],[-1.2,-2.2]]);
}
module cap(kind,s) {
 difference() {
  union() {
   linear_extrude(3.2) rounded(8,6,0.7);
   translate([0,0,3.2]) linear_extrude(0.8) rounded(9.5,7.5,1);
   translate([0,0,4]) linear_extrude(s) rounded(3,3,0.4);
  }
  // Icon is viewed from the face, so mirror the face-down underside.
  translate([0,0,-0.01]) linear_extrude(0.41) mirror([1,0,0]) symbol(kind);
 }
}
module gauge() {
 difference() {
  linear_extrude(2.4) rounded(44,14,2);
  for(i=[0:2]) translate([-14+14*i,0,-0.1]) linear_extrude(2.6)
    rounded(8.2+i*0.2,6.2+i*0.2,0.8+i*0.1);
 }
}
if(part=="gauge") gauge();
else if(part=="back" || part=="confirm") cap(part,stem);
else {
 for(i=[0:2]) {
  translate([16*i,0,0]) cap("back",2+2*i);
  translate([16*i,13,0]) cap("confirm",2+2*i);
 }
 translate([16,29,0]) gauge();
}
